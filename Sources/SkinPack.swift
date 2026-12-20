import AppKit

// A skin package (.mpskinb) on the candidate window. Core checks it and draws it (`mp_cand_skin_*`); this finds the file, keeps
// the pictures and hands them to CandidateView, which lays them under its own words. A skin never learns what was typed.

final class SkinPack: Equatable {
    /// What goes under the words.
    enum Plate: UInt32 { case row, selected, panel }

    struct Cats {
        var image: CGImage
        /// From the row's top right corner, y down.
        var frame: CGRect
        /// Until the next picture is due; nil: not before something happens.
        var wait: TimeInterval?
    }

    struct Picture {
        var image: CGImage
        /// Where it may be stretched (`CALayer.contentsCenter`).
        var center: CGRect
    }

    private struct Key: Hashable { var plate: Plate, size: CGSize, look: [Float] }

    static let bleed = CGFloat(MP_CAND_SKIN_BLEED)
    /// The companion app puts downloaded packages here; the ones that come with the app are in its resources.
    static var folders: [URL] { [Preferences.directory.appendingPathComponent("Skins"), Bundle.main.resourceURL!.appendingPathComponent("Skins")] }
    /// The one worn, nil when its package is missing or refused: the window is 字景 then.
    private static var worn: (id: String, pack: SkinPack?)?

    static func named(_ id: String) -> SkinPack? {
        if let worn, worn.id == id { return worn.pack }
        let pack = newest(id, off: Preferences.shared.turnedOff).flatMap { try? Data(contentsOf: $0) }.flatMap(SkinPack.init(package:))
        worn = (id, pack)
        return pack
    }

    /// The settings changed: a package may have come, or a newer one.
    static func forget() { worn = nil }

    private static func files(in folders: [URL]) -> [URL] {
        let all = folders.flatMap { (try? FileManager.default.contentsOfDirectory(at: $0, includingPropertiesForKeys: nil)) ?? [] }
        return all.filter { $0.pathExtension == "mpskinb" }
    }

    /// Every skin there is a file for, whether or not Core takes it.
    static func ids(in folders: [URL] = folders) -> Set<String> {
        Set(files(in: folders).map { String($0.lastPathComponent.prefix { $0 != "-" }) })
    }

    /// `<id>-<revision>-<hash>.mpskinb`, the highest revision that was not taken back.
    static func newest(_ id: String, off: Set<String>) -> URL? {
        off.contains("signed-skins") ? nil : files(in: folders)
            .compactMap { url -> (URL, Int)? in
                let parts = url.deletingPathExtension().lastPathComponent.split(separator: "-")
                guard parts.count == 3, parts[0] == id, let revision = Int(parts[1]),
                      !off.contains("skin/\(id)@\(revision)") else { return nil }
                return (url, revision)
            }
            .max { $0.1 < $1.1 }?.0
    }

    private let skin: OpaquePointer
    private let colors: [MPCandSkinColors]
    private var plates: [Key: Picture] = [:]

    init?(package: Data) {
        let client = "macos/" + (Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as! String).split(separator: ".").prefix(2).joined(separator: ".")
        guard let skin = package.withUnsafeBytes({ mp_cand_skin_open($0.bindMemory(to: UInt8.self).baseAddress, $0.count, client) }) else { return nil }
        self.skin = skin
        colors = [0, 1].map { dark in
            var out = MPCandSkinColors()
            mp_cand_skin_colors(skin, Int32(dark), &out)
            return out
        }
    }
    deinit { mp_cand_skin_free(skin) }

    static func == (a: SkinPack, b: SkinPack) -> Bool { a === b }

    func colors(dark: Bool) -> MPCandSkinColors { colors[dark ? 1 : 0] }

    /// The light of a skin may follow the sun: ten minutes at a time is as fine as it shows.
    private func look(dark: Bool, scale: CGFloat) -> MPCandSkinLook {
        let now = Calendar(identifier: .gregorian).dateComponents([.year, .month, .day, .hour, .minute], from: Date())
        return MPCandSkinLook(dark: dark ? 1 : 0, hour: Float(now.hour!) + Float(now.minute! / 10) / 6, year: UInt32(now.year!), month: UInt32(now.month!),
                              day: UInt32(now.day!), scale: Float(scale))
    }

    /// `bleed` larger than `size` on every side. nil: the skin leaves it to the window.
    func plate(_ plate: Plate, _ size: CGSize, dark: Bool, scale: CGFloat) -> Picture? {
        var look = look(dark: dark, scale: scale), out = MPCandSkinPicture()
        func key(_ size: CGSize) -> Key { Key(plate: plate, size: size, look: [Float(look.dark), look.hour, Float(look.day), look.scale]) }
        // One picture serves every width when its middle stretches.
        let any = key(CGSize(width: 0, height: plate == .panel ? 0 : size.height))
        func fits(_ size: CGFloat, _ drawn: Int) -> Bool { (size + 2 * Self.bleed) * scale >= CGFloat(drawn) }
        if let kept = plates[any], fits(size.width, kept.image.width), plate != .panel || fits(size.height, kept.image.height) { return kept }
        if let kept = plates[key(size)] { return kept }
        guard mp_cand_skin_plate(skin, plate.rawValue, Float(size.width), Float(size.height), &look, &out) != 0, let image = Self.image(out) else { return nil }
        let across = 1 / CGFloat(out.width), down = 1 / CGFloat(out.height)
        let center = out.stretches == 0 ? CGRect(x: 0, y: 0, width: 1, height: 1)
            : CGRect(x: 0.5, y: plate == .panel ? 0.5 : 0, width: across, height: plate == .panel ? down : 1)
        if plates.count >= 32 { plates.removeAll() }
        let picture = Picture(image: image, center: center)
        plates[out.stretches == 0 ? key(size) : any] = picture
        return picture
    }

    /// The cats over a row `row` points high after `act`. nil: the skin has none.
    func cats(_ act: CandidateView.Act, row: CGFloat, dark: Bool, scale: CGFloat) -> Cats? {
        var look = look(dark: dark, scale: scale), out = MPCandSkinCats()
        guard mp_cand_skin_cats(skin, act.rawValue, Float(row), &look, CACurrentMediaTime() * 1000, &out) != 0, let image = Self.image(out.picture) else { return nil }
        let (width, height) = (CGFloat(out.width), CGFloat(out.height))
        return Cats(image: image, frame: CGRect(x: -CGFloat(out.right) - width, y: CGFloat(out.top), width: width, height: height),
                    wait: out.wait < 0 ? nil : TimeInterval(out.wait) / 1000)
    }

    private static func image(_ picture: MPCandSkinPicture) -> CGImage? {
        let (width, height) = (Int(picture.width), Int(picture.height))
        return CGDataProvider(data: Data(bytes: picture.pixels, count: width * height * 4) as CFData).flatMap {
            CGImage(width: width, height: height, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: width * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                    bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue),
                    provider: $0, decode: nil, shouldInterpolate: false, intent: .defaultIntent)
        }
    }
}
