#include "SkinPack.h"

#include "RemoteOff.h"

#include <atomic>
#include <cmath>
#include <fstream>
#include <iterator>

namespace meowpuut::ui {
namespace {

// A package names the oldest version that can wear it.
constexpr const char *kClient = "windows/0.9";
constexpr std::size_t kKept = 32;

PackPicture taken(const MPCandSkinPicture &raw, bool panel = false) {
    static std::atomic<std::uint64_t> last{0};
    PackPicture p;
    p.width = raw.width;
    p.height = raw.height;
    p.pixels.assign(raw.pixels, raw.pixels + static_cast<std::size_t>(raw.width) * raw.height);
    p.stretchX = raw.stretches != 0;
    p.stretchY = p.stretchX && panel;
    p.serial = ++last;
    return p;
}

struct Span { float from, size, to, length; };
std::vector<Span> spans(std::uint32_t size, float length, bool stretch) {
    const auto whole = static_cast<float>(size);
    if (!stretch) return {{0, whole, 0, whole}};
    const float middle = static_cast<float>(size / 2), rest = whole - middle - 1;
    return {{0, middle, 0, middle}, {middle, 1, middle, length - middle - rest}, {middle + 1, rest, length - rest, rest}};
}

} // namespace

std::vector<PackSlice> slices(const PackPicture &p, float width, float height) {
    std::vector<PackSlice> out;
    for (const Span &y : spans(p.height, height, p.stretchY))
        for (const Span &x : spans(p.width, width, p.stretchX))
            out.push_back({{x.from, y.from, x.size, y.size}, {x.to, y.to, x.length, y.length}});
    return out;
}

std::filesystem::path SkinPack::newest(const std::vector<std::filesystem::path> &folders, const std::string &id,
                                       const std::vector<std::string> &off) {
    std::filesystem::path best;
    if (isOff(off, "signed-skins")) return best;
    unsigned long highest = 0;
    for (const auto &folder : folders) {
        std::error_code ec;
        for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
            if (it->path().extension() != ".mpskinb") continue;
            const std::string name = it->path().stem().u8string();
            const auto first = name.find('-'), second = name.find('-', first + 1);
            if (first == std::string::npos || second == std::string::npos || name.substr(0, first) != id) continue;
            const unsigned long revision = std::strtoul(name.c_str() + first + 1, nullptr, 10);
            if (revision <= highest || isOff(off, "skin/" + id + "@" + std::to_string(revision))) continue;
            highest = revision;
            best = it->path();
        }
    }
    return best;
}

std::unique_ptr<SkinPack> SkinPack::open(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (bytes.empty()) return nullptr;
    MPCandSkin *skin = mp_cand_skin_open(reinterpret_cast<const std::uint8_t *>(bytes.data()), bytes.size(), kClient);
    return std::unique_ptr<SkinPack>(skin ? new SkinPack(skin) : nullptr);
}

Theme SkinPack::theme(bool dark) {
    MPCandSkinColors c{};
    mp_cand_skin_colors(skin_.get(), dark ? 1 : 0, &c);
    Theme t = makePaperTheme(dark ? Appearance::Dark : Appearance::Light, true, false); // the card's line and shadows
    t.glassTop = t.glassBottom = Color::rgb(c.paper);
    t.edge = t.hover = t.pressed = Color::rgb(c.paper2);
    t.text = Color::rgb(c.ink);
    t.secondaryText = t.number = t.chevron = t.paw = t.separator = t.disabledText = Color::rgb(c.ink_secondary);
    t.accent = Color::rgb(c.accent);
    t.pillTop = Color::rgb(c.pill[0]);
    t.pillBottom = Color::rgb(c.pill[1]);
    t.pillText = Color::rgb(c.pill_text);
    return t;
}

// The light of a skin may follow the sun: ten minutes at a time is as fine as it shows.
MPCandSkinLook SkinPack::look(bool dark, float scale, int year, int month, int day, int hour, int minute) {
    MPCandSkinLook look{};
    look.dark = dark ? 1 : 0;
    look.hour = static_cast<float>(hour) + static_cast<float>(minute / 10) / 6;
    look.year = static_cast<std::uint32_t>(year);
    look.month = static_cast<std::uint32_t>(month);
    look.day = static_cast<std::uint32_t>(day);
    look.scale = scale;
    return look;
}

const PackPicture *SkinPack::plate(Plate plate, float w, float h, const MPCandSkinLook &look) {
    const bool panel = plate == Plate::Panel;
    const auto key = [&](float kw, float kh) { return Key{plate, kw, kh, look.dark, look.hour, look.day, look.scale}; };
    // One picture serves every larger size when its middle stretches.
    const Key any = key(0, panel ? 0 : h);
    if (const auto it = plates_.find(any); it != plates_.end()) {
        const auto fits = [&](float size, std::uint32_t drawn) { return (size + 2 * kBleed) * look.scale >= static_cast<float>(drawn); };
        if (fits(w, it->second.width) && (!panel || fits(h, it->second.height))) return &it->second;
    }
    if (const auto it = plates_.find(key(w, h)); it != plates_.end()) return &it->second;
    MPCandSkinPicture raw{};
    if (!mp_cand_skin_plate(skin_.get(), static_cast<std::uint32_t>(plate), w, h, &look, &raw)) return nullptr;
    if (plates_.size() >= kKept) plates_.clear();
    return &(plates_[raw.stretches ? any : key(w, h)] = taken(raw, panel));
}

std::optional<PackCats> SkinPack::cats(CandidateList::Act act, float row, const MPCandSkinLook &look, double now) {
    MPCandSkinCats raw{};
    if (!mp_cand_skin_cats(skin_.get(), static_cast<std::uint32_t>(act), row, &look, now, &raw)) return std::nullopt;
    return PackCats{taken(raw.picture), {-raw.right - raw.width, raw.top, raw.width, raw.height}, raw.wait};
}

} // namespace meowpuut::ui
