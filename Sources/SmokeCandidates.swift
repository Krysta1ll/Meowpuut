import AppKit
import ImageIO
import Metal
import QuartzCore
import UniformTypeIdentifiers

// The candidate window drawn offscreen, and what a key costs:
//
//   .build/Meowpuut.app/Contents/MacOS/Meowpuut --candidate-shots DIR
//
// The checks run with the others under --smoke.

private let screen = CandidateScreen(frame: NSRect(x: 0, y: 0, width: 1728, height: 1117), visibleFrame: NSRect(x: 0, y: 0, width: 1728, height: 1080))
private let caret = NSRect(x: 400, y: 700, width: 1, height: 18)

private func milliseconds(_ body: () -> Void) -> Double {
    let start = DispatchTime.now().uptimeNanoseconds
    body()
    return Double(DispatchTime.now().uptimeNanoseconds - start) / 1e6
}

/// A view as AppKit lays its layers out, glass and shadows included, without putting a window on screen.
private func image(of view: NSView, size: CGSize, background: CGColor) -> CGImage? {
    let host = NSView(frame: CGRect(origin: .zero, size: size))
    host.wantsLayer = true
    host.layer?.backgroundColor = background
    host.addSubview(view)
    view.frame = host.bounds
    let window = NSWindow(contentRect: host.frame, styleMask: [.borderless], backing: .buffered, defer: false)
    window.isReleasedWhenClosed = false
    window.contentView = host
    host.layoutSubtreeIfNeeded()
    host.display()
    CATransaction.flush()
    // SwiftUI finishes its layers and the picture is drawn on later passes of the run loop.
    RunLoop.main.run(until: Date().addingTimeInterval(0.35))
    let width = Int(size.width * 2), height = Int(size.height * 2)
    let descriptor = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .bgra8Unorm, width: width, height: height, mipmapped: false)
    descriptor.usage = [.renderTarget, .shaderRead]
    descriptor.storageMode = .shared
    guard let device = MTLCreateSystemDefaultDevice(), let layer = host.layer, let texture = device.makeTexture(descriptor: descriptor) else { return nil }
    let renderer = CARenderer(mtlTexture: texture, options: nil), root = CALayer()
    renderer.bounds = CGRect(x: 0, y: 0, width: width, height: height)
    root.bounds = renderer.bounds
    root.anchorPoint = .zero
    root.sublayerTransform = CATransform3DMakeScale(2, 2, 1)
    root.addSublayer(layer)
    renderer.layer = root
    CATransaction.flush()
    renderer.beginFrame(atTime: CACurrentMediaTime(), timeStamp: nil)
    renderer.addUpdate(renderer.bounds)
    renderer.render()
    renderer.endFrame()
    // The renderer draws on the GPU in its own time: read until two reads agree.
    let row = width * 4
    var bytes = [UInt8](repeating: 0, count: row * height), previous = [UInt8]()
    for _ in 0..<40 {
        usleep(20_000)
        texture.getBytes(&bytes, bytesPerRow: row, from: MTLRegionMake2D(0, 0, width, height), mipmapLevel: 0)
        if bytes == previous { break }
        previous = bytes
    }
    // Its first row is the bottom one.
    let upright = stride(from: height - 1, through: 0, by: -1).reduce(into: Data(capacity: bytes.count)) { $0.append(contentsOf: bytes[$1 * row..<($1 + 1) * row]) }
    return CGDataProvider(data: upright as CFData).flatMap {
        CGImage(width: width, height: height, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: row, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.noneSkipFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue),
                provider: $0, decode: nil, shouldInterpolate: false, intent: .defaultIntent)
    }
}

func runCandidateShots(directory: String) -> Int32 {
    let out = URL(fileURLWithPath: directory), preferences = Preferences.shared
    try? FileManager.default.createDirectory(at: out, withIntermediateDirectories: true)
    preferences.mixJapanese = true
    preferences.festivalOutfits = false
    preferences.candidateSkin = .glyph
    for tone in [CandidateTone.light, .dark] {
        preferences.candidateTone = tone
        func shot(_ name: String, _ mode: InputMode, _ input: String, keys: [Int32] = [], set: () -> Void = {}, reset: () -> Void = {}) {
            set(); defer { reset() }
            let engine = Engine(mode: mode), controller = CandidatePanelController(engine: engine)
            for key in input.utf8 { engine.key(Int32(key)) }
            controller.layout(caret: caret, start: caret, screens: [screen])
            for key in keys { _ = controller.list.key(key, modifiers: 0); controller.layout(caret: caret, start: caret, screens: [screen]) }
            let url = out.appendingPathComponent("\(tone.rawValue)-\(name).png")
            guard let view = controller.view, let image = image(of: view, size: view.fittingLayoutSize, background: CGColor(gray: tone == .dark ? 0.11 : 1, alpha: 1)),
                  let file = CGImageDestinationCreateWithURL(url as CFURL, UTType.png.identifier as CFString, 1, nil) else { print("沒有畫出 \(name)"); return }
            CGImageDestinationAddImage(file, image, nil)
            CGImageDestinationFinalize(file)
        }
        shot("01-sushi", .pinyin, "sushi")
        shot("02-sushi-open", .pinyin, "sushi", keys: [0xff54])
        shot("03-shi-single", .pinyin, "shi", keys: [0xff54, 0xff09, 0xff54, 0xff53])
        shot("04-m", .pinyin, "m")
        shot("05-few", .pinyin, "ciwei")
        shot("06-mixed", .pinyin, "haokawaii")
        shot("07-long", .pinyin, "womenyiqiquhaibian")
        shot("08-zhuyin", .zhuyin, "a8")
        shot("09-pixel", .pinyin, "nihao", set: { preferences.candidateFace = .pixel }, reset: { preferences.candidateFace = .clear })
        shot("10-no-picture", .pinyin, "nihao", set: { preferences.candidatePicture = false }, reset: { preferences.candidatePicture = true })
        shot("11-column", .pinyin, "nihao", set: { preferences.candidateDirection = .column }, reset: { preferences.candidateDirection = .row })
        shot("12-nine-large", .pinyin, "nihao", set: { preferences.candidateCount = 9; preferences.candidateTextSize = .large }, reset: { preferences.candidateCount = 7; preferences.candidateTextSize = .standard })
        let glass = { preferences.candidateSkin = .glass }, glyph = { preferences.candidateSkin = .glyph }
        shot("21-glass", .pinyin, "sushi", set: glass, reset: glyph)
        shot("22-glass-open", .pinyin, "sushi", keys: [0xff54], set: glass, reset: glyph)
        shot("23-glass-long", .pinyin, "womenyiqiquhaibian", set: glass, reset: glyph)
        shot("24-glass-cloud", .pinyin, "nihao", set: { glass(); preferences.glassShape = .cloud }, reset: { glyph(); preferences.glassShape = .capsule })
        let christmas = { preferences.candidateSkin = .christmas }
        shot("31-christmas", .pinyin, "sushi", set: christmas, reset: glyph)
        shot("32-christmas-open", .pinyin, "sushi", keys: [0xff54], set: christmas, reset: glyph)
        shot("33-christmas-column", .pinyin, "nihao", set: { christmas(); preferences.candidateDirection = .column }, reset: { glyph(); preferences.candidateDirection = .row })
        shot("34-christmas-few", .pinyin, "ciwei", set: christmas, reset: glyph)
        for id in SkinPack.ids().sorted() {
            guard SkinPack.named(id) != nil else { if tone == .light { print("打不開皮膚包 \(id)") }; continue }
            let pack = { preferences.candidateSkin = .pack(id) }
            shot("51-\(id)", .pinyin, "sushi", set: pack, reset: glyph)
            shot("52-\(id)-open", .pinyin, "sushi", keys: [0xff54], set: pack, reset: glyph)
            shot("53-\(id)-column", .pinyin, "nihao", set: { pack(); preferences.candidateDirection = .column }, reset: { glyph(); preferences.candidateDirection = .row })
            shot("54-\(id)-second", .pinyin, "ciwei", keys: [0xff53], set: pack, reset: glyph)
        }
        // 「回家」 looks the same in both tones; each picture is another stop of the flight.
        for (name, day, hour) in tone == .light ? [("41-home-28", 28, 12), ("42-home-29", 29, 12), ("43-home-30", 30, 12)] : [("44-home-31", 31, 12), ("45-home-eve", 31, 23), ("46-home-new-year", 32, 9)] {
            shot(name, .pinyin, "sushi", keys: day == 30 ? [0xff54] : [], set: {
                preferences.candidateSkin = .home
                FlightClock.fixed = Calendar(identifier: .gregorian).date(from: DateComponents(year: 2026, month: 12, day: day, hour: hour))
            }, reset: { glyph(); FlightClock.fixed = nil })
        }
        shot("25-glass-no-cats", .pinyin, "nihao", set: { glass(); preferences.catGlassSkin = false }, reset: { glyph(); preferences.catGlassSkin = true })
    }

    print("每鍵在主執行緒的成本（引擎之外：規則、排版、畫字）：")
    for skin in [CandidateSkin.glyph, .glass, .christmas, .home] + SkinPack.ids().sorted().filter({ SkinPack.named($0) != nil }).map(CandidateSkin.pack) {
        preferences.candidateSkin = skin
        let engine = Engine(mode: .pinyin), controller = CandidatePanelController(engine: engine)
        var typing: [Double] = [], moving: [Double] = [], opening: [Double] = []
        func lay() { controller.layout(caret: caret, start: caret, screens: [screen]); CATransaction.flush() }
        for _ in 0..<6 {
            for word in ["nihao", "sushi", "woxianghekafei", "shi", "jintiantianqi", "mingtianjian"] {
                engine.clear(); controller.list.sync(chosen: true)
                for key in word.utf8 { engine.key(Int32(key)); typing.append(milliseconds(lay)) }
                for _ in 0..<5 { moving.append(milliseconds { _ = controller.list.key(0xff53, modifiers: 0); lay() }) }
                opening.append(milliseconds { _ = controller.list.key(0xff54, modifiers: 0); lay() })
            }
        }
        for (name, samples) in [("打字", typing), ("左右移動", moving), ("展開", opening)] {
            let sorted = samples.sorted()
            print(String(format: "  \(skin.id) \(name)：中位 %.2f ms、P95 %.2f ms、最大 %.2f ms（\(sorted.count) 次）", sorted[sorted.count / 2], sorted[sorted.count * 95 / 100], sorted.last ?? 0))
        }
    }
    return 0
}

/// The checks that run with --smoke.
func runGlyphSmoke(_ h: inout SmokeHarness) {
    h.check(CandidateSkin.stored(nil) == .glyph && CandidateSkin.stored("glass") == .glass && CandidateSkin.stored("soft_gel") == .pack("soft_gel"),
            "候選窗皮膚：沒有的值是字景，glass 是玻璃，其他是皮膚包")
    let rules = ["signed-skins:0:36", "home-scene:37:37", "skin/soft_gel@1:38:4294967295", "noise"]
    h.check(Preferences.turnedOff(rules, build: 36) == ["signed-skins"] && Preferences.turnedOff(rules, build: 37) == ["home-scene"]
            && Preferences.turnedOff(rules, build: 38) == ["skin/soft_gel@1"], "緊急開關只在寫明的版次關掉")
    let refused = SkinPack.ids(in: [Bundle.main.resourceURL!.appendingPathComponent("Skins")]).filter { SkinPack.named($0) == nil }
    h.check(refused.isEmpty, "內建的皮膚包都打得開\(refused.isEmpty ? "" : "；打不開：" + refused.sorted().joined(separator: " "))")
    h.check(SkinPack.newest("soft_gel", off: ["signed-skins"]) == nil && SkinPack.newest("soft_gel", off: ["skin/soft_gel@1"]) == nil
            && (SkinPack.newest("soft_gel", off: []) != nil) == (SkinPack.newest("soft_gel", off: ["skin/soft_gel@9"]) != nil), "收回的皮膚包不用，別的版次照用")
    h.check(PixelType.bundled, "俐方體 11 在 App 裡")
    h.check(applyAppearance("count:9") && Preferences.shared.candidateCount == 9 && !applyAppearance("count:8") && applyAppearance("count:7")
            && applyAppearance("direction:column") && applyAppearance("direction:row") && applyAppearance("face:pixel") && applyAppearance("face:clear")
            && applyAppearance("picture:off") && applyAppearance("picture:on"), "候選窗的數量、方向、字體、風景可從選單改")
    // Full screen: the front window of the typed-in app covers a display.
    let screen = CGRect(x: 0, y: 0, width: 1512, height: 982)
    let big = FullScreenProbe.Window(pid: 7, frame: screen), small = FullScreenProbe.Window(pid: 7, frame: CGRect(x: 100, y: 80, width: 900, height: 600))
    let other = FullScreenProbe.Window(pid: 9, frame: screen)
    h.check(FullScreenProbe.isFullScreen(windows: [big], screens: [screen], frontPID: 7)
            && !FullScreenProbe.isFullScreen(windows: [small, big], screens: [screen], frontPID: 7)
            && !FullScreenProbe.isFullScreen(windows: [other, small], screens: [screen], frontPID: 7)
            && !FullScreenProbe.isFullScreen(windows: [], screens: [screen], frontPID: 7),
            "全螢幕偵測：前景 App 的最前視窗蓋滿一個螢幕才算，別的 App 或小視窗不算")
}
