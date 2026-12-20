#include "CandidateList.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace meowpuut {
namespace {

std::string lowered(std::string text) {
    for (char &c : text)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return text;
}

ui::RectF rect(const MPCandRect &r) { return {r.x, r.y, r.w, r.h}; }
std::optional<ui::RectF> some(const MPCandRect &r) {
    if (r.w <= 0) return std::nullopt;
    return rect(r);
}

} // namespace

MPCandOptions candidateOptions(const CandidateFrame &f) {
    const auto pick = [&](float small, float standard, float large) {
        return f.size == ui::CandidateTextSize::Small ? small : f.size == ui::CandidateTextSize::Large ? large : standard;
    };
    MPCandOptions o{};
    o.count = 7;
    o.vertical = f.vertical ? 1 : 0;
    o.plain = f.plain ? 1 : 0;
    o.max_width = f.workWidth / 2;
    o.number_gap = 5;
    o.paw = 13;
    o.bar = 28;
    if (f.skin != ui::CandidateSkin::Glass) {
        const bool christmas = f.skin == ui::CandidateSkin::Christmas;
        o.picture = !f.picture || f.plain ? 0.0f : christmas ? ui::kWinterSeats : 84.0f;
        o.height = pick(34, 40, 46);
        o.pad = 8;
        o.lead = 5;
        o.trail = f.plain || christmas ? 5.0f : 2.0f;
        if (f.skin == ui::CandidateSkin::Pack) {
            o.picture = 0;
            o.height = ui::packRow(f.size);
            o.pad = o.lead = o.trail = 9;
        }
    } else {
        o.height = pick(33, 35, 41);
        o.pad = 9;
        o.lead = 9;
        o.trail = f.decorations ? 30.0f : 12.0f; // the arrow stays clear of 莫莫's paws
    }
    return o;
}

CandidateList::CandidateList() {
    window_.reset(mp_cand_create(
        [](void *context, const char *text, std::size_t length, std::int32_t small) -> float {
            try {
                return static_cast<CandidateList *>(context)->measure({text, length}, small != 0);
            } catch (...) {
                return 0; // no exception may cross the core
            }
        },
        this));
    if (!window_) throw std::runtime_error("Unable to create the candidate window's rules");
    options_.count = 7;
    options_.max_width = 720;
    mp_cand_configure(window_.get(), &options_);
}

// Strings repeat from key to key, so each is measured once per type.
float CandidateList::measure(std::string_view text, bool small) {
    if (!measurer_) return 0;
    auto &widths = small ? smallWidths_ : widths_;
    std::string key(text);
    if (const auto hit = widths.find(key); hit != widths.end()) return hit->second;
    const float width = std::ceil(measurer_->measure(text, small ? type_.small : type_.strong));
    if (widths.size() > 4096) widths.clear();
    widths.emplace(std::move(key), width);
    return width;
}

void CandidateList::configure(const MPCandOptions &options, const ui::CandidateType &type,
                              std::shared_ptr<ui::TextMeasurer> measurer) {
    if (!(type_ == type) || measurer_ != measurer) {
        type_ = type;
        measurer_ = std::move(measurer);
        widths_.clear();
        smallWidths_.clear();
    }
    const auto zhuyin = options_.zhuyin;
    const auto count = options_.count;
    options_ = options;
    options_.zhuyin = zhuyin;
    options_.count = count;
    mp_cand_configure(window_.get(), &options_);
}

void CandidateList::setInput(bool zhuyin, bool simplified) {
    simplified_ = simplified;
    options_.zhuyin = zhuyin ? 1 : 0;
    mp_cand_configure(window_.get(), &options_);
    ++revision_;
}

void CandidateList::setPlain(bool plain) {
    options_.plain = plain ? 1 : 0;
    mp_cand_configure(window_.get(), &options_);
}

void CandidateList::setCount(std::size_t count) {
    options_.count = static_cast<std::uint32_t>(count);
    mp_cand_configure(window_.get(), &options_);
}

void CandidateList::sync(const Snapshot &snapshot, MPNSession *session, bool chosen) {
    if (snapshot.input == input_ && snapshot.candidates == items_ && !chosen) return;
    act_ = chosen ? Act::Choose : snapshot.input.size() < input_.size() ? Act::Delete : Act::Key;
    ++acts_;
    ++revision_;
    if (chosen || snapshot.preedit.empty()) mp_cand_reset(window_.get());
    input_ = snapshot.input;
    items_ = snapshot.candidates;
    session_ = session;
    give(false);
}

void CandidateList::clear() {
    mp_cand_reset(window_.get());
    items_.clear();
    input_.clear();
    session_ = nullptr;
    ++revision_;
}

void CandidateList::give(bool all) {
    const std::string typed = lowered(input_);
    std::vector<MPCandItem> given;
    const std::size_t count = all ? items_.size() : std::min<std::size_t>(options_.count, items_.size());
    given.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        const Candidate &c = items_[i];
        std::uint32_t flags = 0;
        if (c.japanese) flags |= MP_CAND_JAPANESE;
        if (lowered(c.text) == typed) flags |= MP_CAND_TYPED;
        given.push_back({c.text.data(), c.text.size(), flags, static_cast<std::uint32_t>(c.consumed)});
    }
    if (all)
        mp_cand_set_all(window_.get(), given.data(), given.size(), session_, simplified_ ? 1 : 0, input_.data(), input_.size());
    else
        mp_cand_set_row(window_.get(), given.data(), given.size(), items_.size() > count ? 1 : 0);
}

void CandidateList::changed() {
    if (mp_cand_needs_all(window_.get()) != 0) give(true);
    ++revision_;
}

std::optional<std::size_t> CandidateList::selected() const {
    const auto index = mp_cand_selected(window_.get());
    if (index < 0 || static_cast<std::size_t>(index) >= items_.size()) return std::nullopt;
    return static_cast<std::size_t>(index);
}

// Escape is the window's own key only while the panel is open.
bool CandidateList::isOpen() const { return takes(0xff1b, false); }

bool CandidateList::takes(std::uint32_t keysym, bool shift) const {
    return !items_.empty() && mp_cand_takes(window_.get(), keysym, shift ? 1 : 0) != 0;
}

CandidateList::Outcome CandidateList::key(std::uint32_t keysym, bool shift) {
    if (items_.empty()) return {};
    const auto answer = mp_cand_key(window_.get(), keysym, shift ? 1 : 0);
    if (answer == MP_CAND_PASS) return {};
    if (answer >= 0) return {true, static_cast<std::size_t>(answer)};
    changed();
    return {true, std::nullopt};
}

bool CandidateList::select(std::size_t index) {
    if (index >= std::min<std::size_t>(options_.count, items_.size())) return false;
    constexpr std::uint32_t left = 0xff51, up = 0xff52, right = 0xff53, down = 0xff54;
    for (std::size_t steps = options_.count; steps-- > 0 && selected().value_or(0) != index;)
        key(selected().value_or(0) < index ? (options_.vertical ? down : right) : (options_.vertical ? up : left), false);
    return selected() == index;
}

void CandidateList::open(bool open) {
    mp_cand_open(window_.get(), open ? 1 : 0);
    changed();
}
void CandidateList::sift(const ui::ListTab &tab) {
    mp_cand_sift(window_.get(), tab.kind, tab.tone);
    changed();
}
void CandidateList::scroll(int rows) {
    mp_cand_scroll(window_.get(), rows);
    ++revision_;
}

ui::ListLayout CandidateList::layout() {
    MPCandLayout raw{};
    mp_cand_layout(window_.get(), &raw);
    ui::ListLayout out;
    out.size = {raw.width, raw.height};
    out.open = raw.open != 0;
    out.change = static_cast<ui::ListChange>(raw.change);
    out.total = raw.total;
    out.totalRight = raw.total_right;
    out.arrow = some(raw.arrow);
    out.picture = some(raw.picture);
    out.track = some(raw.track);
    out.thumb = rect(raw.thumb);
    out.cells.reserve(raw.cells);
    for (std::uint32_t i = 0; i < raw.cells; ++i) {
        MPCandCell cell{};
        if (!mp_cand_cell(window_.get(), i, &cell)) continue;
        std::string number;
        if (cell.number) number = (options_.zhuyin ? "\xE2\x87\xA7" : "") + std::to_string(cell.number); // ⇧
        out.cells.push_back({cell.item, std::string(cell.text, cell.len), std::move(number), cell.selected != 0,
                             cell.paw_x >= 0, rect(cell.frame), cell.number_x, cell.text_x, cell.paw_x});
    }
    for (std::uint32_t i = 0; i < raw.tabs; ++i) {
        MPCandTab tab{};
        if (mp_cand_tab(window_.get(), i, &tab)) out.tabs.push_back({tab.kind, tab.tone, tab.active != 0, rect(tab.frame)});
    }
    return out;
}

} // namespace meowpuut
