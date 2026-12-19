#include "CandidateLayout.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace meowpuut::ui {
namespace {

RectF glassBox(GlassShape shape, float left, float right, float bodyTop, float bodyHeight) {
    switch (shape) {
    case GlassShape::Wave: {
        const float h = bodyHeight / (1 - 2 * 0.065f);
        return {left, bodyTop - (h - bodyHeight) / 2, right - left, h};
    }
    case GlassShape::Cloud: {
        const float h = bodyHeight / (1 - 0.16f);
        return {left, bodyTop - (h - bodyHeight), right - left, h};
    }
    case GlassShape::Capsule: break;
    }
    return {left, bodyTop, right - left, bodyHeight};
}

// The glass's top edge, read from the outline's samples.
class TopEdge {
public:
    explicit TopEdge(const GlassOutline &glass) : points_(outlineRun(glass, OutlineEdge::Top, 0, 0, 1)) {}

    float at(float x) const {
        std::size_t i = 1;
        while (i + 1 < points_.size() && points_[i].x < x) ++i;
        const PointF a = points_[i - 1], b = points_[i];
        return a.y + (b.y - a.y) * clampf((x - a.x) / (b.x - a.x), 0, 1);
    }

    // Between two x positions: the edge's lowest point, and how far the edge
    // rises above it anywhere on the stretch and over its middle half. A cat
    // is seated on the lowest point, so this much of it is behind the glass.
    struct Rise {
        float low, most, middle;
    };
    Rise rise(float from, float to) const {
        const float quarter = (to - from) / 4;
        float low = at(from), high = low, middle = std::numeric_limits<float>::max();
        for (float x = from;; x += 1) {
            const float here = std::min(x, to), y = at(here);
            low = std::max(low, y);
            high = std::min(high, y);
            if (here >= from + quarter && here <= to - quarter) middle = std::min(middle, y);
            if (x >= to) break;
        }
        return {low, low - high, low - std::min(low, middle)};
    }

private:
    std::vector<PointF> points_;
};

// The bar as the cats see it.
struct CatStage {
    const TopEdge &edge;
    RectF glass;       // the glass's rect
    float unit;        // gaps and tolerances are in these: 1 on a 46 pt bar
    float endRadius;   // of the glass's round ends
    float room;        // how far a cat rises above its seat
    float top;         // nothing of a cat is above this line
    RectF row, arrow;  // the candidates' band and the expand arrow: no paw covers either
};

// A cat at one end of the top edge. Its cut starts just inside the round end
// and slides inward until the edge under it is level enough and its paws are
// clear of what is drawn on the glass. `at`, when given, is tried first: where
// the cut started on the collapsed bar.
std::optional<CatPlacement> seatCat(Cat cat, const CatSprite &art, bool left, const CatStage &s, std::optional<float> at = std::nullopt) {
    const float scale = std::min(1.0f, s.room / ((art.anchorY - art.top) * art.height));
    const float width = art.width * scale, height = art.height * scale;
    const float span = (art.cutRight - art.cutLeft) * width;
    // How far into the round end the cut may start, and how much of the cat
    // the edge may hide: at its sides, and under its face.
    const float cornerReach = 4 * s.unit, hiddenSide = 4 * s.unit, hiddenFace = 1.5f * s.unit;
    for (float slide = at ? -1 : 0; slide <= 0.3f * s.glass.width; slide += slide < 0 ? 1 : 2 * s.unit) {
        const float from = slide < 0 ? *at
                           : left    ? s.glass.x + s.endRadius - cornerReach + slide
                                     : s.glass.right() - s.endRadius + cornerReach - slide - span;
        const TopEdge::Rise rise = s.edge.rise(from, from + span);
        if (rise.most > hiddenSide || rise.middle > hiddenFace) continue;
        CatPlacement place;
        place.cat = cat;
        place.sprite = &art;
        const float x = from - art.cutLeft * width;
        // A paw sinks into the glass by as much as the edge rises under it.
        bool level = true;
        for (int i = 0; i < art.pawCount; ++i) {
            const float centre = x + art.paws[i].x * width, half = art.paws[i].halfWidth * width;
            const TopEdge::Rise under = s.edge.rise(centre - half, centre + half);
            level = level && rise.low - (under.low - under.most) <= hiddenFace;
        }
        if (!level) continue;
        place.anchor = {x + art.anchorX * width, rise.low};
        place.frame = {x, rise.low - art.anchorY * height, width, height};
        if (place.body().y < s.top) continue;
        bool covers = false;
        for (int i = 0; i < art.pawCount; ++i)
            covers = covers || place.paw(i).intersects(s.row) || place.paw(i).intersects(s.arrow);
        if (!covers) return place;
    }
    return std::nullopt;
}

// 米米莫 at the left end of the top edge, 莫莫 at the right end: the
// arrangement `ends` of Sources/CatSprites.swift. `row` is the band the
// candidates take and `stageTop` the top of the room kept for the cats.
// On the panel 米米莫 keeps the seat he has on the bar (`at`, the x his cut
// starts at) where its edge allows, so he does not jump when it opens.
// `seated` (CandidateViewModel::seated) leaves out a cat who is on the desk.
void seatCats(CandidateLayout &L, unsigned seated, std::optional<float> at = std::nullopt) {
    const TopEdge edge(L.glass);
    const ListLayout &list = L.list;
    // The arrow as Scene.cpp draws it: 8 x 4 with a 1.7 stroke.
    const RectF arrow = list.arrow ? RectF{list.arrow->midX() - 5.5f, list.arrow->midY() - 3.3f, 11, 6.6f} : RectF{};
    RectF row;
    for (const ListCell &cell : list.cells) row = unite(row, cell.frame);
    for (const ListTab &tab : list.tabs) row = unite(row, tab.frame.inset(0, 6));
    // Units come from the bar's glass, so the panel seats the cats the same way.
    const float unit = glassBox(L.panel ? GlassShape::Capsule : L.shape, 0, 1, 0, L.barHeight).height / 46;
    const CatStage stage{edge, L.glass.bounds, unit, L.barHeight / 2, kCatRoom - 1.5f, kGlassMargin.top, row, arrow};
    const bool wantMimimo = (seated & 1u) != 0, wantMomo = (seated & 2u) != 0;
    // On a festival day the dressed cats, when every one of them fits; otherwise the everyday cats.
    if (L.festival && (wantMimimo || wantMomo)) {
        const auto mimimo = wantMimimo ? seatCat(Cat::Mimimo, L.festival->mimimo, true, stage, at) : std::nullopt;
        const auto momo = wantMomo ? seatCat(Cat::Momo, L.festival->momo, false, stage) : std::nullopt;
        const bool all = (mimimo || !wantMimimo) && (momo || !wantMomo);
        if (all && (!mimimo || !momo || !mimimo->body().inset(-4 * unit, 0).intersects(momo->body()))) {
            if (mimimo) L.cats.push_back(*mimimo);
            if (momo) L.cats.push_back(*momo);
            L.dressed = true;
            return;
        }
    }
    const auto mimimo = wantMimimo ? seatCat(Cat::Mimimo, *catArt(Cat::Mimimo).sprite, true, stage, at) : std::nullopt;
    const auto momo = wantMomo ? seatCat(Cat::Momo, *catArt(Cat::Momo).sprite, false, stage) : std::nullopt;
    // Should the two ever meet, 莫莫 stays: five clicks on her switch the script.
    const bool apart = !mimimo || !momo || !mimimo->body().inset(-4 * unit, 0).intersects(momo->body());
    if (mimimo && apart) L.cats.push_back(*mimimo);
    if (momo) L.cats.push_back(*momo);
}

RectF moved(const RectF &r, float dx, float dy) { return r.offset(dx, dy); }

ListLayout moved(ListLayout list, float dx, float dy) {
    for (ListCell &cell : list.cells) {
        cell.frame = moved(cell.frame, dx, dy);
        cell.numberX += dx;
        cell.textX += dx;
        cell.pawX += dx;
    }
    for (ListTab &tab : list.tabs) tab.frame = moved(tab.frame, dx, dy);
    for (auto *r : {&list.arrow, &list.picture, &list.track})
        if (*r) **r = moved(**r, dx, dy);
    list.thumb = moved(list.thumb, dx, dy);
    list.totalRight += dx;
    return list;
}

} // namespace

// The festival's cluster at the bar's right end (FestivalEndsLayout in
// Sources/Festivals.swift): between the arrow and the window's edge, on the
// glass's lower edge, no taller than the glass's body; none when it would come
// out under 60 % of that.
static std::optional<RectF> festivalOrnament(const CandidateLayout &L, float windowRight) {
    if (!L.festival || L.festival->rightWidth <= 0) return std::nullopt;
    const RectF &body = L.glass.body;
    const float w = L.festival->rightWidth, h = L.festival->rightHeight;
    const float end = std::min(windowRight - 1, L.ground.right() + 4);
    const float arrowRight = L.list.arrow ? L.list.arrow->midX() + 5.5f : L.list.cells.back().frame.right();
    const float k = std::min(body.height / h, (end - arrowRight - 2) / w);
    if (h * k < 0.6f * body.height) return std::nullopt;
    return RectF{end - w * k, body.bottom() + 1 - h * k, w * k, h * k};
}

CatArt catArt(Cat cat) {
    const std::string_view name = cat == Cat::Mimimo ? "mimimo_edge_peek" : "momo_edge_peek";
    for (const CatSprite &sprite : kCatSprites)
        if (name == sprite.name) return {&sprite, std::string(name) + ".png"};
    return {};
}

RectF CatPlacement::body() const {
    return {frame.x + sprite->left * frame.width, frame.y + sprite->top * frame.height,
            (sprite->right - sprite->left) * frame.width, (sprite->bottom - sprite->top) * frame.height};
}

RectF CatPlacement::touch() const {
    const RectF box = body();
    return {box.x, box.y, box.width, anchor.y - box.y};
}

RectF CatPlacement::paw(int index) const {
    const CatPaw &p = sprite->paws[index];
    return {frame.x + (p.x - p.halfWidth) * frame.width - 0.5f, anchor.y, 2 * p.halfWidth * frame.width + 1,
            p.depth * frame.height + 0.5f};
}

CatReaction catReaction(Cat cat, float t) {
    CatReaction r;
    if (t <= 0 || t >= 1) return r;
    const float pi = 3.14159265f, settle = 1 - t;
    if (cat == Cat::Mimimo) {
        // Ducks once and shakes his head on the way back up.
        const float duck = std::sin(pi * t);
        r.scaleX = 1 + 0.04f * duck;
        r.scaleY = 1 - 0.07f * duck;
        r.shift = 1.2f * std::sin(4 * pi * t) * settle;
    } else {
        // Leans to one side, then a little to the other.
        r.tilt = 4 * std::sin(2 * pi * t) * settle;
    }
    return r;
}

const ListCell *ListLayout::selected() const {
    for (const ListCell &cell : cells)
        if (cell.selected) return &cell;
    return nullptr;
}

CandidateType CandidateType::of(bool paper, bool pixelText, CandidateTextSize size, float scale) {
    const auto grid = [scale](float wanted) { return 12 * std::max(1.0f, std::round(wanted * scale / 12)) / scale; };
    const float font = size == CandidateTextSize::Small ? 14.0f : size == CandidateTextSize::Large ? 19.0f : 16.0f;
    CandidateType type;
    type.text = pixelText ? TextFace{grid(font), false, true} : TextFace{font, false, false};
    type.strong = pixelText ? type.text : TextFace{font, true, false};
    type.small = paper ? TextFace{grid(12), false, true} : TextFace{11, false, false};
    return type;
}

float glassHeight(CandidateTextSize size) {
    return size == CandidateTextSize::Small ? 36.0f : size == CandidateTextSize::Large ? 46.0f : 38.0f;
}

GlassOutline steppedOutline(const RectF &r) {
    const float l = r.x, t = r.y, e = r.right(), b = r.bottom();
    GlassOutline out;
    out.polygon = {{l, t + 4}, {l + 2, t + 4}, {l + 2, t + 2}, {l + 4, t + 2}, {l + 4, t}, {e - 4, t}, {e - 4, t + 2},
                   {e - 2, t + 2}, {e - 2, t + 4}, {e, t + 4}, {e, b - 4}, {e - 2, b - 4}, {e - 2, b - 2}, {e - 4, b - 2},
                   {e - 4, b}, {l + 4, b}, {l + 4, b - 2}, {l + 2, b - 2}, {l + 2, b - 4}, {l, b - 4}};
    out.path.start = out.polygon.front();
    for (std::size_t i = 1; i <= out.polygon.size(); ++i) {
        const PointF from = out.polygon[i - 1], to = out.polygon[i % out.polygon.size()];
        out.path.segments.push_back({from, to, to}); // a straight side
    }
    out.bounds = out.body = r;
    return out;
}

CandidateLayout layoutCandidates(const CandidateViewModel &model) {
    const ListLayout &list = model.list;
    CandidateLayout L;
    L.paper = model.paper;
    if (model.paper) {
        const GroundMargin m = kPaperMargin;
        L.ground = {m.left, m.top, list.size.width, list.size.height};
        L.list = moved(list, L.ground.x, L.ground.y);
        L.content = L.ground;
        L.size = {L.ground.right() + m.right, L.ground.bottom() + m.bottom};
        if (L.list.picture) {
            // The paper's own edge is the window's frame; the rule between it and the words is the picture's first line.
            const RectF box = *L.list.picture;
            L.pictureBeside = list.picture->y == 0;
            L.picture = L.pictureBeside ? RectF{box.x, box.y + 1, box.width - 1, box.height - 2}
                                        : RectF{box.x + 1, box.y, box.width - 2, box.height - 1};
        }
    } else {
        const GroundMargin m = kGlassMargin;
        L.shape = list.size.width < kShapedWidth ? GlassShape::Capsule : model.shape;
        L.barHeight = glassHeight(model.size);
        L.decorations = model.decorations;
        L.festival = model.decorations ? model.festival : nullptr;
        L.panel = list.open || (list.cells.size() > 1 && list.cells.back().frame.y != list.cells.front().frame.y);
        // The cloud keeps its bumps off the glass's left end, where 米米莫's eyes look over the edge.
        const float top = m.top + (model.decorations ? kCatRoom : 6), clear = model.decorations ? 28.0f : 0.0f;
        const float right = m.left + list.size.width;
        const GlassOutline bar = makeBarOutline(L.shape, glassBox(L.shape, m.left, right, top, L.barHeight), clear);
        if (L.panel) {
            const RectF box{m.left, top, list.size.width, list.size.height + 2 * kPanelInset};
            L.glass = makePanelOutline(GlassShape::Capsule, box, kPanelCorner, L.barHeight);
            L.list = moved(list, m.left, top + kPanelInset);
        } else {
            L.glass = bar;
            L.list = moved(list, m.left, top + (L.barHeight - list.size.height) / 2);
        }
        L.ground = L.glass.bounds;
        L.content = L.ground;
        if (model.decorations && !list.cells.empty()) {
            L.content = unite(L.content, {m.left, m.top, list.size.width, kCatRoom});
            std::optional<float> at;
            if (L.panel) {
                CandidateLayout closed = L;
                closed.panel = false;
                closed.glass = bar;
                closed.list.tabs.clear();
                closed.list.cells.resize(1);
                closed.list.cells[0].frame = {m.left + 9, top + 5.5f, list.size.width - 50, L.barHeight - 11};
                closed.list.arrow.reset();
                seatCats(closed, model.seated);
                if (!closed.cats.empty() && closed.cats.front().cat == Cat::Mimimo) {
                    const CatPlacement &was = closed.cats.front();
                    at = was.frame.x + was.sprite->cutLeft * was.frame.width;
                }
            } else {
                L.ornament = festivalOrnament(L, right + m.right);
            }
            seatCats(L, model.seated, at);
        }
        L.size = {right + m.right, std::ceil(L.ground.bottom() + m.bottom)};
    }
    L.anchorX = L.list.cells.empty() ? L.ground.x : L.list.cells.front().frame.x;
    return L;
}

Hit hitTest(const CandidateLayout &layout, PointF p) {
    const ListLayout &list = layout.list;
    for (const ListCell &cell : list.cells)
        if (cell.frame.contains(p)) return {HitKind::Candidate, cell.item};
    for (std::size_t i = 0; i < list.tabs.size(); ++i)
        if (list.tabs[i].frame.contains(p)) return {HitKind::Tab, i};
    if (list.arrow && list.arrow->contains(p)) return {HitKind::Arrow, 0};
    // A cat takes clicks on what shows above the glass, never on the paws over it.
    for (const auto &cat : layout.cats)
        if (cat.touch().contains(p)) return {cat.cat == Cat::Mimimo ? HitKind::Mimimo : HitKind::Momo, 0};
    return {};
}

bool coversPoint(const CandidateLayout &layout, PointF p) {
    if (layout.paper ? layout.ground.contains(p) : outlineContains(layout.glass, p)) return true;
    for (const auto &cat : layout.cats)
        if (cat.touch().contains(p)) return true;
    return false;
}

PixelPoint placeNearCaret(const CandidateLayout &layout, float scale, PixelRect caret, PixelRect work) {
    const auto px = [scale](float dips) { return static_cast<long>(std::lround(dips * scale)); };
    const long gap = px(6);
    const long left = px(layout.content.x), top = px(layout.content.y);
    const long right = px(layout.content.right()), bottom = px(layout.content.bottom());
    long x = caret.left - px(layout.anchorX);
    long y = caret.bottom + gap - top;
    if (y + bottom > work.bottom) {
        const long above = caret.top - gap - bottom;
        if (above + top >= work.top) {
            y = above;
        } else {
            // No room on either side: take the roomier one and cover the caret line.
            y = work.bottom - caret.bottom >= caret.top - work.top ? work.bottom - bottom : work.top - top;
        }
    }
    x = std::max(work.left - left, std::min(x, work.right - right));
    y = std::max(work.top - top, std::min(y, work.bottom - bottom));
    return {x, y};
}

} // namespace meowpuut::ui
