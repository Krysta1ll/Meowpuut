import AppKit
import Metal

// 「回家」's picture at the right end of the candidate window: Core's New Year flight (`mp_voyage_*`) at one pixel a point, with
// the whole sky in view and the cats looking over the lower edge. The place depends on the clock alone. Everything is on the
// main thread but the shader's compiling; the GPU hands each picture back without anyone waiting for it.

/// The moment the flight is drawn at. Without motion it is the minute.
enum FlightClock {
    /// Set by the snapshots.
    static var fixed: Date?
    static func now(still: Bool) -> Date {
        let now = fixed ?? Date()
        return still ? Date(timeIntervalSince1970: (now.timeIntervalSince1970 / 60).rounded(.down) * 60) : now
    }
}

final class VoyagePicture {
    private struct Screen { let commands: MTLCommandQueue, pipeline: MTLRenderPipelineState }

    /// Compiled from source once, on `loading`.
    private static let screen: Screen? = {
        guard let device = MTLCreateSystemDefaultDevice(), let commands = device.makeCommandQueue() else { return nil }
        do {
            let library = try device.makeLibrary(source: String(cString: mp_voyage_shader()), options: nil)
            let shape = MTLRenderPipelineDescriptor()
            shape.vertexFunction = library.makeFunction(name: "voyage_vertex")
            shape.fragmentFunction = library.makeFunction(name: "voyage_fragment")
            shape.colorAttachments[0].pixelFormat = .bgra8Unorm
            return Screen(commands: commands, pipeline: try device.makeRenderPipelineState(descriptor: shape))
        } catch {
            NSLog("VoyagePicture: %@", String(describing: error))
            return nil
        }
    }()
    private static let loading = DispatchQueue(label: "app.meowpuut.voyage", qos: .userInitiated)

    private let voyage: OpaquePointer
    let width: Int, height: Int
    private var ready: Screen?
    private var drawing = false

    init?(width: Int, height: Int) {
        // The cats have no key to sit on here: they look over the bar, which is the picture's lower edge.
        var layout = MPVoyageLayout()
        layout.struct_size = MemoryLayout<MPVoyageLayout>.size
        (layout.width, layout.height, layout.cell) = (Float(width), Float(height), 1)
        (layout.count_x, layout.count_y) = (.nan, .nan)
        layout.bar = MPVoyageRect(x: 0, y: Float(height), w: Float(width), h: 0)
        guard let voyage = mp_voyage_create(&layout) else { return nil }
        self.voyage = voyage
        (self.width, self.height) = (width, height)
    }
    deinit { mp_voyage_free(voyage) }

    /// The window came up: what the last word did is over.
    func open() { mp_voyage_open(voyage) }

    /// Only that a key was pressed, never which: it always lands in the middle.
    func react(_ act: CandidateView.Act) {
        let kind = switch act { case .rest: -1; case .step: MP_VOYAGE_PRESS_OTHER; case .pick: MP_VOYAGE_PRESS_CANDIDATE; case .delete: MP_VOYAGE_PRESS_DELETE }
        guard kind >= 0 else { return }
        mp_voyage_press(voyage, UInt32(kind), 0, Float(width) / 2, Float(height) / 2)
    }

    /// Draws the moment and hands it to `done` on the main thread. A moment that finds the last one still being drawn is left out.
    func draw(_ date: Date, done: @escaping (CGImage) -> Void) {
        guard !drawing else { return }
        guard let ready else {
            drawing = true
            Self.loading.async { [weak self] in
                let screen = Self.screen
                DispatchQueue.main.async {
                    guard let self, let screen else { return }
                    (self.ready, self.drawing) = (screen, false)
                    self.draw(date, done: done)
                }
            }
            return
        }
        guard let (buffer, target) = encode(date, on: ready) else { return }
        drawing = true
        buffer.addCompletedHandler { [weak self, width, height] _ in
            let image = Self.image(target, width, height)
            DispatchQueue.main.async {
                self?.drawing = false
                if let image { done(image) }
            }
        }
        buffer.commit()
    }

    private func encode(_ date: Date, on screen: Screen) -> (MTLCommandBuffer, MTLTexture)? {
        let c = Calendar(identifier: .gregorian).dateComponents([.year, .month, .day, .hour, .minute, .second, .nanosecond], from: date)
        var moment = MPVoyageMoment(year: Int32(c.year!), month: UInt32(c.month!), day: UInt32(c.day!), reserved: 0,
                                    second: Double(c.hour! * 3600 + c.minute! * 60 + c.second!) + Double(c.nanosecond!) / 1e9)
        var frame = MPVoyageFrame()
        guard mp_voyage_step(voyage, &moment, &frame, MemoryLayout<MPVoyageFrame>.size) == MP_VOYAGE_OK,
              let pixels = frame.paper, let uniforms = frame.uniforms,
              let paper = texture(.rgba8Unorm, .shaderRead, screen), let target = texture(.bgra8Unorm, .renderTarget, screen),
              let buffer = screen.commands.makeCommandBuffer() else { return nil }
        paper.replace(region: MTLRegionMake2D(0, 0, width, height), mipmapLevel: 0, withBytes: pixels, bytesPerRow: width * 4)
        let pass = MTLRenderPassDescriptor()
        pass.colorAttachments[0].texture = target
        pass.colorAttachments[0].loadAction = .dontCare
        pass.colorAttachments[0].storeAction = .store
        guard let encoder = buffer.makeRenderCommandEncoder(descriptor: pass) else { return nil }
        encoder.setRenderPipelineState(screen.pipeline)
        encoder.setFragmentBytes(uniforms, length: Int(MP_VOYAGE_UNIFORMS) * 16, index: 0)
        encoder.setFragmentTexture(paper, index: 0)
        encoder.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: 3)
        encoder.endEncoding()
        if target.storageMode == .managed, let copy = buffer.makeBlitCommandEncoder() {
            copy.synchronize(resource: target)
            copy.endEncoding()
        }
        return (buffer, target)
    }

    private func texture(_ format: MTLPixelFormat, _ usage: MTLTextureUsage, _ screen: Screen) -> MTLTexture? {
        let shape = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: format, width: width, height: height, mipmapped: false)
        shape.usage = usage
        // An Intel Mac's own graphics card needs managed memory for a render target; shared is right on Apple silicon only.
        shape.storageMode = screen.commands.device.hasUnifiedMemory ? .shared : .managed
        return screen.commands.device.makeTexture(descriptor: shape)
    }

    private static func image(_ target: MTLTexture, _ width: Int, _ height: Int) -> CGImage? {
        var pixels = Data(count: width * height * 4)
        pixels.withUnsafeMutableBytes { target.getBytes($0.baseAddress!, bytesPerRow: width * 4, from: MTLRegionMake2D(0, 0, width, height), mipmapLevel: 0) }
        return CGDataProvider(data: pixels as CFData).flatMap {
            CGImage(width: width, height: height, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: width * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                    bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.noneSkipFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue),
                    provider: $0, decode: nil, shouldInterpolate: false, intent: .defaultIntent)
        }
    }
}
