#pragma once
// A skin package (.mpskinb) on the candidate window. Core checks it and draws it (mp_cand_skin_*); this finds the file and
// keeps the pictures, and the window lays them under its own words. A skin never learns what was typed.
#include "../CandidateList.h"
#include "Scene.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

namespace meowpuut::ui {

// Premultiplied BGRA.
struct PackPicture {
    std::uint32_t width = 0, height = 0;
    std::vector<std::uint32_t> pixels;
    bool stretchX = false, stretchY = false; // its middle column, and its middle row, serve every larger size
    std::uint64_t serial = 0;                // no two pictures of a process share one
};
// A part of a picture and where it goes, in pixels.
struct PackSlice { RectF from, to; };
std::vector<PackSlice> slices(const PackPicture &picture, float width, float height);

struct PackCats {
    PackPicture picture;
    RectF frame;     // from the row's top right corner, y down
    float wait = -1; // ms until the next picture; below 0: not before something happens
};

class SkinPack {
public:
    static constexpr float kBleed = MP_CAND_SKIN_BLEED; // a plate's picture goes this far past its box

    // `<id>-<revision>-<hash>.mpskinb`, the highest revision that is not `off` (RemoteOff.h); empty: none.
    static std::filesystem::path newest(const std::vector<std::filesystem::path> &folders, const std::string &id,
                                        const std::vector<std::string> &off);
    // Null: no such file, or the package is refused.
    static std::unique_ptr<SkinPack> open(const std::filesystem::path &file);

    Theme theme(bool dark);
    static MPCandSkinLook look(bool dark, float scale, int year, int month, int day, int hour, int minute);
    // For a box of w x h DIPs. Null: the skin leaves it to the window. Good until the next call.
    const PackPicture *plate(Plate plate, float w, float h, const MPCandSkinLook &look);
    std::optional<PackCats> cats(CandidateList::Act act, float row, const MPCandSkinLook &look, double now);

private:
    struct Free { void operator()(MPCandSkin *s) const { mp_cand_skin_free(s); } };
    using Key = std::tuple<Plate, float, float, std::int32_t, float, std::uint32_t, float>;
    explicit SkinPack(MPCandSkin *skin) : skin_(skin) {}

    std::unique_ptr<MPCandSkin, Free> skin_;
    std::map<Key, PackPicture> plates_;
};

} // namespace meowpuut::ui
