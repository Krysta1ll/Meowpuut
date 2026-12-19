import AppKit

// The macOS side of the shared candidate window (Engine/crates/meowpuut-candidates, `mp_cand_*`): it gives the window the
// engine's candidates, passes keys to it and reads its layout back. Which candidates the row shows, what each key does and
// where everything goes is decided there, the same for macOS and Windows; CandidateView.swift paints it.

/// How one skin and the settings size and set the window's text.
struct CandidateType: Equatable {
    /// 字景 (or 像素 type): numbers and tabs in 俐方體; the glass has the system's rounded digits.
    var pixelSmall: Bool
    var pixelText: Bool
    var size: CGFloat

    static let smallSize: CGFloat = 12

    var text: NSFont { pixelText ? PixelType.font(size: size) as NSFont : .systemFont(ofSize: size) }
    var strong: NSFont { pixelText ? text : .systemFont(ofSize: size, weight: .semibold) }
    var small: NSFont { pixelSmall ? PixelType.font(size: Self.smallSize) as NSFont : .systemFont(ofSize: 11, weight: .medium) }
}

/// One laid-out window, in points from the top-left of its body.
struct CandidateLayout: Equatable {
    struct Cell: Equatable {
        var item: Int
        var text: String
        /// "3", "⇧3", or empty.
        var number: String
        var selected: Bool
        var japanese: Bool
        var frame: CGRect
        var numberX: CGFloat, textX: CGFloat, pawX: CGFloat
    }
    struct Tab: Equatable {
        /// 0 to 3: 全部, 單字, 詞組, 表情; 4: a tone filter.
        var kind: UInt32
        var tone: UInt32
        var active: Bool
        var frame: CGRect
    }
    enum Change: UInt32 { case none, open, close, sift, scrollDown, scrollUp, select }

    var size = CGSize.zero
    var open = false
    var change = Change.none
    var cells: [Cell] = []
    var tabs: [Tab] = []
    var total = 0
    var totalRight: CGFloat = 0
    var arrow: CGRect?
    var picture: CGRect?
    var track: CGRect?
    var thumb = CGRect.zero

    var mark: CGRect? { cells.first(where: \.selected)?.frame }
}

final class CandidateList {
    enum Outcome: Equatable {
        /// Not the window's key.
        case pass
        /// The window changed: draw it again.
        case redraw
        case choose(IndexedCandidate)
    }

    private let engine: Engine
    private var handle: OpaquePointer!
    private var items: [IndexedCandidate] = []
    private var japanese = Set<String>()
    private var loaded: Snapshot?
    private var options = MPCandOptions()
    private var type = CandidateType(pixelSmall: true, pixelText: false, size: 16)
    private var widths: [String: CGFloat] = [:], smallWidths: [String: CGFloat] = [:]

    init(engine: Engine) {
        self.engine = engine
        options.count = 7
        options.max_width = 720
        handle = mp_cand_create({ context, text, length, small in
            guard let context, let text else { return 0 }
            let list = Unmanaged<CandidateList>.fromOpaque(context).takeUnretainedValue()
            let bytes = UnsafeRawBufferPointer(start: text, count: length)
            return Float(list.width(String(decoding: bytes, as: UTF8.self), small: small != 0))
        }, Unmanaged.passUnretained(self).toOpaque())
    }
    deinit { mp_cand_free(handle) }

    /// Strings repeat from key to key, so each is measured once per type.
    private func width(_ text: String, small: Bool) -> CGFloat {
        if let hit = small ? smallWidths[text] : widths[text] { return hit }
        let width = ceil(CandidateLine.make(text, font: small ? type.small : type.strong).width)
        if small { smallWidths[text] = width } else {
            if widths.count > 4096 { widths.removeAll(keepingCapacity: true) }
            widths[text] = width
        }
        return width
    }

    func configure(_ next: MPCandOptions, type nextType: CandidateType) {
        if type != nextType { type = nextType; widths = [:]; smallWidths = [:] }
        if options.count != next.count { loaded = nil }
        options = next
        options.zhuyin = engine.candidateShortcut(0).hasPrefix("⇧") ? 1 : 0
        mp_cand_configure(handle, &options)
    }

    /// Takes in what the engine has now. `chosen`: a word was committed, so what is left of the reading starts a new width.
    func sync(chosen: Bool) {
        let snapshot = engine.snapshot
        if chosen || snapshot.preedit.isEmpty { mp_cand_reset(handle); loaded = nil }
        guard loaded != snapshot else { return }
        loaded = snapshot
        let row = engine.candidateRow(Int(options.count))
        items = row.items
        japanese = row.japanese
        give { mp_cand_set_row(handle, $0, $1, row.more ? 1 : 0) }
        mark()
    }

    var isOpen: Bool { loaded != nil && lastOpen }
    private var lastOpen = false
    var isEmpty: Bool { loaded == nil || items.isEmpty }

    /// The candidate the window has selected.
    var selected: IndexedCandidate? {
        let index = Int(mp_cand_selected(handle))
        return items.indices.contains(index) ? items[index] : nil
    }

    func key(_ code: Int32, modifiers: Int32) -> Outcome {
        guard !isEmpty else { return .pass }
        let answer = mp_cand_key(handle, UInt32(bitPattern: code), modifiers)
        if answer == MP_CAND_PASS { return .pass }
        if answer >= 0 { return .choose(items[Int(answer)]) }
        changed()
        return .redraw
    }

    func open(_ open: Bool) { mp_cand_open(handle, open ? 1 : 0); changed() }
    func sift(_ tab: CandidateLayout.Tab) { mp_cand_sift(handle, tab.kind, tab.tone); changed() }
    func scroll(rows: Int) { mp_cand_scroll(handle, Int32(rows)) }
    func item(_ index: Int) -> IndexedCandidate { items[index] }

    private func changed() {
        if mp_cand_needs_all(handle) != 0 {
            // The row's candidates come first and keep their order.
            let shown = Set(items.map(\.index))
            items += engine.everyCandidate().filter { !shown.contains($0.index) }
            let reading = engine.snapshot.input
            let simplified: Int32 = Preferences.shared.simplified ? 1 : 0
            give { items, count in
                reading.withCString { mp_cand_set_all(handle, items, count, engine.backend?.session, simplified, $0, reading.utf8.count) }
            }
        }
        mark()
    }

    /// The engine commits this one when it has to without being told which (a mark typed after it, a change of focus).
    private func mark() { engine.marked = selected }

    private func give(_ body: (UnsafePointer<MPCandItem>?, Int) -> Void) {
        let typed = engine.snapshot.input.lowercased()
        // One buffer for every text: the window copies them.
        var bytes: [CChar] = [], spans: [(start: Int, length: Int)] = []
        for item in items {
            let start = bytes.count
            bytes.append(contentsOf: item.text.utf8.lazy.map { CChar(bitPattern: $0) })
            spans.append((start, bytes.count - start))
        }
        bytes.append(0)
        bytes.withUnsafeBufferPointer { buffer in
            let given = zip(items, spans).map { item, span in
                MPCandItem(text: buffer.baseAddress! + span.start, len: span.length,
                           flags: (japanese.contains(item.text) ? UInt32(MP_CAND_JAPANESE) : 0)
                               | (item.text.lowercased() == typed ? UInt32(MP_CAND_TYPED) : 0),
                           consumed: UInt32(clamping: item.metadata?.consumedBytes ?? 0))
            }
            given.withUnsafeBufferPointer { body($0.baseAddress, $0.count) }
        }
    }

    func layout() -> CandidateLayout {
        var raw = MPCandLayout()
        mp_cand_layout(handle, &raw)
        lastOpen = raw.open != 0
        func rect(_ r: MPCandRect) -> CGRect { CGRect(x: CGFloat(r.x), y: CGFloat(r.y), width: CGFloat(r.w), height: CGFloat(r.h)) }
        func some(_ r: MPCandRect) -> CGRect? { r.w > 0 ? rect(r) : nil }
        var out = CandidateLayout(size: CGSize(width: CGFloat(raw.width), height: CGFloat(raw.height)), open: raw.open != 0,
                                  change: .init(rawValue: raw.change) ?? .none, total: Int(raw.total), totalRight: CGFloat(raw.total_right),
                                  arrow: some(raw.arrow), picture: some(raw.picture), track: some(raw.track), thumb: rect(raw.thumb))
        for index in 0..<raw.cells {
            var cell = MPCandCell(text: nil, len: 0, item: 0, number: 0, selected: 0, frame: MPCandRect(), number_x: 0, text_x: 0, paw_x: 0)
            guard mp_cand_cell(handle, index, &cell) != 0 else { continue }
            let text = String(decoding: UnsafeRawBufferPointer(start: cell.text, count: cell.len), as: UTF8.self)
            out.cells.append(.init(item: Int(cell.item), text: text,
                                   number: cell.number == 0 ? "" : (options.zhuyin != 0 ? "⇧" : "") + String(cell.number),
                                   selected: cell.selected != 0, japanese: cell.paw_x >= 0, frame: rect(cell.frame),
                                   numberX: CGFloat(cell.number_x), textX: CGFloat(cell.text_x), pawX: CGFloat(cell.paw_x)))
        }
        for index in 0..<raw.tabs {
            var tab = MPCandTab()
            guard mp_cand_tab(handle, index, &tab) != 0 else { continue }
            out.tabs.append(.init(kind: tab.kind, tone: tab.tone, active: tab.active != 0, frame: rect(tab.frame)))
        }
        return out
    }
}

extension Engine {
    /// The closed row: the first `count` candidates as remembered choices order them. A Japanese word of a mixed reading
    /// takes the last place when none of them is one, so the count holds and it is still seen.
    func candidateRow(_ count: Int) -> (items: [IndexedCandidate], japanese: Set<String>, more: Bool) {
        if moduleBuffer != nil {
            let all = everyCandidate()
            return (Array(all.prefix(count)), [], all.count > count)
        }
        let snapshot = self.snapshot
        var row = snapshot.candidateDetails
        if row.count < count, !snapshot.lastPage {
            let shown = Set(row.map(\.index))
            row += candidates().filter { !shown.contains($0.index) }
        }
        let more = row.count > count || !snapshot.lastPage
        row = Array(row.prefix(count))
        var japanese = Set(snapshot.japaneseCandidates)
        // Japanese typing: every candidate is Japanese, so none needs the mark.
        if inputMode == .japanese { japanese = [] }
        if !row.contains(where: { japanese.contains($0.text) }), let kept = backend?.compactJapanese() {
            if row.count == count { row.removeLast() }
            row.append(kept)
            japanese.insert(kept.text)
        }
        return (row, japanese, more)
    }

    /// Every candidate there is, 256 at most.
    func everyCandidate() -> [IndexedCandidate] {
        moduleBuffer == nil ? candidates() : modulePhrases.enumerated().map { IndexedCandidate(index: $0.offset, text: $0.element) }
    }

    /// Commits a candidate of the window.
    func pick(_ candidate: IndexedCandidate) {
        if moduleBuffer != nil { clear(); snapshot.commit = candidate.text } else { chooseBackendCandidate(index: candidate.index, text: candidate.text) }
    }
}

/// A line of text ready to draw.
struct CandidateLine {
    var line: CTLine
    var width: CGFloat

    static func make(_ text: String, font: NSFont) -> CandidateLine {
        let line = CTLineCreateWithAttributedString(NSAttributedString(string: text, attributes: [
            .font: font, NSAttributedString.Key(kCTForegroundColorFromContextAttributeName as String): true,
        ]))
        return CandidateLine(line: line, width: CTLineGetTypographicBounds(line, nil, nil, nil))
    }
}

/// 俐方體 11 ("Meowpuut Pixel A") with the fusion face behind it for what it lacks (Android ships the same files,
/// THIRD_PARTY.md §10), then the system font. Its em is 12 px: set at 12 × n device pixels, drawn without antialiasing.
enum PixelType {
    private static var fonts: [CGFloat: CTFont] = [:]
    private static let faces: (a: CTFontDescriptor?, b: CTFontDescriptor?) = {
        func load(_ name: String, _ ext: String) -> CTFontDescriptor? {
            guard let url = Bundle.main.url(forResource: name, withExtension: ext, subdirectory: "Fonts") else { return nil }
            return (CTFontManagerCreateFontDescriptorsFromURL(url as CFURL) as? [CTFontDescriptor])?.first
        }
        return (load("pixel_a", "ttf"), load("pixel_b", "otf"))
    }()

    /// The bundled faces were found.
    static var bundled: Bool { faces.a != nil && faces.b != nil }

    static func font(size: CGFloat) -> CTFont {
        if let hit = fonts[size] { return hit }
        let system = CTFontDescriptorCreateWithNameAndSize("PingFang TC" as CFString, size)
        let cascade = [faces.b, system].compactMap { $0 }
        let descriptor = CTFontDescriptorCreateCopyWithAttributes(faces.a ?? system, [kCTFontCascadeListAttribute: cascade] as CFDictionary)
        let font = CTFontCreateWithFontDescriptor(descriptor, size, nil)
        fonts[size] = font
        return font
    }
}
