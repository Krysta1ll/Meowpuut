#pragma once
// The Windows side of the shared candidate window (Engine/crates/meowpuut-candidates, mp_cand_*): it
// gives the window the session's candidates, passes keys to it and reads its layout back. Which
// candidates the row shows, what each key does and where everything goes is decided there, the same
// for macOS and Windows; UI/ paints it. One per input context, like the session.
#include "Session.h"
#include "UI/CandidateLayout.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace meowpuut {

// The sizes of the window in one skin: 字景 (`paper`) or the glass, with or without its cats.
struct CandidateFrame {
    bool paper = true;
    ui::CandidateTextSize size = ui::CandidateTextSize::Standard;
    bool vertical = false;
    bool picture = true;      // 字景's place at the right end
    bool decorations = true;  // the glass's cats
    bool plain = false;       // over a full-screen game
    float workWidth = 1920;   // of the display, in DIPs
};
MPCandOptions candidateOptions(const CandidateFrame &frame);

class CandidateList {
public:
    // What happened to the composition, for the cats of the picture (MPCandPicture::act).
    enum class Act : std::uint32_t { Rest, Key, Choose, Delete };
    struct Outcome {
        bool handled = false;
        std::optional<std::size_t> chosen; // item to commit; none: the window changed, draw it again
    };

    CandidateList();
    CandidateList(const CandidateList &) = delete;
    CandidateList &operator=(const CandidateList &) = delete;

    // How the window sets the list out: the display, the skin and the settings. The list keeps the
    // measurer, since opening the panel measures too.
    void configure(const MPCandOptions &options, const ui::CandidateType &type,
                   std::shared_ptr<ui::TextMeasurer> measurer);
    // Zhuyin chooses with Shift+digit. `simplified` also names the tabs.
    void setInput(bool zhuyin, bool simplified);
    // A program that draws the candidates itself shows one row (TextService's UI element).
    void setPlain(bool plain);
    void setCount(std::size_t count);
    std::size_t count() const { return options_.count; }
    bool simplified() const { return simplified_; }

    // Takes in what the session has now; take the snapshot with count(). `chosen`: a word was
    // committed, so what is left of the reading starts a new width.
    void sync(const Snapshot &snapshot, MPNSession *session, bool chosen);
    void clear();

    bool empty() const { return items_.empty(); }
    bool isOpen() const { return open_; }
    const Candidate &item(std::size_t index) const { return items_.at(index); }
    const std::vector<Candidate> &items() const { return items_; }
    std::optional<std::size_t> selected() const;

    // `keysym`: Keyboard.h's windowKey. takes() is whether key() would act; it changes nothing.
    bool takes(std::uint32_t keysym, bool shift) const;
    Outcome key(std::uint32_t keysym, bool shift);
    // Selects a candidate of the closed row, for a program that draws it; false when there is none.
    bool select(std::size_t index);
    void open(bool open);
    void sift(const ui::ListTab &tab);
    void scroll(int rows);

    // Counts every change, so the window draws only what is new.
    std::uint64_t revision() const { return revision_; }
    Act act() const { return act_; }
    // Counts the changes of the composition alone.
    std::uint64_t acts() const { return acts_; }
    // Reading the layout also consumes its `change`.
    ui::ListLayout layout();

private:
    struct Free { void operator()(MPCand *p) const { mp_cand_free(p); } };
    float measure(std::string_view text, bool small);
    void give(bool all);
    void changed();

    std::unique_ptr<MPCand, Free> window_;
    MPCandOptions options_{};
    ui::CandidateType type_;
    std::shared_ptr<ui::TextMeasurer> measurer_;
    std::unordered_map<std::string, float> widths_, smallWidths_;
    std::vector<Candidate> items_;
    std::string input_;
    MPNSession *session_ = nullptr;
    bool simplified_ = false, open_ = false;
    Act act_ = Act::Rest;
    std::uint64_t revision_ = 1, acts_ = 0;
};

} // namespace meowpuut
