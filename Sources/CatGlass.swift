import AppKit
import SwiftUI

// The ground of the glass candidate window (docs/DESIGN.md): the Liquid Glass bar with 米米莫 and 莫莫 on its edge, and the
// panel it becomes when every candidate is shown. The words on it are drawn by CandidateView.swift.

/// Cat sprites copied into Contents/Resources by scripts/build.sh.
enum DesktopCatArt {
    private static var cache: [String: NSImage] = [:]

    static func image(_ name: String) -> NSImage? {
        if let hit = cache[name] { return hit }
        let image = Bundle.main.image(forResource: NSImage.Name(name))
        if let image { cache[name] = image }
        return image
    }

    /// Pictures that stand in for the bundle's, by sprite name (as
    /// CatArt.pictures on iOS).
    static var pictures: [String: NSImage] = [:]

    /// The picture for a sprite. With `CatArt.sprite` this is where a cat's
    /// look comes from.
    static func picture(_ sprite: CatSprite) -> Image {
        (pictures[sprite.name] ?? image(sprite.name)).map { Image(nsImage: $0) } ?? Image(systemName: "cat")
    }
}

/// How the window is drawn. The installed input method follows the system
/// settings; the preview and the snapshots set each one to check that path.
struct CandidateLook: Equatable {
    var dark = false
    /// Reduce Transparency or Increase Contrast: opaque glass, no caustic.
    var opaque = false
    /// Increase Contrast: darker outlines and full-strength secondary text.
    var contrast = false
    /// Reduce Motion: the cats do not breathe; only fades remain.
    var still = false

    var text: Color {
        if contrast { return dark ? .white : .black }
        return CandidateInk.text(dark: dark)
    }
    var secondary: Color {
        if contrast { return text.opacity(0.85) }
        return CandidateInk.secondary(dark: dark)
    }
    var outline: Color { (dark ? Color.white : Color.black).opacity(0.7) }

    /// A tone under the glass. On the desktop anything can be behind the
    /// window: without this, dark glass over a white page (or light glass
    /// over a black one) turns mid grey and the candidates lose contrast.
    func floor(_ strength: GlassStrength) -> Color {
        let amount: Double = switch (strength, dark) {
        case (.soft, false): 0.62
        case (.balanced, false): 0.52
        case (.vivid, false): 0.36
        case (.soft, true): 0.74
        case (.balanced, true): 0.64
        case (.vivid, true): 0.46
        }
        return dark ? Color(red: 0.169, green: 0.153, blue: 0.161).opacity(amount) : Color.white.opacity(amount)
    }
}

/// The glass, the festival's ornaments and the cats, sized for one layout of the window.
struct GlassBackdrop: View, Equatable {
    @ObservedObject private var preferences = Preferences.shared
    /// Which cats 喵撲貓窩 has out on the desk (Sources/DeskPulse.swift): in 乙 Mimimo is not drawn here then.
    @ObservedObject private var seats = GlassSeats.shared
    /// The room the cats have is part of it.
    let size: CGSize
    let ground: CGRect
    /// From the top to the layout's own top.
    let contentTop: CGFloat
    let stage: CatStage
    private let panel: Bool
    private let look: CandidateLook
    private let cats: Bool
    /// The day the cats' arrangement is for; set when the window comes up, so they never move while something is being typed.
    private let day: Int
    /// False while the window is hidden, so the cats stop breathing.
    var breathing: Bool

    static func == (a: Self, b: Self) -> Bool {
        a.size == b.size && a.ground == b.ground && a.stage == b.stage && a.panel == b.panel && a.look == b.look && a.cats == b.cats && a.day == b.day && a.breathing == b.breathing
    }

    init(layout: CandidateLayout, style: CandidateStyle, cats: Bool, day: Int, breathing: Bool) {
        let preferences = Preferences.shared, text = preferences.candidateTextSize, window = preferences.candidateWindowSize
        let height = window.glass(text), top = cats ? Desk.glassTop : 4
        let closedRow = layout.cells.last.map { $0.frame.minY == layout.cells[0].frame.minY } ?? true
        panel = layout.open || !closedRow
        // The open panel's corners are the capsule's, so the cats sit on it as they do on the bar.
        // On a shorter bar no cat finds a level seat between the waves or bumps.
        let shape: GlassShape = panel || layout.size.width < 230 ? .capsule : preferences.glassShape
        let band = CandidateGlassShape.contentBand(shape, height: height), middle = top + (band.top + band.bottom) / 2
        contentTop = panel ? top + Desk.panelInset : middle - layout.size.height / 2
        ground = CGRect(x: 0, y: top, width: layout.size.width, height: panel ? layout.size.height + 2 * Desk.panelInset : height)
        size = CGSize(width: ground.width, height: ground.maxY + (cats ? 2 : 4))
        let pill = window.pill(text), arrow = layout.arrow ?? .zero, last = layout.arrow?.minX ?? layout.cells.last?.frame.maxX ?? ground.width
        stage = CatStage(size: CGSize(width: ground.width, height: top + height + 2), glass: CGRect(x: 0, y: top, width: ground.width, height: height),
                         shape: shape, unit: height / 46, room: top - 1.5,
                         row: CGRect(x: Desk.lead, y: middle - pill / 2, width: max(1, last - Desk.lead), height: pill),
                         arrow: CGRect(x: arrow.midX - 6, y: middle - 3.5, width: 12, height: 7))
        look = CandidateLook(dark: style.dark, opaque: style.opaque, contrast: style.contrast, still: style.still)
        self.cats = cats
        self.day = day
        self.breathing = breathing
    }

    private var festival: FestivalTheme? { Festivals.theme(wardrobe: preferences.festivalWardrobe) }

    var body: some View {
        ZStack(alignment: .topLeading) {
            Group {
                if panel {
                    DeskPanelGlass(look: look, strength: preferences.glassStrength, tint: preferences.candidatePalette.color(dark: look.dark)).equatable()
                } else {
                    bar
                }
            }
            .frame(width: ground.width, height: ground.height)
            .offset(y: ground.minY)
            if cats {
                if let ends = festival?.ends, !panel {
                    FestivalEndsView(placed: FestivalEndsLayout.place(ends, glass: stage.glass, shape: stage.shape, width: size.width,
                                                                      left: stage.row.minX, right: stage.arrow.maxX))
                }
                CatFigures(places: places, size: stage.size, glass: stage.glass, shape: stage.shape, dark: look.dark, shadows: !look.opaque,
                           breathing: breathing, picture: DesktopCatArt.picture)
            }
        }
        .frame(width: size.width, height: size.height, alignment: .topLeading)
        .environment(\.colorScheme, look.dark ? .dark : .light)
        .accessibilityHidden(true)
    }

    private var bar: some View {
        let style = stage.shape, shape = CandidateGlassShape(style: style), palette = preferences.candidatePalette
        return ZStack {
            if look.opaque {
                // The opaque bar still floats: the shared material leaves its shadow out here.
                shape.fill(Color(red: 0.24, green: 0.16, blue: 0.27).opacity(look.dark ? 0 : 0.14))
                    .blur(radius: 6).offset(y: 4).padding(.horizontal, 6)
                if look.dark { shape.fill(Color.black.opacity(0.45)).blur(radius: 7).offset(y: 4).padding(.horizontal, 6) }
            } else {
                // A thin shadow all round keeps the outline on a white page.
                shape.fill(Color.black.opacity(look.dark ? 0.35 : 0.13)).blur(radius: 1.3).offset(y: 0.6)
                shape.fill(look.floor(preferences.glassStrength))
            }
            LiquidGlassBar(style: style, dark: look.dark, accessible: look.opaque,
                           strength: preferences.glassStrength, tint: palette.color(dark: look.dark))
                .equatable()
            if look.contrast { shape.stroke(look.outline, lineWidth: 1) }
        }
    }

    /// The cats on the glass, without Mimimo while she walks the top edge of your window on the desk (FINAL.md §4.2 乙).
    /// There is no arrangement for one cat: Momo keeps her seat and Mimimo's stays empty.
    private var places: [CatPlacement] {
        GlassSeats.seated(arranged, seats: seats.desk, typingSeat: preferences.defaults.string(forKey: "typingSeat"))
    }

    /// The day's arrangement is chosen among those that fit a bar of ordinary width, so it stays the same while the bar
    /// grows with the candidates; on a bar too short for it, the first arrangement that fits is shown.
    private var arranged: [CatPlacement] {
        // On a festival day the dressed pair sits at the two ends, as on iOS.
        if let theme = festival, let places = CatArrangement.named("ends")?.place(on: stage, sprite: { cat, pose in
            theme.catSprite(cat) ?? CatArt.sprite(cat, pose)
        }) {
            for sprite in [theme.mimimo, theme.momo] where DesktopCatArt.pictures[sprite.image] == nil {
                guard let picture = FestivalImages.image(sprite.image) else { continue }
                DesktopCatArt.pictures[sprite.image] = NSImage(cgImage: picture, size: sprite.size)
            }
            return places
        }
        var usual = stage
        usual.size.width = 360; usual.glass.size.width = 360; usual.row.size.width = 290; usual.arrow.origin.x = 310
        let today = CatSchedule.arrangement(setting: preferences.catPlacement, day: day, on: usual)?.arrangement
        return today?.place(on: stage) ?? CatArrangement.all.lazy.compactMap { $0.place(on: stage) }.first ?? []
    }
}

/// The glass behind the expanded candidates: the bar's material on a rounded rectangle.
private struct DeskPanelGlass: View, Equatable {
    var look: CandidateLook
    var strength: GlassStrength
    /// The palette's colour: the dark panel's rim, as on the bar.
    var tint: Color

    var body: some View {
        let shape = RoundedRectangle(cornerRadius: Desk.panelCorner, style: .continuous)
        let dark = look.dark
        let smoke = Color(red: 0.227, green: 0.188, blue: 0.172)
        let rim = tint.blend(.white, 0.25)
        let amount: Double = switch strength { case .soft: 0.34; case .balanced: 0.20; case .vivid: 0.08 }
        ZStack {
            shape.fill(Color(red: 0.24, green: 0.16, blue: 0.27).opacity(dark ? 0 : 0.13))
                .blur(radius: 8).offset(y: 5).padding(.horizontal, 6)
            if dark { shape.fill(Color.black.opacity(0.5)).blur(radius: 9).offset(y: 5).padding(.horizontal, 6) }
            if look.opaque {
                shape.fill(dark ? Color(red: 0.169, green: 0.153, blue: 0.161) : Color(red: 0.957, green: 0.949, blue: 0.965))
            } else {
                shape.fill(Color.black.opacity(dark ? 0.35 : 0.13)).blur(radius: 1.3).offset(y: 0.6)
                if #available(macOS 26, *) {
                    shape.fill(look.floor(strength))
                    shape.fill(dark ? smoke.opacity(amount + 0.12) : Color.white.opacity(amount))
                        .glassEffect(dark ? Glass.regular.tint(smoke.opacity(0.55)) : Glass.regular, in: shape)
                } else {
                    // Before macOS 26: frosted material under the same fills (docs/DESIGN.md §3).
                    shape.fill(.ultraThinMaterial).environment(\.colorScheme, dark ? .dark : .light)
                    shape.fill(look.floor(strength))
                    shape.fill(dark ? smoke.opacity(amount + 0.12) : Color.white.opacity(amount))
                }
                shape.fill(LinearGradient(colors: [.white.opacity(dark ? 0.07 : 0.26), .white.opacity(dark ? 0 : 0.05)],
                                          startPoint: .top, endPoint: .bottom))
            }
            shape.stroke(LinearGradient(colors: dark ? [rim.opacity(0.85), rim.opacity(0.18)] : [Color.white, Color.white.opacity(0.45)],
                                        startPoint: .topLeading, endPoint: .bottomTrailing), lineWidth: 1.2)
            if look.contrast { shape.stroke(look.outline, lineWidth: 1) }
        }
        .allowsHitTesting(false)
        .accessibilityHidden(true)
    }
}

extension GlassSeats {
    /// The cats the glass draws: the arrangement's places, Mimimo's left out
    /// while 喵撲貓窩 has her on the desk (showsMimimo). Momo keeps her place.
    static func seated(_ places: [CatPlacement], seats: DeskSeats?, typingSeat: String?) -> [CatPlacement] {
        showsMimimo(seats, typingSeat: typingSeat) ? places : places.filter { $0.cat != .mimimo }
    }
}
