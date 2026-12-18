import Foundation

/// Opt-in on-demand local OpenAI-compatible text rewriter for macOS Meowpuut.
///
/// Never runs on the per-keystroke hot path: only invoked asynchronously when the user
/// explicitly triggers a rewrite shortcut while `localAIEnabled` is turned on.
final class LocalAIRewriter {
    enum Mode: String, CaseIterable {
        case polish
        case formal
        case english
        case concise

        var instruction: String {
            switch self {
            case .polish:
                return "修正錯別字與語病，讓句子更自然通順；嚴格保持原意與原本的繁體/簡體字形，只輸出改寫結果，不要任何解釋或引號。"
            case .formal:
                return "改寫為得體、專業且禮貌的商務/書信語氣；保持原意與原本的繁體/簡體字形，只輸出改寫結果，不要任何解釋或引號。"
            case .english:
                return "翻譯為自然、地道的英文表達；只輸出英文結果，不要任何解釋或引號。"
            case .concise:
                return "精簡贅字，保留核心資訊，讓表達更俐落；保持原本的繁體/簡體字形，只輸出改寫結果，不要任何解釋或引號。"
            }
        }
    }

    struct Config {
        var baseURL: URL
        var apiKey: String
        var model: String?
        var timeoutSeconds: TimeInterval = 15.0

        static func resolve(baseURLString: String? = nil, apiKey: String? = nil, model: String? = nil) -> Config? {
            let trimmedURL = (baseURLString ?? "").trimmingCharacters(in: .whitespacesAndNewlines)
            let trimmedKey = (apiKey ?? "").trimmingCharacters(in: .whitespacesAndNewlines)
            let trimmedModel = (model ?? "").trimmingCharacters(in: .whitespacesAndNewlines)

            var urlStr = trimmedURL
            var key = trimmedKey

            if urlStr.isEmpty || key.isEmpty {
                if let discovered = discoverHermesLocalServer() {
                    if urlStr.isEmpty { urlStr = discovered.baseURL }
                    if key.isEmpty, isLocalURL(urlStr) { key = discovered.apiKey }
                }
            }
            if urlStr.isEmpty { urlStr = "http://127.0.0.1:18434/v1" }
            guard let url = URL(string: urlStr) else { return nil }
            return Config(
                baseURL: url,
                apiKey: key,
                model: trimmedModel.isEmpty ? nil : trimmedModel
            )
        }

        private static func isLocalURL(_ s: String) -> Bool {
            let lower = s.lowercased()
            return lower.contains("127.0.0.1") || lower.contains("localhost") || lower.contains("[::1]")
        }

        private static func discoverHermesLocalServer() -> (baseURL: String, apiKey: String)? {
            let path = FileManager.default.homeDirectoryForCurrentUser
                .appendingPathComponent(".hermes/runtimes/llamacpp/server.json")
            guard let data = try? Data(contentsOf: path),
                  let obj = try? JSONSerialization.jsonObject(with: data) as? [String: Any] else {
                return nil
            }
            let baseURL = (obj["base_url"] as? String) ?? "http://127.0.0.1:\(obj["port"] as? Int ?? 18434)/v1"
            let apiKey = (obj["api_key"] as? String) ?? ""
            return (baseURL, apiKey)
        }
    }

    enum RewriteError: Error, LocalizedError {
        case emptyInput
        case missingConfig
        case noModelAvailable
        case httpStatus(Int)
        case invalidResponse

        var errorDescription: String? {
            switch self {
            case .emptyInput: return "沒有可改寫的文字"
            case .missingConfig: return "未設定有效的本機 AI 端點"
            case .noModelAvailable: return "本機端點未回傳可用模型"
            case .httpStatus(let code): return "本機 AI 端點回傳 HTTP \(code)"
            case .invalidResponse: return "本機 AI 回應格式無效"
            }
        }
    }

    static let shared = LocalAIRewriter()

    private let session: URLSession
    private var cachedModel: String?
    private var inFlight: Task<Void, Never>?

    init(session: URLSession? = nil) {
        if let session {
            self.session = session
        } else {
            let cfg = URLSessionConfiguration.ephemeral
            cfg.timeoutIntervalForRequest = 15
            cfg.timeoutIntervalForResource = 20
            self.session = URLSession(configuration: cfg)
        }
    }

    func cancelPending() {
        inFlight?.cancel()
        inFlight = nil
    }

    /// Cancels any previous rewrite request and runs a new one asynchronously.
    func rewriteAsync(
        text: String,
        mode: Mode,
        config: Config,
        completion: @escaping @MainActor (Result<String, Error>) -> Void
    ) {
        inFlight?.cancel()
        inFlight = Task { [weak self] in
            guard let self else { return }
            do {
                let result = try await self.rewrite(text: text, mode: mode, config: config)
                guard !Task.isCancelled else { return }
                await completion(.success(result))
            } catch {
                guard !Task.isCancelled else { return }
                await completion(.failure(error))
            }
        }
    }

    func rewrite(text: String, mode: Mode, config: Config) async throws -> String {
        let trimmed = text.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !trimmed.isEmpty else { throw RewriteError.emptyInput }

        let model = try await resolveModel(config: config)
        let endpoint = config.baseURL.appendingPathComponent("chat/completions")
        var req = URLRequest(url: endpoint)
        req.httpMethod = "POST"
        req.timeoutInterval = config.timeoutSeconds
        req.setValue("application/json", forHTTPHeaderField: "Content-Type")
        if !config.apiKey.isEmpty {
            req.setValue("Bearer \(config.apiKey)", forHTTPHeaderField: "Authorization")
        }

        let payload: [String: Any] = [
            "model": model,
            "messages": [
                ["role": "system", "content": mode.instruction],
                ["role": "user", "content": trimmed],
            ],
            "max_tokens": min(1024, max(128, trimmed.count * 3)),
            "temperature": 0.3,
            "chat_template_kwargs": ["enable_thinking": false],
        ]
        req.httpBody = try JSONSerialization.data(withJSONObject: payload)

        let (data, response) = try await session.data(for: req)
        guard let http = response as? HTTPURLResponse else { throw RewriteError.invalidResponse }
        guard (200..<300).contains(http.statusCode) else { throw RewriteError.httpStatus(http.statusCode) }

        guard let json = try JSONSerialization.jsonObject(with: data) as? [String: Any],
              let choices = json["choices"] as? [[String: Any]],
              let message = choices.first?["message"] as? [String: Any],
              let content = message["content"] as? String else {
            throw RewriteError.invalidResponse
        }
        let cleaned = content.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !cleaned.isEmpty else { throw RewriteError.invalidResponse }
        return cleaned
    }

    private func resolveModel(config: Config) async throws -> String {
        if let explicit = config.model { return explicit }
        if let cached = cachedModel { return cached }

        let endpoint = config.baseURL.appendingPathComponent("models")
        var req = URLRequest(url: endpoint)
        req.httpMethod = "GET"
        req.timeoutInterval = min(5.0, config.timeoutSeconds)
        if !config.apiKey.isEmpty {
            req.setValue("Bearer \(config.apiKey)", forHTTPHeaderField: "Authorization")
        }
        let (data, response) = try await session.data(for: req)
        guard let http = response as? HTTPURLResponse, (200..<300).contains(http.statusCode),
              let json = try JSONSerialization.jsonObject(with: data) as? [String: Any],
              let items = json["data"] as? [[String: Any]],
              let firstId = items.first?["id"] as? String, !firstId.isEmpty else {
            throw RewriteError.noModelAvailable
        }
        cachedModel = firstId
        return firstId
    }
}
