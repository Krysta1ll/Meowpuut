#pragma once
// 「回家」's picture at the end of the candidate window: Core's New Year flight (mp_voyage_*) at one pixel a point, with the
// whole sky in view and the cats looking over the lower edge. The place depends on the clock alone.
//
// Core's own shader (meowpuut-voyage, shader/body.glsl) is compiled as C++ and run over the picture's few thousand cells:
// no graphics device is opened inside someone else's program for it. The tall picture beside the open panel can take tens
// of milliseconds, so a picture is drawn a little at a time between the messages of the window's thread.
#include "../CandidateList.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace meowpuut::ui {

class Voyage {
public:
    Voyage(int width, int height);
    int width() const { return width_; }
    int height() const { return height_; }

    // Something happened to the composition. Only that it did, never which key: it always lands in the middle.
    void react(CandidateList::Act act);
    // Starts the picture of a moment; not while one is under way.
    void begin(const MPVoyageMoment &moment);
    bool under() const { return row_ < height_; }
    // Goes on with it for about `ms`; true when it is whole.
    bool draw(double ms);
    // 0xFFRRGGBB, the last one that was whole; empty before the first.
    const std::vector<std::uint32_t> &picture() const { return whole_; }

private:
    struct Free { void operator()(MPVoyage *v) const { mp_voyage_free(v); } };
    int width_, height_, row_;
    std::unique_ptr<MPVoyage, Free> voyage_;
    MPVoyageFrame frame_{};
    std::vector<std::uint32_t> next_, whole_;
};

} // namespace meowpuut::ui
