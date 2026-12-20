#pragma once
// The candidate window as a flat list of drawing commands. Layout and theme go
// in; the SVG snapshot and the Direct2D window both replay this one list, so
// a preview shows the same shapes, positions and colours. Text widths differ
// with the font.
#include "CandidateLayout.h"
#include "Theme.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace meowpuut::ui {

struct GradientStop {
    float offset = 0;
    Color color;
};

// Neighbouring stops that differ in alpha share one RGB, so renderers that
// blend straight and renderers that blend premultiplied agree.
struct Paint {
    enum class Kind { Solid, Linear, Radial };
    Kind kind = Kind::Solid;
    Color color;                      // Solid
    PointF from, to;                  // Linear: end points. Radial: centre in `from`, radii in `to`.
    std::vector<GradientStop> stops;  // Linear and Radial
};

// The cats on the glass; 聖誕's cats, and its snow: the two ends and what is drawn out between them.
enum class Sprite { Mimimo, Momo, WinterMimimo, WinterMomo, SnowLeft, Snow, SnowRight };
std::string spriteFile(Sprite sprite); // its name in Assets
// What a skin package draws under the words (MP_CAND_SKIN): one row, the selected word, many rows.
enum class Plate : std::uint32_t { Row, Selected, Panel };
enum class TextAlign { Leading, Trailing };

struct DrawCommand {
    enum class Kind {
        Shadow,         // outline `path` in paint.color, blurred by `blur`, moved down `offsetY`
        FillPath,       // outline `path`
        StrokePath,     // outline `path`, `width`
        PushClip,       // clip to outline `path` until the matching PopClip
        PushClipOut,    // clip to everything outside outline `path`
        PushClipOvals,  // clip to the ellipses inscribed in `ovals`, moved by `transform`
        PushClipRect,   // clip to `rect`
        PopClip,
        PushFade,       // draws at `opacity`, moved by `transform`, until PopFade
        PopFade,
        StrokeLine,     // open polyline `points`, `width`, round caps and joins
        FillRoundRect,  // `rect` with corner `radius`
        FillEllipse,    // inscribed in `rect`, turned `rotation` degrees about its centre
        Image,          // `sprite` stretched to `rect` at `opacity`, blurred by `blur`, moved by `transform`;
                        // with a `tint` (alpha > 0) only its shape is drawn, in that colour
        Picture,        // the place 字景 has reached (mp_cand_picture) fills `rect`; the window lays it on afterwards
        Plate,          // the package's `plate` for the box `rect`; without one, `rect` with corner `radius` in `paint`
        Text            // one line of `text` in `face`; `x` is its leading or trailing edge
    };
    Kind kind = Kind::FillPath;
    std::size_t path = 0;             // index into Scene::outlines
    std::vector<PointF> points;
    RectF rect;
    float radius = 0, rotation = 0, width = 0;
    Paint paint;                      // Text uses paint.color
    float blur = 0, offsetY = 0;      // Gaussian sigma, in DIPs
    Sprite sprite = Sprite::Mimimo;
    ui::Plate plate = ui::Plate::Row;
    float opacity = 1;
    Affine transform;
    Color tint{0, 0, 0, 0};
    std::vector<RectF> ovals;
    std::string text;
    float x = 0, baseline = 0;
    TextFace face;
    TextAlign align = TextAlign::Leading;
};

struct Scene {
    SizeF size;                          // window size in DIPs
    std::vector<GlassOutline> outlines;
    std::vector<DrawCommand> commands;   // back to front
};

Scene buildScene(const CandidateLayout &layout, const CandidateViewModel &model, const Theme &theme);

// The small note by the caret after 中 and 英 change places.
struct ModeHint {
    std::string big, small; // 中 and 拼音 or 注音, or 英 alone
    TextFace bigFace, smallFace;
    float bigWidth = 0, smallWidth = 0;
};
Scene buildModeHint(const ModeHint &note, const Theme &theme);

// Baseline below a text line's visual centre, as a fraction of the font size.
constexpr float kIdeographCenterToBaseline = 0.37f;
constexpr float kDigitCenterToBaseline = 0.36f;
// 俐方體 stands 10 of its 12 pixels over the baseline.
constexpr float kPixelCenterToBaseline = 1.0f / 3;

// The warm light round 米米莫 in dark appearance: Gaussian sigma in DIPs (the
// iOS keyboard's 2.2 pt shadow radius), colour; on the glass and on 聖誕's card.
constexpr float kGlowBlur = 1.1f;
constexpr Color kGlow{1.0f, 0.93f, 0.84f, 0.6f}, kWinterGlow{1.0f, 0.93f, 0.84f, 0.42f};

} // namespace meowpuut::ui
