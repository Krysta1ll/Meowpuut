#pragma once
// Where the candidate window's parts go in the window (docs/DESIGN.md §4-§5).
// What is listed, which candidate is selected and where the words stand comes
// from the shared rules (CandidateList.h, mp_cand_*); this puts that list on
// its ground - 字景's paper, or the glass with the cats on its edge. The
// Direct2D window, the SVG snapshot and the unit tests use this one result.
#include "CatSpriteData.h"
#include "GlassShape.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace meowpuut::ui {

// One way text is set. Pixel type is 俐方體, drawn without antialiasing.
struct TextFace {
    float size = 16; // DIPs
    bool strong = false;
    bool pixel = false;
    bool operator==(const TextFace &o) const { return size == o.size && strong == o.strong && pixel == o.pixel; }
};

class TextMeasurer {
public:
    virtual ~TextMeasurer() = default;
    // Advance width of one line of UTF-8 text, in DIPs.
    virtual float measure(std::string_view utf8, const TextFace &face) = 0;
};

enum class CandidateTextSize { Small, Standard, Large };

// The window's type: candidates, the selected one, and the numbers and tabs.
struct CandidateType {
    TextFace text, strong, small;
    // `pixelText`: the candidates too are in 俐方體, whose 12-pixel grid needs
    // whole multiples of 12 device pixels, so its size goes by `scale`.
    static CandidateType of(bool pixelSmall, bool pixelText, CandidateTextSize size, float scale);
    bool operator==(const CandidateType &o) const { return text == o.text && strong == o.strong && small == o.small; }
};

// The list as the shared rules lay it out, in DIPs from its own top-left.
struct ListCell {
    std::size_t item = 0;   // index into the candidates
    std::string text;       // shortened when it did not fit
    std::string number;     // "3", "\u21E7" "3", or empty
    bool selected = false, japanese = false;
    RectF frame;
    float numberX = 0, textX = 0, pawX = 0;
};
struct ListTab {
    unsigned kind = 0;      // 0 to 3: 全部, 單字, 詞組, 表情; 4: a tone filter
    unsigned tone = 0;      // 1 to 4
    bool active = false;
    RectF frame;
};
// What changed since the layout before: which transition may play.
enum class ListChange { None, Open, Close, Sift, ScrollDown, ScrollUp, Select };
struct ListLayout {
    SizeF size;
    bool open = false;
    ListChange change = ListChange::None;
    std::vector<ListCell> cells;
    std::vector<ListTab> tabs;
    std::size_t total = 0;
    float totalRight = 0;
    std::optional<RectF> arrow, track;
    RectF thumb;
    const ListCell *selected() const;
};

enum class Cat { Mimimo, Momo };

// A cat's answer to a click: a transform of its picture about the paw anchor.
struct CatReaction {
    float tilt = 0;                // degrees, positive leans right
    float scaleX = 1, scaleY = 1;
    float shift = 0;               // DIPs sideways
};

// The reaction `t` of the way through (0…1): 米米莫 squashes and shakes his
// head, 莫莫 tilts hers.
CatReaction catReaction(Cat cat, float t);

// 字景, paper in an ink frame with a strip of the place the journey has reached over the words; the glass with the cats on its edge; 聖誕, a plain
// card with snow on its edge and the cats in their winter things on the snow; 「回家」, 字景 by night with the New Year flight; a skin
// package, a card with the pictures it brings (SkinPack.h).
// The numbers are the setting's (docs/SETTINGS.md).
enum class CandidateSkin { Glass = 0, Paper = 1, Christmas = 2, Home = 3, Pack = 4 };
constexpr bool glyph(CandidateSkin skin) { return skin == CandidateSkin::Paper || skin == CandidateSkin::Home; }

// A transition under way: the new state is already there and takes keys, only
// the eye is led to it. `t` is the eased way through, 1 when nothing moves.
struct Motion {
    ListChange change = ListChange::None;
    float t = 1;
    float height = 0;    // of the ground before
    RectF mark;          // the selected cell's frame before, in window DIPs
    bool above = false;  // the window stands over the caret and grows upwards
};

struct CandidateViewModel {
    ListLayout list;
    CandidateType type;
    CandidateTextSize size = CandidateTextSize::Standard;
    CandidateSkin skin = CandidateSkin::Paper;
    bool simplified = false;              // the tabs' names
    GlassShape shape = GlassShape::Capsule;
    bool scenery = false;                 // 字景's strip over the words, or 聖誕's cats on the card's edge
    bool decorations = true;              // the glass's cats; false in high contrast and over a full-screen game
    // The cats on the glass: bit 0 米米莫, bit 1 莫莫 (MP_PETS_MIMIMO, MP_PETS_MOMO).
    // While 米米莫 walks on your window's top edge (the desk's 乙 seat, FINAL.md
    // §4.2) only 莫莫 sits here; the text service reads it from the desk's
    // section (Desk/PulseChannel.h glassCats).
    unsigned seated = 3;
    std::optional<std::size_t> hovered;   // item under the pointer
    std::optional<std::size_t> pressed;   // item under a held mouse button
    CatReaction reactions[2];             // indexed by Cat; the window sets them after a click
    Motion motion;
};

// Clear space round the ground, for its shadows; 字景's, 聖誕's, a package's (its cats stand over it) and the glass's.
struct GroundMargin { float left, top, right, bottom; };
constexpr GroundMargin kPaperMargin{16, 8, 16, 20}, kSnowMargin{16, 10, 16, 20}, kPackMargin{16, 36, 16, 20}, kGlassMargin{14, 4, 14, 18};
// 字景's strip, the rule under it included, and the steps its picture grows in: from key to key the place stays.
constexpr float kLand = 52, kLandStep = 40;
// 聖誕: the room its cats take, how far their end is from the card's (there the snow under them is level), a cat, the
// card's corners, and the snow, which stands kSnowOver above the card.
constexpr float kWinterSeats = 65, kWinterInset = 40, kWinterCat = 39, kCardCorner = 13, kSnowOver = 8, kSnowHeight = 17, kSnowEnd = 39;
// The glass: room over it for the cats, its height at each text size, above
// and below the words of the open panel, and the panel's corners.
constexpr float kCatRoom = 32, kPanelInset = 5, kPanelCorner = 18;
// A shorter bar is a capsule whatever the shape: between its waves or bumps no cat finds a level seat.
constexpr float kShapedWidth = 230;
float glassHeight(CandidateTextSize size);
// A package's row: 2 DIPs of its own ground over and under, as on a keyboard.
constexpr float packRow(CandidateTextSize size) { return size == CandidateTextSize::Small ? 38.0f : size == CandidateTextSize::Large ? 50.0f : 44.0f; }

// Where a cat's picture and its measurements come from.
struct CatArt {
    const CatSprite *sprite = nullptr;
    std::string image;             // file name in Assets
};

// The picture each cat is drawn with on the glass.
CatArt catArt(Cat cat);

// One cat behind the glass with its paws over the top edge
// (CatArrangement.place in Sources/CatSprites.swift).
struct CatPlacement {
    Cat cat = Cat::Mimimo;
    const CatSprite *sprite = nullptr;
    RectF frame;                   // the picture's whole canvas, one scale both ways
    PointF anchor;                 // between the paws, on the glass's edge
    RectF body() const;            // the opaque part
    RectF touch() const;           // the opaque part above the glass: what a click lands on
    RectF paw(int index) const;    // a paw's box in front of the glass, from the anchor row down
};

struct CandidateLayout {
    CandidateSkin skin = CandidateSkin::Paper;
    SizeF size;                    // window size in DIPs, shadow margins included
    RectF content;                 // the ground and the room kept for the cats: what must stay on screen
    RectF ground;                  // the paper, or the glass's rectangle
    ListLayout list;               // in window DIPs
    std::optional<RectF> picture;  // the strip over the words, inside the frame; its last line is the rule
    std::optional<RectF> winter[2]; // 聖誕's cats, indexed by Cat
    float anchorX = 0;             // lines up with the caret: the first candidate's left edge
    // The glass only
    GlassShape shape = GlassShape::Capsule;
    bool panel = false;            // a rounded panel: every candidate, or a column
    float barHeight = 38;
    GlassOutline glass;
    bool decorations = false;
    std::vector<CatPlacement> cats; // in drawing order; a cat with no level seat is left out
};

// Candidate and Tab: `index` is the item, or the tab's place in list.tabs.
enum class HitKind { None, Candidate, Arrow, Tab, Mimimo, Momo };
struct Hit {
    HitKind kind = HitKind::None;
    std::size_t index = 0;
};

CandidateLayout layoutCandidates(const CandidateViewModel &model);
Hit hitTest(const CandidateLayout &layout, PointF point);
// True where the window shows something a click can land on: the ground or a
// cat. The shadow around them lets clicks through.
bool coversPoint(const CandidateLayout &layout, PointF point);

// 字景's outline: corners cut in two steps of 2 DIPs.
GlassOutline steppedOutline(const RectF &rect);

// Screen coordinates in physical pixels.
struct PixelRect {
    long left = 0, top = 0, right = 0, bottom = 0;
};
struct PixelPoint {
    long x = 0, y = 0;
};

// Top-left corner for a window showing `layout` at `scale` pixels per DIP.
// `anchorX` lines up with the caret's left edge and the window sits
// under the caret; it goes above when there is no room below. `content` stays
// inside `work` (the monitor work area); the shadow may hang out.
PixelPoint placeNearCaret(const CandidateLayout &layout, float scale, PixelRect caret, PixelRect work);

} // namespace meowpuut::ui
