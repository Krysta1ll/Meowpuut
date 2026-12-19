#pragma once

#include "../Engine/closed/crates/meowpuut-app-ffi/include/meowpuut.h"
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace meowpuut {
// A session belongs to one input context and must be used from the thread
// which owns that context. TextService/ is the TSF text service built on it.
struct Candidate {
    std::string text;
    std::size_t index = 0;    // in the core; unused for a Japanese word of a mixed reading
    std::size_t consumed = 0; // bytes of the reading it uses
    bool japanese = false;
    bool operator==(const Candidate &o) const {
        return index == o.index && consumed == o.consumed && japanese == o.japanese && text == o.text;
    }
};

struct Snapshot {
    std::string input, preedit, committed; // UTF-8; independent of core lifetime
    std::vector<Candidate> candidates;     // every one, the closed row's first (Session::takeSnapshot)
};

// The engine keeps a lexicon alive for its sessions, so several sessions on
// any thread may share one.
using SharedLexicon = std::shared_ptr<MPNLexicon>;

class Session {
public:
    // Reads a lexicon file (native-pinyin.tsv, native-zhuyin.tsv) into a new lexicon.
    explicit Session(const std::filesystem::path &lexicon);
    // Shares a lexicon loaded elsewhere, such as one read in place from mimo_base.bin.
    Session(SharedLexicon lexicon, bool pinyin);
    // Optional independently authored source TSV: reading aliases|text|weight.
    // Register once before typing; returns the number of accepted readings.
    std::size_t registerJapaneseWords(const std::filesystem::path &dictionary);
    // Whether Japanese words are registered with this session's core. Registration cannot be
    // undone, so a session built while mixed typing was off or on is replaced, not changed.
    bool japaneseRegistered() const { return japaneseRegistered_; }
    // No composition and nothing waiting to be committed: the session can be replaced safely.
    bool idle() const { return pending_.empty() && !hasComposition(); }
    Session(const Session &) = delete;
    Session &operator=(const Session &) = delete;
    bool key(std::int32_t key);
    // Commits a candidate of the latest snapshot; the rest of the reading stays open.
    bool choose(const Candidate &candidate);
    bool hasComposition() const;
    std::string_view input() const;
    // The input as written, for Shift+Enter: Zhuyin as ㄋㄧˇㄏㄠˇ, Pinyin as typed.
    std::string_view inputText() const;
    // A copy of the current composition's short-lived Chinese context.
    std::string segmentContext() const;
    bool commitLiteralWithSpace();
    // Commits the first candidate, or the reading as typed when there is none.
    void commit();
    void setSimplified(bool simplified);
    void clear();
    // Taking a snapshot consumes the pending commit once; its candidates remain
    // valid only until the next mutation. The first `row` are the candidate
    // window's closed row: the Japanese word of a mixed reading takes its last place.
    Snapshot takeSnapshot(std::size_t row = 7);
    // For mp_cand_set_all, which looks up tones in it. The composition stays as it is.
    MPNSession *core() const { return session_.get(); }
private:
    void refreshCandidates();
    struct SessionDeleter { void operator()(MPNSession *p) const { mpn_session_destroy(p); } };
    SharedLexicon lexicon_;
    std::unique_ptr<MPNSession, SessionDeleter> session_;
    std::string pending_;
    std::vector<Candidate> chinese_, mixed_;
    bool pinyin_ = false, simplified_ = false, japaneseRegistered_ = false;
};
}
