import AppKit

// The macOS candidate window (docs/DESIGN.md §4–5, desktop): its sizes, where it goes, and the panel that shows
// CandidateView without taking the keyboard from the app.

// MARK: Sizes

enum CandidateTextSize: String, CaseIterable, Identifiable {
    case small, standard, large

    var id: Self { self }
    var font: CGFloat { switch self { case .small: 14; case .standard: 16; case .large: 19 } }
    /// 字景's row.
    var row: CGFloat { switch self { case .small: 34; case .standard: 40; case .large: 46 } }
    /// A skin package's row: 2 pt of its own ground over and under, as on a keyboard.
    var packRow: CGFloat { row + 4 }
    /// The glass, and the selected capsule on it.
    var glassHeight: CGFloat { switch self { case .small: 36; case .standard: Desk.glass; case .large: 46 } }
    var pill: CGFloat { switch self { case .small: 25; case .standard: 27; case .large: 33 } }

    func name(_ t: InterfaceText) -> String {
        switch self { case .small: "小"; case .standard: t("標準", "标准"); case .large: "大" }
    }
}

/// How the closed row runs (docs/SETTINGS.md `candidateDirection`).
enum CandidateDirection: String, CaseIterable {
    case row, column
    func name(_ t: InterfaceText) -> String { self == .row ? t("橫式", "横式") : t("直式", "竖式") }
}

/// 字景's type (docs/SETTINGS.md `candidateFace`): the system's, or 俐方體.
enum CandidateFace: String, CaseIterable {
    case clear, pixel
    func name(_ t: InterfaceText) -> String { self == .clear ? "清楚" : t("像素", "像素") }
}

/// Which candidate window is worn (docs/SETTINGS.md `candidateSkin`).
enum CandidateSkin: Equatable {
    case glyph, glass, christmas, home
    /// A skin package, by its id (SkinPack.swift).
    case pack(String)

    /// The ones every install has, for the menu; the companion app's closet has them all.
    static let everyday: [CandidateSkin] = [.glyph, .glass]

    /// 字景 for nothing.
    static func stored(_ value: String?) -> CandidateSkin {
        switch value {
        case nil, "glyph": .glyph
        case "glass": .glass
        case "christmas": .christmas
        case "home": .home
        case let id?: .pack(id)
        }
    }
    var id: String {
        switch self {
        case .glyph: "glyph"
        case .glass: "glass"
        case .christmas: "christmas"
        case .home: "home"
        case .pack(let id): id
        }
    }
    /// Drawn as 字景 is: 「回家」 is its night, with the flight for a picture.
    var glyph: Bool { self == .glyph || self == .home }
}

enum CandidateWindowSize: String, CaseIterable, Identifiable {
    case compact, standard, spacious

    var id: Self { self }
    var horizontalInset: CGFloat { switch self { case .compact: -3; case .standard: 0; case .spacious: 4 } }
    var verticalInset: CGFloat { switch self { case .compact: -4; case .standard: 0; case .spacious: 8 } }
    var cellPadding: CGFloat { Desk.cellPadding + horizontalInset }
    func pill(_ text: CandidateTextSize) -> CGFloat { max(text.font + 7, text.pill + verticalInset) }
    func glass(_ text: CandidateTextSize) -> CGFloat { text.glassHeight + verticalInset }

    func name(_ t: InterfaceText) -> String {
        switch self { case .compact: t("緊湊", "紧凑"); case .standard: t("標準", "标准"); case .spacious: t("寬鬆", "宽松") }
    }
}

/// Sizes of the glass in points. What the cats stand on is worked out from the window's layout (`GlassBackdrop`).
enum Desk {
    static let glass: CGFloat = 38
    static let cellPadding: CGFloat = 9
    /// The glass's upper edge below the top of the bar: the room the cats have.
    static let glassTop: CGFloat = 32
    /// The first candidate starts this far inside the glass; what is after the arrow.
    static let lead: CGFloat = 9
    static let trail: CGFloat = 12
    /// With the cats the arrow stays clear of 莫莫's paws.
    static let catsTrail: CGFloat = 30
    /// Above and below the words of the open panel.
    static let panelInset: CGFloat = 5
    static let panelCorner: CGFloat = 18
    /// Clear space around the visible window; the shadows fall into it.
    static let margin = NSEdgeInsets(top: 2, left: 10, bottom: 14, right: 10)
}

/// Japanese mode: Space, or a mark typed after the reading, confirms the
/// selected candidate. The backend would take the first one; it never sees
/// the selection.
func confirmJapaneseCandidate(_ engine: Engine, key: Int32, modifiers: Int32) -> Bool {
    guard engine.inputMode == .japanese, !engine.english, engine.moduleBuffer == nil, !engine.snapshot.candidates.isEmpty,
          (32...126).contains(key), let scalar = UnicodeScalar(UInt32(key)) else { return false }
    let character = Character(scalar)
    if key == 32 {
        // Shift+Space switches to ABC.
        guard modifiers == 0 else { return false }
    } else if character.isLetter || "'-".contains(character) || (modifiers == 1 && "!@#$%^&*(".contains(character)) {
        // Letters go on with the reading; Shift and a number chooses.
        return false
    }
    if let marked = engine.marked { engine.pick(marked) } else { engine.choose(0) }
    guard !engine.snapshot.commit.isEmpty else { return true }
    if key != 32 { engine.snapshot.commit += character == "," ? "、" : character == "." ? "。" : String(character) }
    return true
}

// MARK: Placement

private let candidateAnchorGap: CGFloat = 6

/// The display the caret is on: the one that contains its centre, otherwise
/// the nearest one. Rects are in global screen coordinates.
func candidateDisplay(for anchor: NSRect, screens: [NSRect]) -> Int? {
    let point = NSPoint(x: anchor.midX, y: anchor.midY)
    if let index = screens.firstIndex(where: { $0.contains(point) }) { return index }
    func distance(_ rect: NSRect) -> CGFloat {
        let dx = max(rect.minX - point.x, 0, point.x - rect.maxX)
        let dy = max(rect.minY - point.y, 0, point.y - rect.maxY)
        return dx * dx + dy * dy
    }
    return screens.indices.min { distance(screens[$0]) < distance(screens[$1]) }
}

/// Room for the window under and over the caret line.
func candidateRoom(anchor: NSRect, bounds: NSRect) -> (below: CGFloat, above: CGFloat) {
    (max(0, anchor.minY - bounds.minY - candidateAnchorGap), max(0, bounds.maxY - anchor.maxY - candidateAnchorGap))
}

/// Under the caret when the window fits there, otherwise on the side with
/// more room. `keeping` holds the side already in use while it still fits.
func candidateGoesBelow(height: CGFloat, anchor: NSRect, bounds: NSRect, keeping below: Bool? = nil) -> Bool {
    let room = candidateRoom(anchor: anchor, bounds: bounds)
    if let below, (below ? room.below : room.above) >= height { return below }
    return room.below >= height || (room.above < height && room.below >= room.above)
}

/// The window frame. `margin` is the clear space inside `size` around what is
/// visible; `lead` is the distance from the window's left edge to the first
/// candidate, which lines up with `x` (the caret when nil).
func candidateFrame(size: NSSize, anchor: NSRect, bounds: NSRect, margin: NSEdgeInsets = NSEdgeInsets(),
                    lead: CGFloat = 0, x: CGFloat? = nil, keeping below: Bool? = nil) -> NSRect {
    let visibleHeight = size.height - margin.top - margin.bottom
    let useBelow = candidateGoesBelow(height: visibleHeight, anchor: anchor, bounds: bounds, keeping: below)
    let y = useBelow ? anchor.minY - candidateAnchorGap + margin.top - size.height
                     : anchor.maxY + candidateAnchorGap - margin.bottom
    let left = (x ?? anchor.minX) - lead
    // The visible part stays on the display; the clear margin may hang over.
    let minX = bounds.minX - margin.left, maxX = bounds.maxX - size.width + margin.right
    let minY = bounds.minY - margin.bottom, maxY = bounds.maxY - size.height + margin.top
    return NSRect(x: max(minX, min(left, maxX)), y: max(minY, min(y, maxY)), width: size.width, height: size.height)
}

/// Two caret rectangles on one line of text.
func candidateSameLine(_ a: NSRect, _ b: NSRect) -> Bool {
    abs(a.midY - b.midY) < max(a.height, b.height) / 2
}

/// Where the row starts: at the start of the composition while the caret is
/// on that line, so the candidates hold still as the text grows. When the
/// caret runs past the window's right end the window follows it.
func candidateAnchorX(start: NSRect?, caret: NSRect, length: Int, rowWidth: CGFloat) -> CGFloat {
    guard let start, candidateSameLine(start, caret),
          start.minX <= caret.minX + 1,
          caret.minX - start.minX <= CGFloat(max(1, length)) * 40 + 60 else { return caret.minX }
    return max(start.minX, caret.minX - max(60, rowWidth - 24))
}

// MARK: Panel

/// Borderless and never key or main: the text field keeps the keyboard.
final class CandidatePanel: NSPanel {
    override var canBecomeKey: Bool { false }
    override var canBecomeMain: Bool { false }

    static func make() -> CandidatePanel {
        let window = CandidatePanel(contentRect: .zero, styleMask: [.borderless, .nonactivatingPanel], backing: .buffered, defer: false)
        window.level = .popUpMenu
        window.isOpaque = false
        window.backgroundColor = .clear
        // The view draws its own shadows; a window shadow would lag behind the changing outline.
        window.hasShadow = false
        window.hidesOnDeactivate = false
        window.becomesKeyOnlyIfNeeded = true
        window.isReleasedWhenClosed = false
        window.animationBehavior = .none
        // Over full-screen apps and on every Space, and not part of window cycling.
        window.collectionBehavior = [.canJoinAllSpaces, .fullScreenAuxiliary, .ignoresCycle]
        return window
    }
}

struct CandidateScreen {
    var frame: NSRect
    var visibleFrame: NSRect
    /// Device pixels a point.
    var scale: CGFloat = 2

    static var current: [CandidateScreen] {
        NSScreen.screens.map { CandidateScreen(frame: $0.frame, visibleFrame: $0.visibleFrame, scale: $0.backingScaleFactor) }
    }
}

/// Owns the candidate panel: builds it once, fits it to the candidates and puts it by the caret.
final class CandidatePanelController {
    let engine: Engine
    let list: CandidateList
    private(set) var panel: CandidatePanel?
    private(set) var view: CandidateView?
    private var below: Bool?
    private var placedLine: NSRect?
    private var spoken = ""
    private var spokenOpen = false
    private var catDay = CatSchedule.day()
    /// When the window came up: at midnight the skin stays until the next time.
    private var day = Date()
    /// The app typed in has a full-screen window in front; measured when the window opens (`FullScreenProbe`).
    private var fullScreen = false
    /// A candidate was clicked.
    var onChoose: (IndexedCandidate) -> Void = { _ in }
    /// The panel was opened, closed or sifted with the pointer, or a setting changed in the menu: show it again.
    var onChange: () -> Void = {}

    init(engine: Engine) {
        self.engine = engine
        list = CandidateList(engine: engine)
    }

    var isVisible: Bool { panel?.isVisible ?? false }
    var isOpen: Bool { list.isOpen }

    private func build() -> (CandidatePanel, CandidateView) {
        if let panel, let view { return (panel, view) }
        let view = CandidateView()
        view.onChoose = { [weak self] in if let self { onChoose(list.item($0)) } }
        view.onToggle = { [weak self] in if let self { list.open(!list.isOpen); onChange() } }
        view.onTab = { [weak self] in if let self { list.sift($0); onChange() } }
        view.onScroll = { [weak self] in if let self { list.scroll(rows: $0); onChange() } }
        view.fullText = { [weak self] in self?.list.item($0).text ?? "" }
        view.menuBuilder = { [weak self] in CandidateMenu.build { self?.onChange() } }
        let panel = CandidatePanel.make()
        panel.contentView = view
        self.view = view
        self.panel = panel
        return (panel, view)
    }

    private func options(_ style: CandidateStyle, width: CGFloat) -> MPCandOptions {
        let preferences = Preferences.shared, text = preferences.candidateTextSize
        var o = MPCandOptions()
        o.count = UInt32(preferences.candidateCount)
        o.vertical = preferences.candidateDirection == .column ? 1 : 0
        o.plain = fullScreen ? 1 : 0
        o.max_width = Float(width / 2)
        o.number_gap = 5
        o.bar = 28
        if style.glyph {
            (o.height, o.pad, o.paw, o.lead, o.trail) = (Float(text.row), 8, 13, 5, fullScreen ? 5 : 2)
        } else if style.skin == .christmas {
            (o.height, o.pad, o.paw, o.lead, o.trail) = (Float(text.row), 8, 13, 5, 5)
        } else if style.pack != nil {
            (o.height, o.pad, o.paw, o.lead, o.trail) = (Float(text.packRow), 9, 13, 9, 9)
        } else {
            let size = preferences.candidateWindowSize
            o.height = Float(size.pill(text) + 8)
            (o.pad, o.paw, o.lead) = (Float(size.cellPadding), 13, Float(Desk.lead))
            o.trail = Float(preferences.catGlassSkin && !fullScreen ? Desk.catsTrail : Desk.trail)
        }
        return o
    }

    /// Fits the panel to the current candidates and returns its frame by the caret. `start` is where the composition began;
    /// `caret` is where it ends now. `chosen`: a word was committed since.
    @discardableResult
    func layout(chosen: Bool = false, caret: NSRect, start: NSRect?, screens: [CandidateScreen], visible: Bool = false) -> NSRect? {
        guard let index = candidateDisplay(for: caret, screens: screens.map(\.frame)) else { return nil }
        let (panel, view) = build()
        let bounds = screens[index].visibleFrame
        if !panel.isVisible {
            fullScreen = FullScreenProbe.frontIsFullScreen()
            catDay = CatSchedule.day()
            day = Date()
            view.arrive(characters: Int64(clamping: PetLedger.shared.totalCharacters))
        }
        let style = CandidateStyle.current(on: day)
        list.configure(options(style, width: bounds.width), type: style.type)
        list.sync(chosen: chosen)
        guard !list.isEmpty else { return nil }
        let layout = list.layout()
        let glass = style.skin != .glass ? nil : GlassBackdrop(layout: layout, style: style, cats: Preferences.shared.catGlassSkin && !fullScreen,
                                                      day: catDay, breathing: visible && !style.still)
        // A new line starts over; on the same line the window stays on its side.
        if let line = placedLine, !candidateSameLine(line, caret) { below = nil }
        placedLine = caret
        let preferences = Preferences.shared
        view.scenery = style.glyph && preferences.candidatePicture && !fullScreen && !style.contrast
            && (style.skin != .home || !preferences.turnedOff.contains("home-scene"))
        view.seats = preferences.catGlassSkin && !fullScreen
        let height = glass?.size.height ?? layout.size.height + (view.scenery ? CandidateView.land : 0)
        let useBelow = candidateGoesBelow(height: height, anchor: caret, bounds: bounds, keeping: below)
        below = useBelow
        view.update(layout, style: style, glass: glass, scale: screens[index].scale, above: !useBelow)
        panel.title = InterfaceText.system("喵撲候選", "喵扑候选")
        let size = view.fittingLayoutSize
        let x = candidateAnchorX(start: start, caret: caret, length: (engine.snapshot.preedit as NSString).length,
                                 rowWidth: size.width - view.lead - view.margin.right)
        let frame = candidateFrame(size: size, anchor: caret, bounds: bounds, margin: view.margin, lead: view.lead, x: x, keeping: useBelow)
        if panel.frame != frame { panel.setFrame(frame, display: true) }
        return frame
    }

    /// Shows the panel without activating anything. Frames change at once: a window that eases after every key reads as lag.
    func show(chosen: Bool, act: CandidateView.Act, caret: NSRect, start: NSRect?) {
        build().1.react(act)
        guard layout(chosen: chosen, caret: caret, start: start, screens: CandidateScreen.current, visible: true) != nil, let panel else {
            // No candidates: the marked text is enough.
            hide()
            return
        }
        if !panel.isVisible { panel.orderFrontRegardless() }
        announce()
    }

    func hide() {
        list.sync(chosen: true)
        guard let panel, panel.isVisible || below != nil else { return }
        view?.rest()
        panel.orderOut(nil)
        below = nil
        placedLine = nil
        spoken = ""
        spokenOpen = false
    }

    /// A candidate was chosen: the next list is read even when its first candidate has the same text.
    func candidateChosen() { spoken = "" }

    /// What VoiceOver should hear now, nil when nothing changed: the panel
    /// opening or closing, then the selected candidate.
    func nextAnnouncement() -> String? {
        let t = InterfaceText.system
        var parts: [String] = []
        if isOpen != spokenOpen { parts.append(isOpen ? t("候選已展開", "候选已展开") : t("候選已收起", "候选已收起")) }
        spokenOpen = isOpen
        if let text = list.selected?.text, text != spoken {
            parts.append(text)
            spoken = text
        }
        return parts.isEmpty ? nil : parts.joined(separator: "，")
    }

    /// The panel never has focus, so VoiceOver reads nothing in it by itself.
    private func announce() {
        guard NSWorkspace.shared.isVoiceOverEnabled, let text = nextAnnouncement() else { return }
        NSAccessibility.post(element: NSApp as Any, notification: .announcementRequested,
                             userInfo: [.announcement: text, .priority: NSAccessibilityPriorityLevel.high.rawValue])
    }
}

// MARK: Menu

/// The choices of the window's right-click menu and of the input method's own menu: each one is a command of `applyAppearance`.
enum CandidateMenu {
    private final class Command: NSObject {
        let value: String, done: () -> Void
        init(_ value: String, _ done: @escaping () -> Void) { self.value = value; self.done = done }
        @objc func run() { applyAppearance(value); done() }
    }

    struct Choice { var name: String; var command: String; var on: Bool }

    static func groups(_ t: InterfaceText = .system, _ p: Preferences = .shared, on day: Date = Date()) -> [(title: String, choices: [Choice])] {
        let skin = p.wornSkin(on: day)
        func all<V: RawRepresentable & Equatable>(_ key: String, _ values: [V], _ now: V, _ name: (V) -> String) -> [Choice] {
            values.map { Choice(name: name($0), command: "\(key):\($0.rawValue)", on: $0 == now) }
        }
        // A festival's skin goes over the chosen one for its days.
        let covered = skin != p.candidateSkin && FestivalDay.on(day)?.skin == skin
        var groups: [(String, [Choice])] = [
            (covered ? t("平常的皮膚", "平常的皮肤") : t("皮膚", "皮肤"), CandidateSkin.everyday.map {
                Choice(name: $0 == .glyph ? t("字景", "字景") : t("日常玻璃", "日常玻璃"), command: "skin:\($0.id)", on: $0 == p.candidateSkin)
            }),
            (t("數量", "数量"), Preferences.candidateCounts.map { Choice(name: String($0), command: "count:\($0)", on: $0 == p.candidateCount) }),
            ("方向", all("direction", CandidateDirection.allCases, p.candidateDirection) { $0.name(t) }),
            ("大小", all("text-size", CandidateTextSize.allCases, p.candidateTextSize) { $0.name(t) }),
        ]
        // 「回家」 is always by night.
        if skin != .home { groups.append(("明暗", all("tone", CandidateTone.allCases, p.candidateTone) { $0.name(t) })) }
        if skin == .christmas || CandidateStyle.pack(skin) != nil { return groups }
        if skin.glyph { return groups + [(t("字體", "字体"), all("face", CandidateFace.allCases, p.candidateFace) { $0.name(t) })] }
        groups += [
            (t("留白", "留白"), all("window-size", CandidateWindowSize.allCases, p.candidateWindowSize) { $0.name(t) }),
            (t("造型", "造型"), all("shape", GlassShape.allCases, p.glassShape) { $0.name(t) }),
            (t("色系", "色系"), all("palette", CandidatePalette.allCases, p.candidatePalette) { $0.name(t) }),
            (t("玻璃", "玻璃"), all("glass", GlassStrength.allCases, p.glassStrength) { $0.name(t) }),
            (t("小貓的位置", "小猫的位置"), [Choice(name: t("每天換", "每天换"), command: "place:" + CatSchedule.daily, on: p.catPlacement == CatSchedule.daily)]
                + CatArrangement.all.map { Choice(name: $0.name(t), command: "place:" + $0.id, on: $0.id == p.catPlacement) }),
        ]
        return groups
    }

    static func switches(_ t: InterfaceText = .system, _ p: Preferences = .shared, on day: Date = Date()) -> [Choice] {
        func toggle(_ name: String, _ key: String, _ on: Bool) -> Choice { Choice(name: name, command: key + (on ? ":off" : ":on"), on: on) }
        var out = [p.wornSkin(on: day).glyph ? toggle(t("風景和小貓", "风景和小猫"), "picture", p.candidatePicture)
                                             : toggle(t("米米莫與莫莫", "米米莫与莫莫"), "cats", p.catGlassSkin)]
        if p.festivalOutfits, let festival = FestivalDay.on(day) {
            out.insert(toggle(t("穿「\(festival.name(t))」", "穿“\(festival.name(t))”"), "festival-now", !p.festivalsSkipped.contains(festival.id)), at: 0)
        }
        return out + [toggle(t("節日自動換裝", "节日自动换装"), "festival", p.festivalOutfits)]
    }

    static func build(_ done: @escaping () -> Void) -> NSMenu {
        let menu = NSMenu()
        func add(_ choice: Choice, to menu: NSMenu) {
            let command = Command(choice.command, done)
            let item = menu.addItem(withTitle: choice.name, action: #selector(Command.run), keyEquivalent: "")
            item.target = command
            item.representedObject = command
            item.state = choice.on ? .on : .off
        }
        switches().forEach { add($0, to: menu) }
        menu.addItem(.separator())
        for group in groups() {
            let sub = NSMenu(title: group.title)
            menu.addItem(withTitle: group.title, action: nil, keyEquivalent: "").submenu = sub
            group.choices.forEach { add($0, to: sub) }
        }
        return menu
    }
}
