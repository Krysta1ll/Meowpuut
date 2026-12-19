import Foundation

enum InputBackendKind: String, CaseIterable, Identifiable {
    case meowpuut = "Meowpuut"
    var id: Self { self }
}

enum InputMode: String, CaseIterable, Identifiable {
    case zhuyin, pinyin, japanese
    case nineKey = "nine-key"
    static var allCases: [Self] {
        #if os(iOS)
        [.zhuyin, .pinyin, .japanese, .nineKey]
        #else
        [.zhuyin, .pinyin, .japanese]
        #endif
    }
    var id: Self { self }
    var title: String {
        switch self {
        case .zhuyin: return "注音"
        case .pinyin: return "拼音"
        case .nineKey: return Preferences.shared.simplified ? "九键拼音" : "九鍵拼音"
        case .japanese: return "日本語 · ローマ字"
        }
    }
    var schema: String {
        switch self {
        case .zhuyin: return "bopomofo"
        case .pinyin: return "meowpuut_pinyin"
        case .nineKey: return "meowpuut_nine_key"
        case .japanese: return "jaroomaji"
        }
    }
}

protocol InputBackend: AnyObject {
    func snapshot() -> Snapshot
    func candidates(limit: Int) -> [IndexedCandidate]
    func setSimplified(_ simplified: Bool)
    func key(_ key: Int32, modifiers: Int32) -> Bool
    func clear()
    func commit()
    func choose(_ index: Int) -> Bool
    func priorityGroup(_ index: Int) -> Int
    func compactJapanese() -> IndexedCandidate?
    func predict(context: String, limit: Int) -> [String]
    var inputText: String? { get }
    /// The core's session for the Chinese reading, for the candidate window's tones.
    var session: OpaquePointer? { get }
}
extension InputBackend {
    func priorityGroup(_ index: Int) -> Int { 0 }
    func compactJapanese() -> IndexedCandidate? { nil }
    func predict(context: String, limit: Int) -> [String] { [] }
    /// The uncommitted input as written (ㄋㄧˇㄏㄠˇ for Zhuyin), when known.
    var inputText: String? { nil }
    var session: OpaquePointer? { nil }
}

/// A read-only mapping of a whole file, unmapped on deinit. The lexicon's
/// pages then count as file-backed memory instead of heap. A file in use must
/// be replaced by rename, not rewritten in place.
final class MappedFile {
    let base: UnsafeMutableRawPointer
    let size: Int

    init?(url: URL) {
        let fd = open(url.path, O_RDONLY)
        guard fd >= 0 else { return nil }
        defer { close(fd) }
        var info = stat()
        guard fstat(fd, &info) == 0, info.st_size > 0 else { return nil }
        let size = Int(info.st_size)
        guard let base = mmap(nil, size, PROT_READ, MAP_PRIVATE, fd, 0), base != MAP_FAILED else { return nil }
        self.base = base
        self.size = size
    }

    deinit { munmap(base, size) }
}

final class NativeBackend: InputBackend {
    private static let lock = NSLock()
    private static var zhuyinLexicon: OpaquePointer?
    private static var pinyinLexicon: OpaquePointer?

    private static func load(_ name: String, pinyin: Bool) -> OpaquePointer? {
        // The file in the bundle is read-only: the engine reads the mapping in
        // place and keeps it until the lexicon and every session using it are
        // destroyed; then it calls the release callback, which unmaps it.
        if let bundled = Bundle.main.url(forResource: "mimo_base", withExtension: "bin"),
           let file = MappedFile(url: bundled) {
            let context = Unmanaged.passRetained(file).toOpaque()
            let lex = mpn_lexicon_create_from_base_in_place(
                file.base.assumingMemoryBound(to: CChar.self), file.size, pinyin ? 1 : 0,
                { context in
                    guard let context else { return }
                    Unmanaged<MappedFile>.fromOpaque(context).release()
                }, context)
            if let lex { return lex }
        }
        if let binURL = Bundle.main.url(forResource: name, withExtension: "bin"),
           let data = try? Data(contentsOf: binURL, options: .mappedIfSafe), !data.isEmpty {
            let lex = data.withUnsafeBytes { raw -> OpaquePointer? in
                guard let ptr = raw.baseAddress?.assumingMemoryBound(to: CChar.self) else { return nil }
                return mpn_lexicon_create(ptr, raw.count)
            }
            if let lex { return lex }
        }
        guard let url = Bundle.main.url(forResource: name, withExtension: "tsv"),
              let text = try? String(contentsOf: url, encoding: .utf8) else { return nil }
        let byteCount = text.utf8.count
        return text.withCString { cstr in
            mpn_lexicon_create(cstr, byteCount)
        }
    }
    /// Attaches an optional hot-update delta overlay (`meownano_hot_delta.bin`, `MEOWDLTA-V1`).
    private static func withHotDelta(_ lexicon: OpaquePointer) -> OpaquePointer {
        let deltaURL = Preferences.directory.appendingPathComponent("meownano_hot_delta.bin")
        if let file = MappedFile(url: deltaURL) {
            _ = mpn_lexicon_attach_hot_delta(
                lexicon, file.base.assumingMemoryBound(to: CChar.self), file.size,
                { context in
                    guard let context else { return }
                    Unmanaged<MappedFile>.fromOpaque(context).release()
                }, Unmanaged.passRetained(file).toOpaque())
        }
        return lexicon
    }
    /// A session on the lexicon for `mode`, loading it if needed. The session
    /// is made under the lock, so releaseInactiveLexicons cannot destroy the
    /// lexicon before the session holds it.
    private static func makeSession(for mode: InputMode) -> OpaquePointer? {
        lock.lock()
        defer { lock.unlock() }
        let lexicon: OpaquePointer?
        if mode == .pinyin || mode == .nineKey {
            if pinyinLexicon == nil { pinyinLexicon = load("native-pinyin", pinyin: true).map(withHotDelta) }
            lexicon = pinyinLexicon
        } else {
            if zhuyinLexicon == nil { zhuyinLexicon = load("native-zhuyin", pinyin: false).map(withHotDelta) }
            lexicon = zhuyinLexicon
        }
        return lexicon.flatMap { mode == .nineKey ? mpn_nine_key_session_create($0) : mpn_session_create($0) }
    }
    /// Heap held by the lexicons that are loaded now (memory diagnostics).
    static var loadedLexiconHeapBytes: Int {
        lock.lock()
        defer { lock.unlock() }
        return [zhuyinLexicon, pinyinLexicon].compactMap { $0 }.reduce(0) { $0 + mpn_lexicon_heap_bytes($1) }
    }
    static func releaseInactiveLexicons(keeping activeMode: InputMode?) {
        lock.lock()
        defer { lock.unlock() }
        if activeMode != .pinyin, activeMode != .nineKey, let lex = pinyinLexicon {
            mpn_lexicon_destroy(lex)
            pinyinLexicon = nil
        }
        if activeMode != .zhuyin, let lex = zhuyinLexicon {
            mpn_lexicon_destroy(lex)
            zhuyinLexicon = nil
        }
    }
    private let handle: OpaquePointer
    var session: OpaquePointer? { handle }
    private let mode: InputMode
    private var punctuation = ""
    private var simplified = Preferences.shared.simplified
    /// What the session's learned words were taught from: choice memory's revision, whether it is on, the script.
    private var learnedFrom: (revision: UInt64, enabled: Bool, simplified: Bool)?

    /// 中日混打, fixed when the session is made: with it off no Japanese word is registered with the core.
    let mixJapanese: Bool

    init(mode: InputMode = .zhuyin, mixJapanese: Bool = Preferences.shared.mixJapanese) throws {
        self.mode = mode
        self.mixJapanese = mixJapanese
        Self.releaseInactiveLexicons(keeping: mode)
        guard let handle = Self.makeSession(for: mode) else { throw CocoaError(.fileReadCorruptFile) }
        self.handle = handle
        if mixJapanese, mode == .pinyin || mode == .nineKey, let japanese = JapaneseLexicon.shared {
            _ = mpn_session_add_japanese_mixed(handle, japanese)
        }
        syncLearnedWords()
    }

    deinit { mpn_session_destroy(handle) }

    /// Teaches the session the words the person settled on (曉雯 for xiaowen), so they lead inside longer
    /// inputs too. Relearned only when choice memory, its switch or the script changed, not on every key.
    private func syncLearnedWords() {
        guard mode == .pinyin || mode == .zhuyin else { return }
        let now = (revision: ChoiceMemory.shared.revision, enabled: Preferences.shared.rememberChoices, simplified: simplified)
        if let learnedFrom, learnedFrom == now { return }
        learnedFrom = now
        mpn_clear_learned_words(handle)
        let scheme = (mode == .pinyin ? "py:" : "") + (simplified ? "s:" : "t:")
        for word in ChoiceMemory.shared.learnedWords(scheme: scheme) {
            _ = mpn_learn_word(handle, word.reading, word.text, UInt32(word.uses))
        }
    }
    func snapshot() -> Snapshot {
        let page = mpn_page(handle)
        let size = 7
        let count = mpn_candidate_count(handle)
        let start = page * size
        let end = min(count, start + size)
        let input = String(cString: mpn_input(handle))
        let bytes = Array(input.utf8)
        let visible = (start..<end).map { candidate($0, bytes: bytes) }
        var japanese: [String] = []
        var weights: [String: Int] = [:]
        if mode == .nineKey {
            var info = MPNCandidateInfo()
            for index in 0..<count {
                guard mpn_candidate_info(handle, index, &info, MemoryLayout<MPNCandidateInfo>.size) != 0,
                      info.consumed_bytes == UInt64(bytes.count) else { continue }
                let text = String(cString: mpn_candidate(handle, index))
                if info.kind == MPN_CANDIDATE_JAPANESE.rawValue { japanese.append(text) }
                else { weights[text] = Int((info.score * 700).rounded()) }
            }
        }
        let committed = String(cString: mpn_committed(handle)) + punctuation
        punctuation = ""
        mpn_clear_commit(handle)
        return Snapshot(preedit: String(cString: mpn_preedit(handle)), commit: committed,
                        candidates: visible.map(\.text), candidateDetails: visible, page: page, lastPage: end == count,
                        input: input, pageSize: size, candidateWeights: weights, japaneseCandidates: japanese,
                        preferredCompleteMixed: visible.first.flatMap { $0.source == 1 ? $0.text : nil })
    }
    func candidates(limit: Int) -> [IndexedCandidate] {
        let bytes = Array(String(cString: mpn_input(handle)).utf8)
        return (0..<min(max(0, limit), mpn_candidate_count(handle))).map { candidate($0, bytes: bytes) }
    }
    private func candidate(_ index: Int, bytes: [UInt8]) -> IndexedCandidate {
        let text = String(cString: mpn_candidate(handle, index))
        var info = MPNCandidateInfo()
        var metadata: CandidateMetadata?
        if mpn_candidate_info(handle, index, &info, MemoryLayout<MPNCandidateInfo>.size) != 0,
           bytes.allSatisfy({ $0 < 128 }),
           let consumed = Int(exactly: info.consumed_bytes),
           let offset = Int(exactly: info.remaining_offset_bytes),
           consumed <= bytes.count, offset <= bytes.count {
            metadata = CandidateMetadata(kind: info.kind, scoreKind: info.score_kind, score: info.score,
                                         consumedBytes: consumed, remainingOffsetBytes: offset,
                                         remainingInput: String(decoding: bytes.dropFirst(offset), as: UTF8.self))
        }
        let japanese = mode == .nineKey && info.kind == MPN_CANDIDATE_JAPANESE.rawValue
        return IndexedCandidate(index: index, text: text, backendIndex: index, source: japanese ? 1 : 0, metadata: metadata)
    }
    func consumedInputBytes(_ index: Int) -> Int {
        guard index >= 0 else { return 0 }
        return mpn_candidate_consumed(handle, index)
    }
    func setSimplified(_ simplified: Bool) {
        self.simplified = simplified
        mpn_set_simplified(handle, simplified ? 1 : 0)
    }
    var segmentContext: String { String(cString: mpn_segment_context(handle)) }
    var currentInput: String { String(cString: mpn_input(handle)) }
    var inputText: String? { String(cString: mpn_input_text(handle)) }
    func setSegmentContext(_ context: String) {
        context.withCString { mpn_set_segment_context(handle, $0) }
    }
    func mixedPinyin(_ reading: String, simplified: Bool) -> String? {
        guard mixJapanese, mode == .pinyin else { return nil }
        let result = reading.withCString { String(cString: mpn_mixed_pinyin(handle, $0, simplified ? 1 : 0)) }
        return result.isEmpty ? nil : result
    }
    func mixedPinyinPrefix(_ reading: String, simplified: Bool) -> (text: String, consumed: Int)? {
        guard mixJapanese, mode == .pinyin else { return nil }
        var consumed = 0
        let result = reading.withCString { String(cString: mpn_mixed_pinyin_prefix(handle, $0, simplified ? 1 : 0, &consumed)) }
        return result.isEmpty || consumed == 0 ? nil : (result, consumed)
    }
    func key(_ key: Int32, modifiers: Int32) -> Bool {
        syncLearnedWords()
        if mode == .pinyin, key == 44 || key == 46 || key == 59 {
            mpn_commit(handle)
            punctuation = key == 44 ? "，" : key == 46 ? "。" : "；"
            return true
        }
        let normalized = mode == .pinyin && (65...90).contains(key) ? key + 32 : key
        return mpn_key(handle, normalized) != 0
    }
    func clear() { punctuation = ""; mpn_clear(handle) }
    func commit() { mpn_commit(handle) }
    func choose(_ index: Int) -> Bool { mpn_choose(handle, index) != 0 }
    func predict(context: String, limit: Int) -> [String] {
        guard !context.isEmpty, limit > 0 else { return [] }
        let count = context.withCString { mpn_predict(handle, $0, limit) }
        guard count > 0 else { return [] }
        return (0..<count).compactMap { index in
            let text = String(cString: mpn_prediction(handle, index))
            return text.isEmpty ? nil : text
        }
    }
    func exactDictionary(input: String, simplified: Bool, limit: Int = 256) -> [String: Int] {
        guard !input.isEmpty, limit > 0 else { return [:] }
        let count = input.withCString { mpn_lookup_exact(handle, $0, simplified ? 1 : 0, limit) }
        guard count > 0 else { return [:] }
        var result: [String: Int] = Dictionary(minimumCapacity: count)
        for index in 0..<count {
            let text = String(cString: mpn_exact_text(handle, index))
            if !text.isEmpty {
                let weight = Int(mpn_exact_weight(handle, index))
                result[text] = max(result[text] ?? 0, weight)
            }
        }
        return result
    }
}

enum EnglishEvidence {
    private static let words = Set("am me us my he she his her him they them their all no so any how why where when if then also learning learned beautiful important amazing wonderful emoji emojis emoticon emoticons markdown screenshot screenshots configuration compatibility hello world this that these those is are was were a an the and or but for from with without please thanks thank you your we our it its to of in on at as be been not can could would should will have has had do does did need want use using test testing search music anime download update install settings keyboard input method candidate candidates development developer programming program application applications information international internationalization performance optimization computer computers macos windows iphone internet website browser code swift python javascript typescript function return const import class string github codex openai meowpuut good morning night today tomorrow really working work works example examples english sentence sentences word words".split(separator: " ").map(String.init))
    static func prefers(_ raw: String, context: Bool, chinese: Bool, japanese: Bool) -> Bool {
        guard raw.count > 1, raw.count <= 128, raw.utf8.allSatisfy({ (65...90).contains($0) || (97...122).contains($0) || $0 == 39 }), !japanese else { return false }
        let lower = raw.lowercased()
        if context && words.contains(lower) { return true }
        guard !chinese else { return false }
        if words.contains(lower) && (raw.count >= 4 || context || raw == "I" || lower == "the") { return true }
        guard raw.count >= 6 else { return false }
        let chars = Array(raw)
        if zip(chars, chars.dropFirst()).contains(where: { $0.isLowercase && $1.isUppercase }) { return true }
        let ending = ["tion", "ment", "ness", "ful", "less", "ous", "ally", "able", "ible", "ity"].contains(where: lower.hasSuffix)
        let cluster = ["ght", "ck", "str", "spl", "ll", "tt", "ff", "pp", "mm", "dd"].contains(where: lower.contains)
        return ending || cluster
    }
}
