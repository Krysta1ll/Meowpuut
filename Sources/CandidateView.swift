import AppKit
import SwiftUI

// What the macOS candidate window draws, from the layout the shared rules made (CandidateList.swift). Three grounds: 字景,
// paper in an ink frame with a strip of where the journey is over the words (「回家」 is its night, with the New Year flight
// there); 聖誕, a plain card with snow on its edge and the cats in their winter things on the snow; and the glass, with 米米莫
// and 莫莫 on its edge (CatGlass.swift). A skin package brings its own pictures for the ground, the selected word and the cats
// (SkinPack.swift). The words are drawn first; the picture is a bitmap of its own that follows them.

/// How the window looks now: the skin worn, the settings and the system's accessibility choices.
struct CandidateStyle: Equatable {
    var skin: CandidateSkin
    var dark: Bool
    var contrast: Bool
    /// The glass without transparency.
    var opaque: Bool
    /// Reduce Motion: no transitions, nothing breathes.
    var still: Bool
    var type: CandidateType
    var palette: CandidatePalette
    /// The package of a skin that has one.
    var pack: SkinPack?

    static func pack(_ skin: CandidateSkin) -> SkinPack? { if case .pack(let id) = skin { SkinPack.named(id) } else { nil } }

    static func current(_ preferences: Preferences = .shared, on day: Date = Date()) -> CandidateStyle {
        let workspace = NSWorkspace.shared, skin = preferences.wornSkin(on: day)
        let toned: Bool = switch preferences.candidateTone {
        case .light: false
        case .dark: true
        case .system: NSApp.effectiveAppearance.bestMatch(from: [.darkAqua, .aqua]) == .darkAqua
        }
        // 「回家」 is always by night.
        let dark = skin == .home || toned
        let glyph = skin.glyph, pixel = glyph && preferences.candidateFace == .pixel
        let contrast = workspace.accessibilityDisplayShouldIncreaseContrast
        return CandidateStyle(skin: skin, dark: dark, contrast: contrast,
                              opaque: contrast || workspace.accessibilityDisplayShouldReduceTransparency,
                              still: workspace.accessibilityDisplayShouldReduceMotion,
                              type: CandidateType(pixelSmall: glyph, pixelText: pixel, size: preferences.candidateTextSize.font),
                              palette: preferences.candidatePalette, pack: pack(skin))
    }

    var glyph: Bool { skin.glyph }
    /// 聖誕 in winter blue, the phone's own colours.
    private var winter: Bool { skin == .christmas }
    private func ink(_ light: UInt32, _ dark: UInt32) -> CGColor { ink(self.dark ? dark : light) }
    private func ink(_ hex: UInt32) -> CGColor { CGColor(srgbRed: CGFloat(hex >> 16 & 255) / 255, green: CGFloat(hex >> 8 & 255) / 255, blue: CGFloat(hex & 255) / 255, alpha: 1)
    }
    private var own: MPCandSkinColors? { pack?.colors(dark: dark) }
    /// The package's pictures are drawn: more contrast leaves only its colours.
    var plated: SkinPack? { contrast ? nil : pack }
    private var look: CandidateLook { CandidateLook(dark: dark, opaque: opaque, contrast: contrast, still: still) }
    var paper: CGColor { own.map { ink($0.paper) } ?? (winter ? ink(0xF8FAFC, 0x1D2836) : ink(0xFFFCF4, 0x1B1917)) }
    var text: CGColor { own.map { ink($0.ink) } ?? (glyph ? ink(0x1E1C1A, 0xF0EBDD) : winter ? ink(0x22324A, 0xE7EDF4) : NSColor(look.text).cgColor) }
    /// The line round the paper.
    var frame: CGColor { contrast ? text : own.map { ink($0.paper2) } ?? (winter ? ink(0xD3DCE5, 0x3A4656) : text) }
    var mute: CGColor { own.map { ink(contrast ? $0.ink : $0.ink_secondary) } ?? (contrast && winter ? text : glyph ? ink(0x605C54, 0xACA797) : winter ? ink(0x5A6B80, 0x93A3B8) : NSColor(look.secondary).cgColor) }
    var rule: CGColor { own.map { ink($0.ink_secondary) } ?? (glyph ? ink(0xB5AFA2, 0x57534B) : winter ? ink(0xC3CFDB, 0x4A586A) : NSColor(look.secondary.opacity(0.4)).cgColor) }
    var hover: CGColor { own.map { ink($0.paper2) } ?? (glyph ? ink(0xE6E0D0, 0x33302B) : winter ? ink(0xDFE8F1, 0x2C3C50) : NSColor(palette.color(dark: dark).opacity(dark ? 0.18 : 0.12)).cgColor) }
    /// The line under the chosen tab.
    var accent: CGColor { own.map { ink($0.accent) } ?? (glyph ? ink(0xC4402A, 0xE2573A) : winter ? ink(0x3E5872, 0xC08A4A) : NSColor(palette.color(dark: dark)).cgColor) }
    /// On the selected candidate.
    var on: CGColor { own.map { ink(contrast ? 0xFFFFFF : $0.pill_text) } ?? (glyph ? ink(0xFFFAF0, 0x151413) : winter ? ink(0xFFFFFF, 0x1B1209) : CGColor(gray: 1, alpha: 1)) }
    /// The selected candidate's fill, top and bottom.
    var mark: [CGColor] {
        if let own { return contrast ? [ink(own.contrast_pill), ink(own.contrast_pill)] : [ink(own.pill.0), ink(own.pill.1)] }
        if skin != .glass { return [accent, accent] }
        let pill: (top: Color, bottom: Color) = if contrast { (palette.contrastPill, palette.contrastPill) } else { palette.pill(dark: dark) }
        return [NSColor(pill.top).cgColor, NSColor(pill.bottom).cgColor]
    }
    var border: CGFloat { contrast ? 2 : winter || pack != nil ? 0.5 : 1 }

    /// The window's own outline, and one of a candidate.
    func outline(_ rect: CGRect) -> CGPath { glyph ? CandidateMarks.stepped(rect) : CGPath(roundedRect: rect, cornerWidth: 13, cornerHeight: 13, transform: nil) }
    func pill(_ rect: CGRect) -> CGPath {
        if glyph { return CandidateMarks.stepped(rect) }
        let round = winter ? 8 : rect.height / 2
        return CGPath(roundedRect: rect, cornerWidth: round, cornerHeight: round, transform: nil)
    }
}

/// 聖誕's pictures, cut from the phone's own (Resources/Christmas).
enum ChristmasArt {
    /// Width the two cats take, and how far their end is from the card's: there the snow under them is level.
    static let seats: CGFloat = 65, inset: CGFloat = 40
    static let cat: CGFloat = 39
    /// The snow: how far it stands over the card's edge and beside it, and its own height.
    static let over: CGFloat = 8, beside: CGFloat = 1, snow: CGFloat = 17

    /// Read once for each kind of screen: they are asked for at every key.
    private static var read: [String: CGImage] = [:]

    static func image(_ name: String, scale: CGFloat) -> CGImage? {
        let key = "\(name)@\(scale)"
        if let one = read[key] { return one }
        var box = CGRect(x: 0, y: 0, width: 1000 * scale, height: 1000 * scale)
        read[key] = Bundle.main.image(forResource: NSImage.Name("christmas_" + name))?.cgImage(forProposedRect: &box, context: nil, hints: nil)
        return read[key]
    }
}

/// The marks drawn by hand, in a y-down space.
private enum CandidateMarks {
    /// 字景's outline: corners cut in two steps of 2 pt.
    static func stepped(_ r: CGRect) -> CGPath {
        let path = CGMutablePath()
        let (l, t, e, b) = (r.minX, r.minY, r.maxX, r.maxY)
        path.addLines(between: [(l, t + 4), (l + 2, t + 4), (l + 2, t + 2), (l + 4, t + 2), (l + 4, t), (e - 4, t), (e - 4, t + 2), (e - 2, t + 2),
                                (e - 2, t + 4), (e, t + 4), (e, b - 4), (e - 2, b - 4), (e - 2, b - 2), (e - 4, b - 2), (e - 4, b), (l + 4, b),
                                (l + 4, b - 2), (l + 2, b - 2), (l + 2, b - 4), (l, b - 4)].map { CGPoint(x: $0.0, y: $0.1) })
        path.closeSubpath()
        return path
    }

    static func chevron(_ box: CGRect, up: Bool) -> [CGPoint] {
        let d: CGFloat = up ? -2 : 2
        return [CGPoint(x: box.midX - 4, y: box.midY - d), CGPoint(x: box.midX, y: box.midY + d), CGPoint(x: box.midX + 4, y: box.midY - d)]
    }

    /// The four tone marks; in type they are too small to read.
    static let tones: [[CGPoint]] = [[(2, 5), (10, 5)], [(3, 8), (9, 3)], [(2, 3), (6, 8), (10, 3)], [(3, 3), (9, 8)]]
        .map { $0.map { CGPoint(x: $0.0, y: $0.1) } }

    /// The paw after a Japanese candidate, 8 pt.
    static func paw(x: CGFloat, middle: CGFloat) -> CGPath {
        let path = CGMutablePath()
        let place = CGAffineTransform(translationX: x + 4, y: middle).rotated(by: -20 * .pi / 180).scaledBy(x: 0.8, y: 0.8).translatedBy(x: -5, y: -5)
        path.addEllipse(in: CGRect(x: 2.5, y: 4.5, width: 5, height: 4.2), transform: place)
        for (cx, cy, r) in [(1.8, 4.6, 1.0), (3.8, 2.7, 1.1), (6.2, 2.7, 1.1), (8.2, 4.6, 1.0)] {
            path.addEllipse(in: CGRect(x: cx - r, y: cy - r, width: 2 * r, height: 2 * r), transform: place)
        }
        return path
    }
}

/// A bitmap drawn in points from the top-left.
private struct CandidateBitmap {
    let context: CGContext
    let scale: CGFloat

    static func make(_ size: CGSize, scale: CGFloat, _ draw: (CandidateBitmap) -> Void) -> CGImage? {
        guard let context = CGContext(data: nil, width: Int(ceil(size.width * scale)), height: Int(ceil(size.height * scale)), bitsPerComponent: 8,
                                      bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                                      bitmapInfo: CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue) else { return nil }
        context.translateBy(x: 0, y: CGFloat(context.height))
        context.scaleBy(x: scale, y: -scale)
        context.textMatrix = CGAffineTransform(scaleX: 1, y: -1)
        context.setShouldSmoothFonts(false)
        draw(CandidateBitmap(context: context, scale: scale))
        return context.makeImage()
    }

    /// `middle`: where the middle of a Chinese character goes.
    func text(_ text: String, x: CGFloat, middle: CGFloat, font: NSFont, pixel: Bool, color: CGColor) {
        context.setShouldAntialias(!pixel)
        context.setFillColor(color)
        func snap(_ v: CGFloat) -> CGFloat { (v * scale).rounded() / scale }
        // 俐方體 stands 10 of its 12 px over the baseline; the system face is centred by its own metrics.
        let drop = pixel ? font.pointSize / 3 : (font.ascender + font.descender) / 2
        context.textPosition = CGPoint(x: snap(x), y: snap(middle + drop))
        CTLineDraw(CandidateLine.make(text, font: font).line, context)
        context.setShouldAntialias(true)
    }

    func stroke(_ points: [CGPoint], width: CGFloat, color: CGColor) {
        context.setStrokeColor(color)
        context.setLineWidth(width)
        context.setLineCap(.round)
        context.setLineJoin(.round)
        context.addLines(between: points)
        context.strokePath()
    }

    func fill(_ rect: CGRect, _ color: CGColor) { context.setFillColor(color); context.fill(rect) }
}

private final class CandidateElement: NSAccessibilityElement {
    var press: () -> Void = {}
    override func accessibilityPerformPress() -> Bool { press(); return true }
}

/// A click chooses on the first press although the input method is never the active app.
private final class BackdropHost: NSHostingView<GlassBackdrop> {
    override func hitTest(_ point: NSPoint) -> NSView? { nil }
}

final class CandidateView: NSView {
    /// What happened to the composition, for the cats of the picture.
    enum Act: UInt32 { case rest, step, pick, delete }

    var onChoose: (Int) -> Void = { _ in }
    var onToggle: () -> Void = {}
    var onTab: (CandidateLayout.Tab) -> Void = { _ in }
    var onScroll: (Int) -> Void = { _ in }
    var menuBuilder: (() -> NSMenu)?

    private(set) var layout = CandidateLayout()
    private var style: CandidateStyle?
    private var backing: CGFloat = 2
    /// The paper or the glass, in the view; the cats stand above it.
    private(set) var ground = CGRect.zero
    /// Where the layout's top-left is.
    private var origin = CGPoint.zero
    /// Clear space around what is visible, for the shadows.
    private(set) var margin = NSEdgeInsets()
    private(set) var fittingLayoutSize = CGSize.zero
    /// From the view's left edge to the first candidate.
    var lead: CGFloat { origin.x + (layout.cells.first?.frame.minX ?? 0) }

    private let root = CALayer(), contact = CAShapeLayer(), cast = CAShapeLayer(), rim = CAShapeLayer(), paper = CAShapeLayer()
    private let body = CALayer(), bodyMask = CAShapeLayer(), list = CALayer(), bar = CALayer(), words = CALayer()
    private let hoverShape = CAShapeLayer(), mark = CAGradientLayer(), markMask = CAShapeLayer(), picture = CALayer()
    /// 字景's strip over the words is out (`land`).
    var scenery = false
    /// Its height, the rule under it included, and the steps its picture grows in: from key to key the place stays.
    static let land: CGFloat = 52
    private static let landStep: CGFloat = 40
    /// 聖誕: 米米莫, 莫莫 and the snow.
    private let cats = [CALayer(), CALayer()], snow = CALayer()
    /// A skin package: its ground, the selected word's fill, and its cats, which stand over the window's edge.
    private let plate = CALayer(), chosen = CALayer(), seated = CALayer()
    private var catTimer: Timer?, catAct = Act.rest, catsAt = CGRect.zero
    /// The cats on the window's edge are out.
    var seats = false
    private var voyage: VoyagePicture?
    private let surface = FlippedView()
    private var backdrop: BackdropHost?
    private var hovered: Int?
    private var tracking: NSTrackingArea?

    private var place: UInt32 = 0
    private var act = Act.rest
    private var actAt: CFTimeInterval = 0, typedAt: CFTimeInterval = 0
    /// Points the cats have walked, while keys came in, and when that was last reckoned.
    private var walked: Float = 0, walkedAt: CFTimeInterval = 0
    private var timer: Timer?
    private var wheel: CGFloat = 0

    private final class FlippedView: NSView {
        override var isFlipped: Bool { true }
        override func hitTest(_ point: NSPoint) -> NSView? { nil }
    }

    override var isFlipped: Bool { true }
    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }

    init() {
        super.init(frame: .zero)
        wantsLayer = true
        surface.wantsLayer = true
        surface.autoresizingMask = [.width, .height]
        addSubview(surface)
        surface.layer?.addSublayer(root)
        for layer in [contact, cast, rim, paper, body] { root.addSublayer(layer) }
        for layer in [plate, list, bar, picture] { body.addSublayer(layer) }
        for layer in cats + [snow, seated] { root.addSublayer(layer) }
        for layer in [hoverShape, mark, chosen, words] { list.addSublayer(layer) }
        mark.mask = markMask
        picture.magnificationFilter = .nearest
        picture.contentsGravity = .center
        for layer in [picture, snow, plate, chosen, seated] + cats { layer.isHidden = true }
        snow.contentsCenter = CGRect(x: 0.46, y: 0, width: 0.08, height: 1)
        (cats[0].shadowColor, cats[0].shadowRadius, cats[0].shadowOffset) = (CGColor(srgbRed: 1, green: 237.0 / 255, blue: 214.0 / 255, alpha: 1), 1.6, .zero)
        contact.shadowOffset = CGSize(width: 0, height: 1); contact.shadowRadius = 0.5; contact.shadowOpacity = 0.18
        cast.shadowOffset = CGSize(width: 0, height: 5); cast.shadowRadius = 6
    }
    @available(*, unavailable) required init?(coder: NSCoder) { fatalError("not used") }
    deinit { timer?.invalidate(); catTimer?.invalidate() }

    // MARK: Update

    /// Draws a layout. `glass`: what the glass needs beside the layout, nil on paper.
    func update(_ next: CandidateLayout, style nextStyle: CandidateStyle, glass: GlassBackdrop?, scale: CGFloat, above: Bool) {
        let was = layout, wasStyle = style, wasGround = ground
        layout = next; style = nextStyle; backing = scale
        hovered = was.cells == next.cells ? hovered : nil
        if let glass {
            margin = Desk.margin
            ground = glass.ground.offsetBy(dx: margin.left, dy: margin.top)
            origin = CGPoint(x: ground.minX, y: margin.top + glass.contentTop)
            fittingLayoutSize = CGSize(width: glass.size.width + margin.left + margin.right, height: glass.size.height + margin.top + margin.bottom)
        } else {
            margin = NSEdgeInsets(top: nextStyle.pack != nil || nextStyle.skin == .christmas && seats ? Self.seat : nextStyle.skin == .christmas ? ChristmasArt.over + 2 : 8, left: 16, bottom: 20, right: 16)
            let over = scenery ? Self.land : 0
            ground = CGRect(x: margin.left, y: margin.top, width: next.size.width, height: over + next.size.height)
            origin = CGPoint(x: ground.minX, y: ground.minY + over)
            fittingLayoutSize = CGSize(width: ground.width + margin.left + margin.right, height: ground.height + margin.top + margin.bottom)
        }
        showBackdrop(glass)
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        root.frame = CGRect(origin: .zero, size: fittingLayoutSize)
        if ground != wasGround || nextStyle != wasStyle { drawGround(nextStyle) }
        body.frame = CGRect(origin: origin, size: next.size)
        for layer in [list, bar, words, mark] { layer.frame = CGRect(origin: .zero, size: next.size) }
        if was.cells != next.cells || wasStyle != nextStyle || was.size != next.size { drawWords(nextStyle) }
        drawBar(nextStyle)
        drawMark(nextStyle)
        drawHover(nextStyle)
        placePicture(nextStyle)
        placeChristmas(nextStyle)
        placePack(nextStyle)
        if !nextStyle.still { move(from: was, ground: wasGround, above: above, style: nextStyle) }
        CATransaction.commit()
        elements = []
    }

    private func showBackdrop(_ glass: GlassBackdrop?) {
        guard let glass else { backdrop?.isHidden = true; return }
        let frame = CGRect(x: margin.left, y: margin.top, width: glass.size.width, height: glass.size.height)
        if let backdrop {
            if backdrop.rootView != glass { backdrop.rootView = glass }
            backdrop.frame = frame
            backdrop.isHidden = false
        } else {
            let host = BackdropHost(rootView: glass)
            host.sizingOptions = []
            host.frame = frame
            addSubview(host, positioned: .below, relativeTo: surface)
            backdrop = host
        }
    }

    private func drawGround(_ style: CandidateStyle) {
        let on = style.skin != .glass
        for layer in [contact, cast, rim, paper] { layer.isHidden = !on }
        body.mask = on ? bodyMask : nil
        guard on else { return }
        let outline = style.outline(ground), inner = ground.insetBy(dx: style.border, dy: style.border)
        for layer in [contact, cast] { layer.path = outline; layer.shadowPath = outline; layer.fillColor = style.frame; layer.shadowColor = .black }
        cast.shadowOpacity = style.dark ? 0.5 : 0.16
        rim.path = outline; rim.fillColor = style.frame
        paper.path = style.outline(inner); paper.fillColor = style.paper
        bodyMask.path = style.outline(inner.offsetBy(dx: -origin.x, dy: -origin.y))
    }

    private func drawWords(_ style: CandidateStyle) {
        let type = style.type
        words.contentsScale = backing
        words.contents = CandidateBitmap.make(layout.size, scale: backing) { map in
            for cell in layout.cells {
                let middle = cell.frame.midY
                map.text(cell.number, x: cell.numberX, middle: middle, font: type.small, pixel: type.pixelSmall, color: cell.selected ? style.on : style.mute)
                map.text(cell.text, x: cell.textX, middle: middle, font: cell.selected ? type.strong : type.text, pixel: type.pixelText,
                         color: cell.selected ? style.on : style.text)
                if cell.japanese {
                    map.context.setFillColor(cell.selected ? style.on : style.mute)
                    map.context.addPath(CandidateMarks.paw(x: cell.pawX, middle: middle))
                    map.context.fillPath()
                }
            }
        }
    }

    /// The tabs, the count, the arrow and the scroll bar: what stays where it is while the candidates move.
    private func drawBar(_ style: CandidateStyle) {
        bar.contentsScale = backing
        bar.contents = CandidateBitmap.make(layout.size, scale: backing) { map in
            let t = InterfaceText.system, font = style.type.small, pixel = style.type.pixelSmall
            let names = [t("全部", "全部"), t("單字", "单字"), t("詞組", "词组"), t("表情", "表情")]
            for tab in layout.tabs {
                let color = tab.active ? style.text : style.mute
                if tab.kind < 4 {
                    map.text(names[Int(tab.kind)], x: tab.frame.minX + 8, middle: tab.frame.midY, font: font, pixel: pixel, color: color)
                } else {
                    let points = CandidateMarks.tones[Int(tab.tone) - 1].map { CGPoint(x: $0.x + tab.frame.minX + 6, y: $0.y + tab.frame.midY - 6) }
                    map.stroke(points, width: 1.5, color: color)
                    if tab.tone == 1 { map.fill(CGRect(x: tab.frame.minX - 7, y: tab.frame.midY - 6, width: 1, height: 12), style.rule) }
                }
                if tab.active { map.fill(CGRect(x: tab.frame.minX, y: tab.frame.maxY - 2, width: tab.frame.width, height: 2), style.accent) }
            }
            if layout.open {
                let total = String(layout.total)
                map.text(total, x: layout.totalRight - CandidateLine.make(total, font: font).width, middle: layout.arrow?.midY ?? 14, font: font, pixel: pixel, color: style.mute)
            }
            if let arrow = layout.arrow { map.stroke(CandidateMarks.chevron(arrow, up: layout.open), width: 1.7, color: style.mute) }
            if let track = layout.track {
                map.fill(CGRect(x: track.minX + 1, y: track.minY, width: 1, height: track.height), style.rule)
                map.fill(layout.thumb, style.mute)
            }
        }
    }

    private func drawMark(_ style: CandidateStyle) {
        guard let rect = layout.mark else { mark.isHidden = true; return }
        mark.isHidden = false
        mark.colors = style.mark
        mark.startPoint = CGPoint(x: 0.5, y: rect.minY / layout.size.height)
        mark.endPoint = CGPoint(x: 0.5, y: rect.maxY / layout.size.height)
        markMask.frame = mark.bounds
        markMask.path = style.pill(rect)
    }

    private func drawHover(_ style: CandidateStyle) {
        guard let hovered, let cell = layout.cells.first(where: { $0.item == hovered }), !cell.selected else { hoverShape.path = nil; return }
        hoverShape.fillColor = style.hover
        hoverShape.path = style.glyph ? CGPath(rect: cell.frame, transform: nil) : style.pill(cell.frame)
    }

    // MARK: Transitions

    /// The new state is already there and takes keys; only the eye is led to it.
    private func move(from was: CandidateLayout, ground wasGround: CGRect, above: Bool, style: CandidateStyle) {
        let ease = CAMediaTimingFunction(controlPoints: 0.2, 0.8, 0.2, 1)
        func animate(_ layer: CALayer, _ path: String, from: Any, to: Any, _ duration: CFTimeInterval) {
            let animation = CABasicAnimation(keyPath: path)
            animation.fromValue = from; animation.toValue = to; animation.duration = duration; animation.timingFunction = ease
            layer.add(animation, forKey: path)
        }
        switch layout.change {
        case .none: break
        case .open:
            // The glass samples what is behind it, which a mask over it would stop: there only the words come in.
            guard style.skin != .glass else { animate(list, "opacity", from: 0.2, to: 1, 0.12); return }
            let full = root.bounds, hidden = ground.height - wasGround.height
            let mask = CALayer()
            mask.backgroundColor = .black
            mask.frame = full
            root.mask = mask
            let start = CGRect(x: 0, y: above ? hidden : 0, width: full.width, height: full.height - hidden)
            CATransaction.setCompletionBlock { [weak self] in if self?.root.mask === mask { self?.root.mask = nil } }
            animate(mask, "bounds.size.height", from: start.height, to: full.height, 0.12)
            animate(mask, "position.y", from: start.midY, to: full.midY, 0.12)
        case .close: animate(list, "opacity", from: 0.3, to: 1, 0.08)
        case .sift:
            animate(list, "opacity", from: 0.2, to: 1, 0.09)
            animate(list, "transform.translation.x", from: 8, to: 0, 0.09)
        case .scrollDown, .scrollUp:
            animate(list, "opacity", from: 0.4, to: 1, 0.09)
            animate(list, "transform.translation.y", from: layout.change == .scrollDown ? 14 : -14, to: 0, 0.09)
        case .select:
            guard let from = was.mark, let to = layout.mark else { return }
            animate(markMask, "path", from: style.pill(from), to: style.pill(to), 0.08)
            if !chosen.isHidden { animate(chosen, "position", from: CGPoint(x: from.midX, y: from.midY), to: CGPoint(x: to.midX, y: to.midY), 0.08) }
        }
    }

    // MARK: The picture

    /// The window opened: where the journey is now.
    func arrive(characters: Int64) { place = mp_cand_place(characters); voyage?.open() }

    /// A key was handled. Only that there was one shows, never which.
    func react(_ next: Act) {
        typedAt = CACurrentMediaTime()
        voyage?.react(next)
        guard next != .rest else { return }
        act = next; actAt = typedAt
        catAct = next
    }

    private func placePicture(_ style: CandidateStyle) {
        guard scenery else { picture.isHidden = true; timer?.invalidate(); timer = nil; return }
        // Both ends of it are behind the paper's edge, which is the window's frame.
        let width = (ground.width / Self.landStep).rounded(.up) * Self.landStep
        let frame = CGRect(x: ((ground.width - width) / 2).rounded(), y: 1 - Self.land, width: width, height: Self.land - 1)
        let fresh = picture.isHidden || picture.frame.size != frame.size
        picture.isHidden = false
        picture.frame = frame
        // The words go out with this key; the picture follows.
        if fresh || timer == nil { DispatchQueue.main.async { [weak self] in self?.drawPicture() } }
        guard !style.still, timer == nil, CACurrentMediaTime() - typedAt < 3 else { return }
        let timer = Timer(timeInterval: 1.0 / 12, repeats: true) { [weak self] _ in self?.tick() }
        RunLoop.main.add(timer, forMode: .common)
        self.timer = timer
    }

    private func tick() {
        if CACurrentMediaTime() - typedAt > 3 { timer?.invalidate(); timer = nil; act = .rest }
        drawPicture()
    }

    private func drawPicture() {
        guard !picture.isHidden, let style else { return }
        let w = Int(picture.frame.width), h = Int(picture.frame.height)
        guard w > 0, h > 0 else { return }
        if style.skin == .home {
            if voyage?.width != w || voyage?.height != h { voyage = VoyagePicture(width: w, height: h) }
            voyage?.draw(FlightClock.now(still: style.still)) { [weak self] image in
                guard let self, self.style?.skin == .home else { return }
                self.show(image)
            }
            return
        }
        let now = CACurrentMediaTime(), clock = Calendar.current.dateComponents([.hour, .minute], from: Date())
        if now - actAt > (act == .step ? 0.45 : 0.7) { act = .rest }
        if act == .step && !style.still { walked += Float(min(now - walkedAt, 0.1)) * 24 }
        walkedAt = now
        var scene = MPCandPicture(place: place, dark: style.dark ? 1 : 0, hour: Float(clock.hour ?? 10) + Float(clock.minute ?? 0) / 60,
                                  time: style.still ? 0 : Float(now.truncatingRemainder(dividingBy: 3600)), act: style.still ? 0 : act.rawValue, age: Float(now - actAt), walked: walked)
        let pixels = UnsafeMutablePointer<UInt32>.allocate(capacity: w * h)
        mp_cand_picture(&scene, UInt32(w), UInt32(h), pixels)
        let line = UInt32(0xFF000000) | (style.dark ? 0x57534B : 0xB5AFA2)
        for x in (h - 1) * w..<h * w { pixels[x] = line }
        guard let provider = CGDataProvider(dataInfo: nil, data: pixels, size: w * h * 4, releaseData: { _, data, _ in UnsafeMutableRawPointer(mutating: data).deallocate() }) else { pixels.deallocate(); return }
        show(CGImage(width: w, height: h, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: w * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                     bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.noneSkipFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue),
                     provider: provider, decode: nil, shouldInterpolate: false, intent: .defaultIntent))
    }

    private func show(_ image: CGImage?) {
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        picture.contents = image
        CATransaction.commit()
    }

    private func placeChristmas(_ style: CandidateStyle) {
        let on = style.skin == .christmas && !style.contrast
        snow.isHidden = !on
        if on {
            (snow.contentsScale, snow.contents) = (backing, ChristmasArt.image("snow", scale: backing))
            snow.frame = CGRect(x: ground.minX - ChristmasArt.beside, y: ground.minY - ChristmasArt.over, width: ground.width + 2 * ChristmasArt.beside, height: ChristmasArt.snow)
        }
        // On the edge, their feet in the snow; on a narrow card in the middle.
        let left = max(ground.midX - ChristmasArt.seats / 2, ground.maxX - ChristmasArt.inset - ChristmasArt.seats)
        for (layer, (name, x)) in zip(cats, [("mimimo", -5.0), ("momo", 23.0)]) {
            layer.isHidden = !on || !seats
            guard !layer.isHidden else { continue }
            layer.contents = ChristmasArt.image(name, scale: backing)
            layer.frame = CGRect(x: left + x, y: ground.minY + 3 - ChristmasArt.cat, width: ChristmasArt.cat, height: ChristmasArt.cat)
        }
        cats[0].shadowOpacity = style.dark ? 0.42 : 0
    }

    // MARK: A skin package

    /// Room over the window for the cats on its edge.
    private static let seat: CGFloat = 36

    private func placePack(_ style: CandidateStyle) {
        let pack = style.plated
        func lay(_ layer: CALayer, _ kind: SkinPack.Plate, _ box: CGRect?) {
            let picture = box.flatMap { pack?.plate(kind, $0.size, dark: style.dark, scale: backing) }
            layer.isHidden = picture == nil
            guard let picture, let box else { return }
            (layer.contents, layer.contentsCenter, layer.contentsScale) = (picture.image, picture.center, backing)
            layer.frame = box.insetBy(dx: -SkinPack.bleed, dy: -SkinPack.bleed)
        }
        let whole = CGRect(origin: .zero, size: layout.size), rows = Set(layout.cells.map(\.frame.minY)).count
        let top = layout.tabs.map(\.frame.maxY).max() ?? 0
        if rows > 1 || layout.open { lay(plate, .panel, CGRect(x: 4, y: top + 4, width: whole.width - 8, height: whole.height - top - 8)) } else { lay(plate, .row, whole) }
        lay(chosen, .selected, layout.mark)
        mark.isHidden = layout.mark == nil || !chosen.isHidden
        // The words go out with this key; the cats follow, when they have not been drawn yet or were told something.
        guard pack != nil, seats else { seated.isHidden = true; catTimer?.invalidate(); catTimer = nil; return }
        if seated.isHidden || catAct != .rest { wakeCats(after: 0) } else { seatCats() }
    }

    private func seatCats() { seated.frame = catsAt.offsetBy(dx: ground.maxX, dy: ground.minY) }

    private func wakeCats(after wait: TimeInterval) {
        catTimer?.invalidate()
        let timer = Timer(timeInterval: wait, repeats: false) { [weak self] _ in self?.drawCats() }
        RunLoop.main.add(timer, forMode: .common)
        catTimer = timer
    }

    private func drawCats() {
        catTimer = nil
        guard let style, let pack = style.plated else { return }
        let cats = pack.cats(catAct, row: Preferences.shared.candidateTextSize.packRow, dark: style.dark, scale: backing)
        catAct = .rest
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        seated.isHidden = cats == nil
        if let cats { seated.contents = cats.image; catsAt = cats.frame; seatCats() }
        CATransaction.commit()
        if !style.still, let wait = cats?.wait { wakeCats(after: max(wait, 1.0 / 30)) }
    }

    /// The window went away: nothing runs until it is back.
    func rest() {
        timer?.invalidate(); timer = nil
        catTimer?.invalidate(); catTimer = nil
        seated.isHidden = true
        act = .rest; wheel = 0; hovered = nil
        layout = CandidateLayout()
        root.mask = nil
        for layer in [list, markMask] { layer.removeAllAnimations() }
        if var glass = backdrop?.rootView, glass.breathing { glass.breathing = false; backdrop?.rootView = glass; backdrop?.layoutSubtreeIfNeeded() }
    }

    // MARK: Pointer

    private func point(_ event: NSEvent) -> CGPoint {
        let p = convert(event.locationInWindow, from: nil)
        return CGPoint(x: p.x - origin.x, y: p.y - origin.y)
    }

    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        if let tracking { removeTrackingArea(tracking) }
        let area = NSTrackingArea(rect: .zero, options: [.mouseMoved, .mouseEnteredAndExited, .activeAlways, .inVisibleRect], owner: self)
        addTrackingArea(area)
        tracking = area
    }

    private func hover(_ item: Int?) {
        guard hovered != item, let style else { return }
        hovered = item
        CATransaction.begin(); CATransaction.setDisableActions(true); drawHover(style); CATransaction.commit()
        // A shortened candidate is read whole.
        toolTip = item.flatMap { item in layout.cells.first { $0.item == item && $0.text.contains("…") } }.map { fullText($0.item) }
    }
    var fullText: (Int) -> String = { _ in "" }

    override func mouseMoved(with event: NSEvent) {
        let p = point(event)
        hover(layout.cells.first { $0.frame.contains(p) }?.item)
    }
    override func mouseExited(with event: NSEvent) { hover(nil) }

    override func mouseDown(with event: NSEvent) {
        let p = point(event)
        if let cell = layout.cells.first(where: { $0.frame.contains(p) }) { onChoose(cell.item) }
        else if layout.arrow?.contains(p) == true { onToggle() }
        else if let tab = layout.tabs.first(where: { $0.frame.contains(p) }) { onTab(tab) }
    }

    override func scrollWheel(with event: NSEvent) {
        guard layout.track != nil else { return }
        wheel -= event.hasPreciseScrollingDeltas ? event.scrollingDeltaY / 34 : event.scrollingDeltaY.sign == .minus ? -1 : event.scrollingDeltaY == 0 ? 0 : 1
        let rows = Int(wheel.rounded(.towardZero))
        guard rows != 0 else { return }
        wheel -= CGFloat(rows)
        onScroll(rows)
    }

    override func menu(for event: NSEvent) -> NSMenu? { menuBuilder?() }

    // MARK: Accessibility (what VoiceOver reads)

    private var elements: [CandidateElement] = []

    override func isAccessibilityElement() -> Bool { false }
    override func accessibilityRole() -> NSAccessibility.Role? { .list }
    override func accessibilityLabel() -> String? { InterfaceText.system("候選字", "候选字") }
    override func accessibilityChildren() -> [Any]? {
        guard elements.isEmpty else { return elements }
        let t = InterfaceText.system
        func add(_ label: String, _ frame: CGRect, selected: Bool = false, help: String? = nil, _ press: @escaping () -> Void) {
            let element = CandidateElement()
            element.setAccessibilityRole(.button)
            element.setAccessibilityParent(self)
            element.setAccessibilityLabel(label)
            if let help { element.setAccessibilityHelp(help) }
            element.setAccessibilitySelected(selected)
            element.setAccessibilityFrameInParentSpace(frame.offsetBy(dx: origin.x, dy: origin.y))
            element.press = press
            elements.append(element)
        }
        let names = [t("全部", "全部"), t("單字", "单字"), t("詞組", "词组"), t("表情", "表情")]
        let tones = [t("第一聲", "第一声"), t("第二聲", "第二声"), t("第三聲", "第三声"), t("第四聲", "第四声")]
        for tab in layout.tabs {
            add(tab.kind < 4 ? names[Int(tab.kind)] : tones[Int(tab.tone) - 1], tab.frame, selected: tab.active) { [weak self] in self?.onTab(tab) }
        }
        for cell in layout.cells {
            let key = cell.number.replacingOccurrences(of: "⇧", with: "Shift ")
            add(fullText(cell.item) + (cell.japanese ? t("，日語", "，日语") : ""), cell.frame, selected: cell.selected,
                help: key.isEmpty ? nil : t("按 \(key) 選這個", "按 \(key) 选这个")) { [weak self] in self?.onChoose(cell.item) }
        }
        if let arrow = layout.arrow {
            add(layout.open ? t("收起候選", "收起候选") : t("展開候選", "展开候选"), arrow) { [weak self] in self?.onToggle() }
        }
        return elements
    }
}

// MARK: The hint at the caret

/// 中 or 英 at the caret when the way of typing changes; gone after a second.
final class ModeHint {
    private var panel: CandidatePanel?
    private var hiding: DispatchWorkItem?

    func show(_ big: String, _ small: String, caret: NSRect) {
        let screens = CandidateScreen.current
        guard let index = candidateDisplay(for: caret, screens: screens.map(\.frame)) else { return }
        var style = CandidateStyle.current()
        style.skin = .glyph
        let strong = NSFont.systemFont(ofSize: 16, weight: .semibold), plain = NSFont.systemFont(ofSize: 13)
        let first = ceil(CandidateLine.make(big, font: strong).width), second = small.isEmpty ? 0 : ceil(CandidateLine.make(small, font: plain).width) + 7
        let size = CGSize(width: 22 + first + second, height: 32), scale = screens[index].scale
        let image = CandidateBitmap.make(size, scale: scale) { map in
            let box = CGRect(origin: .zero, size: size)
            for (rect, color) in [(box, style.text), (box.insetBy(dx: 1, dy: 1), style.paper)] {
                map.context.setFillColor(color)
                map.context.addPath(CandidateMarks.stepped(rect))
                map.context.fillPath()
            }
            map.text(big, x: 11, middle: 16, font: strong, pixel: false, color: style.text)
            map.text(small, x: 18 + first, middle: 16, font: plain, pixel: false, color: style.mute)
        }
        let panel = self.panel ?? CandidatePanel.make()
        self.panel = panel
        let view = panel.contentView ?? NSView()
        view.wantsLayer = true
        view.layer?.contents = image
        panel.setFrame(candidateFrame(size: size, anchor: caret, bounds: screens[index].visibleFrame), display: true)
        panel.orderFrontRegardless()
        hiding?.cancel()
        let work = DispatchWorkItem { [weak self] in self?.hide() }
        hiding = work
        DispatchQueue.main.asyncAfter(deadline: .now() + 1, execute: work)
    }

    func hide() { hiding?.cancel(); panel?.orderOut(nil) }
}
