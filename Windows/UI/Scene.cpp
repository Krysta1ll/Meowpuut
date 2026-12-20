#include "Scene.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace meowpuut::ui {
namespace {

Paint solid(Color color) {
    Paint p;
    p.color = color;
    return p;
}

Paint linear(PointF from, PointF to, std::vector<GradientStop> stops) {
    Paint p;
    p.kind = Paint::Kind::Linear;
    p.from = from;
    p.to = to;
    p.stops = std::move(stops);
    return p;
}

Paint radial(PointF centre, float rx, float ry, std::vector<GradientStop> stops) {
    Paint p;
    p.kind = Paint::Kind::Radial;
    p.from = centre;
    p.to = {rx, ry};
    p.stops = std::move(stops);
    return p;
}

class Builder {
public:
    Scene scene;

    std::size_t outline(GlassOutline o) {
        scene.outlines.push_back(std::move(o));
        return scene.outlines.size() - 1;
    }
    void shadow(std::size_t path, Color color, float sigma, float offsetY) {
        auto &c = add(DrawCommand::Kind::Shadow);
        c.path = path;
        c.paint = solid(color);
        c.blur = sigma;
        c.offsetY = offsetY;
    }
    void fill(std::size_t path, Paint paint) {
        auto &c = add(DrawCommand::Kind::FillPath);
        c.path = path;
        c.paint = std::move(paint);
    }
    void stroke(std::size_t path, float width, Paint paint) {
        auto &c = add(DrawCommand::Kind::StrokePath);
        c.path = path;
        c.width = width;
        c.paint = std::move(paint);
    }
    void pushClip(std::size_t path) { add(DrawCommand::Kind::PushClip).path = path; }
    void pushClipOut(std::size_t path) { add(DrawCommand::Kind::PushClipOut).path = path; }
    void pushClipOvals(std::vector<RectF> ovals, const Affine &transform) {
        auto &c = add(DrawCommand::Kind::PushClipOvals);
        c.ovals = std::move(ovals);
        c.transform = transform;
    }
    void pushClipRect(const RectF &rect) { add(DrawCommand::Kind::PushClipRect).rect = rect; }
    void pushFade(float opacity, float dx, float dy) {
        auto &c = add(DrawCommand::Kind::PushFade);
        c.opacity = opacity;
        c.transform.e = dx;
        c.transform.f = dy;
    }
    void popFade() { add(DrawCommand::Kind::PopFade); }
    void picture(const RectF &rect) { add(DrawCommand::Kind::Picture).rect = rect; }
    void plate(Plate plate, const RectF &rect, float radius, Paint paint) {
        roundRect(rect, radius, std::move(paint));
        scene.commands.back().kind = DrawCommand::Kind::Plate;
        scene.commands.back().plate = plate;
    }
    void popClip() { add(DrawCommand::Kind::PopClip); }
    void line(std::vector<PointF> points, float width, Paint paint) {
        if (points.size() < 2) return;
        auto &c = add(DrawCommand::Kind::StrokeLine);
        c.points = std::move(points);
        c.width = width;
        c.paint = std::move(paint);
    }
    void roundRect(const RectF &rect, float radius, Paint paint) {
        auto &c = add(DrawCommand::Kind::FillRoundRect);
        c.rect = rect;
        c.radius = radius;
        c.paint = std::move(paint);
    }
    void ellipse(const RectF &rect, Paint paint, float rotation = 0) {
        auto &c = add(DrawCommand::Kind::FillEllipse);
        c.rect = rect;
        c.rotation = rotation;
        c.paint = std::move(paint);
    }
    void image(Sprite sprite, const RectF &rect, const Affine &transform, Color tint = {0, 0, 0, 0}, float blur = 0) {
        auto &c = add(DrawCommand::Kind::Image);
        c.sprite = sprite;
        c.rect = rect;
        c.transform = transform;
        c.tint = tint;
        c.opacity = tint.a > 0 ? tint.a : 1;
        c.blur = blur;
    }
    // `middle`: where the middle of a Chinese character (or of a digit) goes.
    void text(const std::string &s, float x, float middle, const TextFace &face, Color color, bool digits = false,
              TextAlign align = TextAlign::Leading) {
        if (s.empty()) return;
        auto &c = add(DrawCommand::Kind::Text);
        c.text = s;
        c.x = x;
        c.baseline = middle + face.size * (face.pixel ? kPixelCenterToBaseline : digits ? kDigitCenterToBaseline : kIdeographCenterToBaseline);
        c.face = face;
        c.paint = solid(color);
        c.align = align;
    }

private:
    DrawCommand &add(DrawCommand::Kind kind) {
        scene.commands.emplace_back();
        scene.commands.back().kind = kind;
        return scene.commands.back();
    }
};

GlassOutline sheet(const RectF &box, bool card) {
    return card ? makePanelOutline(GlassShape::Capsule, box, kCardCorner, box.height) : steppedOutline(box);
}

// 字景's paper, or 聖誕's card.
void paper(Builder &b, const RectF &ground, const Theme &t, bool card = false) {
    const std::size_t outer = b.outline(sheet(ground, card));
    if (t.shadow.a > 0) b.shadow(outer, t.shadow, t.shadowBlur / 2, t.shadowOffsetY);
    if (t.keyShadow.a > 0) b.shadow(outer, t.keyShadow, t.keyShadowBlur / 2, t.keyShadowOffsetY);
    b.fill(outer, solid(t.edge));
    b.fill(b.outline(sheet(ground.inset(t.border, t.border), card)), solid(t.glassTop));
}

void glass(Builder &b, const CandidateLayout &L, const Theme &t) {
    const RectF box = L.glass.bounds;
    const std::size_t outer = b.outline(L.glass);
    if (t.shadow.a > 0) b.shadow(outer, t.shadow, t.shadowBlur / 2, t.shadowOffsetY);
    if (t.keyShadow.a > 0) b.shadow(outer, t.keyShadow, t.keyShadowBlur / 2, t.keyShadowOffsetY);

    Paint body = linear({0, box.y}, {0, box.bottom()}, {{0, t.glassTop}, {1, t.glassBottom}});
    if (t.opaque) {
        b.fill(outer, std::move(body));
    } else {
        // The rim is clear, so the page shows through it. The body inside is milky.
        const std::size_t inner = b.outline(insetOutline(L.glass, t.rimWidth));
        b.fill(outer, solid(t.rimTint));
        b.fill(inner, std::move(body));
        b.pushClip(inner);
        // Light that has passed through the glass: the caustic's colours on
        // the lower half of the body, strongest at the bottom edge. One soft
        // patch per colour, evenly spaced, each fading out where its
        // neighbours peak. Nothing under this body shows through it, so the
        // light is drawn on top.
        const float step = box.width / static_cast<float>(t.causticCount + 1);
        const float reach = L.barHeight / 2 - t.rimWidth, floorY = L.glass.body.bottom() - t.rimWidth;
        for (int i = 0; i < t.causticCount; ++i) {
            const float cx = box.x + step * static_cast<float>(i + 1);
            b.ellipse({cx - step, floorY - reach, 2 * step, 2 * reach},
                      radial({cx, floorY}, step, reach,
                             {{0, t.caustic[i].withAlpha(t.spillOpacity)}, {1, t.caustic[i].withAlpha(0)}}));
        }
        b.popClip();
        // A little of the palette over the whole glass.
        b.fill(outer, solid(t.tint.withAlpha(t.tintOpacity)));
        // The thick edge bends light: a soft bright band where the body meets
        // the rim. Three stacked strokes stand in for a 3.5 wide stroke
        // blurred by 1.8.
        for (float width : {6.0f, 4.0f, 2.0f})
            b.stroke(inner, width, solid(t.refraction.withAlpha(t.refraction.a * 0.22f)));
        // Band of colour in the lower rim. It fades out over the end caps,
        // where the rim turns upwards.
        const float fade = clampf(L.glass.radius / std::max(1.0f, box.width), 0.02f, 0.45f);
        std::vector<GradientStop> stops;
        stops.push_back({0, t.caustic[0].withAlpha(0)});
        for (int i = 0; i < t.causticCount; ++i) {
            const float u = static_cast<float>(i) / static_cast<float>(t.causticCount - 1);
            stops.push_back({fade + u * (1 - 2 * fade), t.caustic[i].withAlpha(t.causticOpacity)});
        }
        stops.push_back({1, t.caustic[t.causticCount - 1].withAlpha(0)});
        b.line(outlineRun(L.glass, OutlineEdge::Bottom, 2, 0, 1), 2.4f,
               linear({box.x, 0}, {box.right(), 0}, std::move(stops)));
        if (t.rimShade.a > 0) b.stroke(inner, 1, solid(t.rimShade));
    }
    if (t.lipStart.a > 0) {
        // The polished rim catches light at both ends: brightest at the upper
        // left, again at the lower right.
        const std::size_t lip = b.outline(insetOutline(L.glass, 0.75f));
        b.stroke(lip, 1.5f,
                 linear({box.x, box.y}, {box.right(), box.bottom()},
                        {{0, t.lipStart}, {0.55f, t.lipMid}, {1, t.lipEnd}}));
    }
    if (t.edge.a > 0) b.stroke(outer, 1, solid(t.edge));
    if (t.highlight.a > 0)
        b.line(outlineRun(L.glass, OutlineEdge::Top, t.opaque ? 2.0f : t.rimWidth / 2, 0.015f, 0.30f), 1.3f,
               linear({box.x, 0}, {box.x + 0.30f * box.width, 0},
                      {{0, t.highlight.withAlpha(0)}, {0.35f, t.highlight}, {1, t.highlight.withAlpha(0)}}));
}

// The reaction to a click, about the cat's paws: x' = anchor + shift + R·S·(x − anchor).
Affine reactionTransform(const CatPlacement &cat, const CatReaction &r) {
    const float a = r.tilt * 3.14159265f / 180.0f, cs = std::cos(a), sn = std::sin(a);
    Affine m;
    m.a = cs * r.scaleX;
    m.b = sn * r.scaleX;
    m.c = -sn * r.scaleY;
    m.d = cs * r.scaleY;
    m.e = cat.anchor.x + r.shift - (m.a * cat.anchor.x + m.c * cat.anchor.y);
    m.f = cat.anchor.y - (m.b * cat.anchor.x + m.d * cat.anchor.y);
    return m;
}

// Each whole paw, which is drawn again in front of the glass (a round paw is
// about 0.7 as tall as it is wide; CatSprite.pawOutlines on iOS).
std::vector<RectF> pawOvals(const CatPlacement &cat) {
    std::vector<RectF> ovals;
    const RectF &f = cat.frame;
    for (int i = 0; i < cat.sprite->pawCount; ++i) {
        const CatPaw &p = cat.sprite->paws[i];
        const float width = 2 * p.halfWidth * f.width + 0.8f, bottom = cat.anchor.y + p.depth * f.height + 0.4f;
        const float height = std::max(2 * p.depth * f.height, 0.7f * width) + 0.4f;
        ovals.push_back({f.x + p.x * f.width - width / 2, bottom - height, width, height});
    }
    return ovals;
}

// The cats sit behind the glass's top edge: each body shows only outside the
// glass, so its flat cut hides behind the edge, and its paws are drawn again
// over the glass. Every body goes on before any paws, so one cat never cuts
// into the other's paws. In dark appearance 米米莫 (black) gets a warm light
// round his outline.
void cats(Builder &b, const CandidateLayout &L, const CandidateViewModel &model, const Theme &t) {
    if (!L.decorations || L.cats.empty()) return;
    const std::size_t glassPath = b.outline(L.glass);
    const bool dark = t.appearance == Appearance::Dark;
    const auto sprite = [](const CatPlacement &c) { return c.cat == Cat::Mimimo ? Sprite::Mimimo : Sprite::Momo; };
    const auto turn = [&](const CatPlacement &c) { return reactionTransform(c, model.reactions[static_cast<int>(c.cat)]); };
    b.pushClipOut(glassPath);
    for (const auto &c : L.cats) {
        if (dark && c.cat == Cat::Mimimo) b.image(sprite(c), c.frame, turn(c), kGlow, kGlowBlur);
        b.image(sprite(c), c.frame, turn(c));
    }
    b.popClip();
    if (t.contactShadow.a > 0) {
        // Where a paw rests on the glass.
        b.pushClip(glassPath);
        for (const auto &c : L.cats)
            for (const RectF &paw : pawOvals(c)) {
                const RectF shade{paw.x - 0.1f * paw.width, paw.bottom() - 2.4f, 1.2f * paw.width, 4.4f};
                b.ellipse(shade, radial({shade.midX(), shade.midY()}, shade.width / 2, shade.height / 2,
                                        {{0, t.contactShadow}, {1, t.contactShadow.withAlpha(0)}}));
            }
        b.popClip();
    }
    for (const auto &c : L.cats) {
        b.pushClipOvals(pawOvals(c), turn(c));
        b.image(sprite(c), c.frame, turn(c));
        b.popClip();
    }
}

// A paw print tilted 20° to the left, inside `box`.
void paw(Builder &b, const RectF &box, Color color) {
    const float s = box.width, cx = box.midX(), cy = box.midY();
    const float angle = -20.0f, a = angle * 3.14159265f / 180.0f, cs = std::cos(a), sn = std::sin(a);
    const auto turned = [&](float x, float y) {
        const float dx = x - cx, dy = y - cy;
        return PointF{cx + dx * cs - dy * sn, cy + dx * sn + dy * cs};
    };
    const PointF pad = turned(box.x + 0.50f * s, box.y + 0.68f * s);
    b.ellipse({pad.x - 0.27f * s, pad.y - 0.22f * s, 0.54f * s, 0.44f * s}, solid(color), angle);
    const float toes[4][2] = {{0.14f, 0.38f}, {0.36f, 0.17f}, {0.64f, 0.17f}, {0.86f, 0.38f}};
    for (const auto &toe : toes) {
        const PointF p = turned(box.x + toe[0] * s, box.y + toe[1] * s);
        b.ellipse({p.x - 0.115f * s, p.y - 0.115f * s, 0.23f * s, 0.23f * s}, solid(color));
    }
}

// 聖誕's snow along the card's upper edge, and the cats at its end.
void winter(Builder &b, const CandidateLayout &L, const Theme &t) {
    if (!t.highContrast) {
        const float x = L.ground.x - 1, y = L.ground.y - kSnowOver, width = L.ground.width + 2;
        const float end = std::min(kSnowEnd, width / 2);
        b.image(Sprite::SnowLeft, {x, y, end, kSnowHeight}, Affine{});
        if (width > 2 * end) b.image(Sprite::Snow, {x + end, y, width - 2 * end, kSnowHeight}, Affine{});
        b.image(Sprite::SnowRight, {x + width - end, y, end, kSnowHeight}, Affine{});
    }
    if (L.winter[0]) {
        if (t.appearance == Appearance::Dark) b.image(Sprite::WinterMimimo, *L.winter[0], Affine{}, kWinterGlow, kGlowBlur);
        b.image(Sprite::WinterMimimo, *L.winter[0], Affine{});
    }
    if (L.winter[1]) b.image(Sprite::WinterMomo, *L.winter[1], Affine{});
}

// The selected candidate: 字景's stepped block, 聖誕's rounded one, or a bead of tinted glass with a shadow in its own
// colour, light on its upper edge and the light that crossed it gathered inside the lower edge.
void mark(Builder &b, RectF box, CandidateSkin skin, bool pressed, const Theme &t) {
    if (skin == CandidateSkin::Christmas) {
        b.roundRect(box, 8, solid(t.accent));
        return;
    }
    if (glyph(skin)) {
        b.fill(b.outline(steppedOutline(box)), solid(t.accent));
        return;
    }
    if (skin == CandidateSkin::Pack && !t.highContrast) {
        b.plate(Plate::Selected, box, box.height / 2, linear({0, box.y}, {0, box.bottom()}, {{0, t.pillTop}, {1, t.pillBottom}}));
        return;
    }
    // The label and the hit target keep still while the pill responds to a press.
    if (pressed) box = box.inset(box.width * 0.025f, box.height * 0.025f);
    const bool bead = t.pillShadowOpacity > 0;
    const GlassOutline outline = makeBarOutline(GlassShape::Capsule, box);
    if (bead) b.shadow(b.outline(outline), t.pillBottom.withAlpha(t.pillShadowOpacity), 3.5f, pressed ? 0.5f : 1.5f);
    b.roundRect(box, box.height / 2, linear({0, box.y}, {0, box.bottom()}, {{0, t.pillTop}, {1, t.pillBottom}}));
    if (!bead) return;
    b.line(outlineRun(outline, OutlineEdge::Top, 0.5f, 0, 1), 0.8f,
           linear({0, box.y}, {0, box.midY()}, {{0, t.pillHighlight}, {1, t.pillHighlight.withAlpha(0)}}));
    // A wide faint line under a narrow one stands in for a 1.6 wide stroke blurred by 0.8.
    const auto glow = [&](float share) {
        return linear({0, box.midY()}, {0, box.bottom()},
                      {{0, t.pillGlow.withAlpha(0)}, {1, t.pillGlow.withAlpha(t.pillGlow.a * share)}});
    };
    b.line(outlineRun(outline, OutlineEdge::Bottom, 1.6f, 0, 1), 3.2f, glow(0.25f));
    b.line(outlineRun(outline, OutlineEdge::Bottom, 1.2f, 0, 1), 1.6f, glow(0.4f));
}

float between(float from, float to, float t) { return from + (to - from) * t; }
RectF between(const RectF &a, const RectF &b, float t) {
    return {between(a.x, b.x, t), between(a.y, b.y, t), between(a.width, b.width, t), between(a.height, b.height, t)};
}

void candidates(Builder &b, const CandidateLayout &L, const CandidateViewModel &model, const Theme &t) {
    const CandidateType &type = model.type;
    for (const ListCell &cell : L.list.cells) {
        const bool pressed = model.pressed == cell.item;
        if (cell.selected) {
            const bool moving = model.motion.change == ListChange::Select && !model.motion.mark.empty();
            RectF box = moving ? between(model.motion.mark, cell.frame, model.motion.t) : cell.frame;
            // A package draws its mark for each size: on its way it has the size it ends with.
            if (L.skin == CandidateSkin::Pack) box = {box.x, box.y, cell.frame.width, cell.frame.height};
            mark(b, box, L.skin, pressed, t);
        } else if (pressed || model.hovered == cell.item) {
            b.roundRect(cell.frame, glyph(L.skin) ? 0 : L.skin == CandidateSkin::Christmas ? 8 : cell.frame.height / 2, solid(pressed ? t.pressed : t.hover));
        }
    }
    for (const ListCell &cell : L.list.cells) {
        const float middle = cell.frame.midY();
        // Only the glass thins its colours, and not in high contrast.
        const bool full = L.skin != CandidateSkin::Glass || t.highContrast;
        const Color quiet = !cell.selected ? t.number : full ? t.pillText : t.pillText.withAlpha(0.78f);
        b.text(cell.number, cell.numberX, middle, type.small, quiet, true);
        b.text(cell.text, cell.textX, middle, cell.selected ? type.strong : type.text, cell.selected ? t.pillText : t.text);
        if (cell.japanese) paw(b, {cell.pawX, middle - 4, 8, 8}, !cell.selected ? t.paw : full ? t.pillText : t.pillText.withAlpha(0.85f));
    }
}

// The tabs, the count, the arrow and the scroll bar: what stays where it is while the candidates move.
void bar(Builder &b, const CandidateLayout &L, const CandidateViewModel &model, const Theme &t) {
    static const char *const names[2][4] = {
        {"\xE5\x85\xA8\xE9\x83\xA8", "\xE5\x96\xAE\xE5\xAD\x97", "\xE8\xA9\x9E\xE7\xB5\x84", "\xE8\xA1\xA8\xE6\x83\x85"},  // 全部 單字 詞組 表情
        {"\xE5\x85\xA8\xE9\x83\xA8", "\xE5\x8D\x95\xE5\xAD\x97", "\xE8\xAF\x8D\xE7\xBB\x84", "\xE8\xA1\xA8\xE6\x83\x85"}}; // 全部 单字 词组 表情
    // The four tone marks; in type they are too small to read.
    static const std::vector<PointF> tones[4] = {{{2, 5}, {10, 5}}, {{3, 8}, {9, 3}}, {{2, 3}, {6, 8}, {10, 3}}, {{3, 3}, {9, 8}}};
    const ListLayout &list = L.list;
    const TextFace &small = model.type.small;
    for (const ListTab &tab : list.tabs) {
        const RectF &f = tab.frame;
        const Color color = tab.active ? t.text : t.secondaryText;
        if (tab.kind < 4) {
            b.text(names[model.simplified][tab.kind], f.x + 8, f.midY(), small, color);
        } else if (tab.tone >= 1 && tab.tone <= 4) {
            std::vector<PointF> points = tones[tab.tone - 1];
            for (PointF &p : points) p = {p.x + f.x + 6, p.y + f.midY() - 6};
            b.line(std::move(points), 1.5f, solid(color));
            if (tab.tone == 1) b.roundRect({f.x - 7, f.midY() - 6, 1, 12}, 0, solid(t.separator));
        }
        if (tab.active) b.roundRect({f.x, f.bottom() - 2, f.width, 2}, 0, solid(t.accent));
    }
    if (list.open)
        b.text(std::to_string(list.total), list.totalRight, list.arrow ? list.arrow->midY() : L.ground.y + 14, small,
               t.secondaryText, true, TextAlign::Trailing);
    if (list.arrow) {
        const float cx = list.arrow->midX(), cy = list.arrow->midY(), d = list.open ? -2.0f : 2.0f;
        b.line({{cx - 4, cy - d}, {cx, cy + d}, {cx + 4, cy - d}}, 1.7f, solid(t.chevron));
    }
    if (list.track) {
        b.roundRect({list.track->x + 1, list.track->y, 1, list.track->height}, 0, solid(t.separator));
        b.roundRect(list.thumb, 0, solid(t.secondaryText));
    }
}

} // namespace

std::string spriteFile(Sprite sprite) {
    switch (sprite) {
    case Sprite::Mimimo: return catArt(Cat::Mimimo).image;
    case Sprite::Momo: return catArt(Cat::Momo).image;
    case Sprite::WinterMimimo: return "christmas_mimimo.png";
    case Sprite::WinterMomo: return "christmas_momo.png";
    case Sprite::SnowLeft: return "christmas_snow_left.png";
    case Sprite::Snow: return "christmas_snow.png";
    case Sprite::SnowRight: break;
    }
    return "christmas_snow_right.png";
}

Scene buildScene(const CandidateLayout &L, const CandidateViewModel &model, const Theme &t) {
    Builder b;
    b.scene.size = L.size;
    const Motion &m = model.motion;
    // The paper unrolls from the row it was; the glass stays whole and only its words come in.
    const bool sheeted = L.skin != CandidateSkin::Glass;
    const bool unroll = sheeted && m.change == ListChange::Open && m.t < 1;
    if (unroll) {
        const float hidden = std::max(0.0f, L.ground.height - m.height) * (1 - m.t);
        b.pushClipRect({0, m.above ? hidden : 0, L.size.width, L.size.height - hidden});
    }
    if (sheeted) {
        const bool pack = L.skin == CandidateSkin::Pack;
        paper(b, L.ground, t, pack || L.skin == CandidateSkin::Christmas);
        if (pack && !t.highContrast) {
            const bool many = L.list.open || (L.list.cells.size() > 1 && L.list.cells.back().frame.y != L.list.cells.front().frame.y);
            float top = L.ground.y;
            for (const ListTab &tab : L.list.tabs) top = std::max(top, tab.frame.bottom());
            const RectF under = many ? RectF{L.ground.x + 4, top + 4, L.ground.width - 8, L.ground.bottom() - top - 8} : L.ground;
            b.plate(many ? Plate::Panel : Plate::Row, under, 0, solid({0, 0, 0, 0}));
        }
        if (L.picture) {
            // Its first line is the rule between the words and the place.
            const RectF &p = *L.picture;
            b.roundRect(L.pictureBeside ? RectF{p.x, p.y, 1, p.height} : RectF{p.x, p.y, p.width, 1}, 0, solid(t.separator));
            b.picture(L.pictureBeside ? RectF{p.x + 1, p.y, p.width - 1, p.height} : RectF{p.x, p.y + 1, p.width, p.height - 1});
        }
    } else {
        glass(b, L, t);
        // The cats are in front of the glass and under the candidates; no paw reaches the candidates.
        cats(b, L, model, t);
    }
    float opacity = 1, dx = 0, dy = 0;
    switch (m.change) {
    case ListChange::Open: opacity = sheeted ? 1 : between(0.2f, 1, m.t); break;
    case ListChange::Close: opacity = between(0.3f, 1, m.t); break;
    case ListChange::Sift: opacity = between(0.2f, 1, m.t); dx = between(8, 0, m.t); break;
    case ListChange::ScrollDown: opacity = between(0.4f, 1, m.t); dy = between(14, 0, m.t); break;
    case ListChange::ScrollUp: opacity = between(0.4f, 1, m.t); dy = between(-14, 0, m.t); break;
    default: break;
    }
    const bool fade = opacity < 1;
    if (fade) {
        b.pushClipRect(L.ground.inset(1, 1));
        b.pushFade(opacity, dx, dy);
    }
    candidates(b, L, model, t);
    if (fade) {
        b.popFade();
        b.popClip();
    }
    bar(b, L, model, t);
    if (L.skin == CandidateSkin::Christmas) winter(b, L, t);
    if (unroll) b.popClip();
    return std::move(b.scene);
}

Scene buildModeHint(const ModeHint &note, const Theme &t) {
    Builder b;
    const GroundMargin m = kPaperMargin;
    const RectF ground{m.left, m.top, 22 + note.bigWidth + (note.small.empty() ? 0 : note.smallWidth + 7), 32};
    b.scene.size = {ground.right() + m.right, ground.bottom() + m.bottom};
    paper(b, ground, t);
    b.text(note.big, ground.x + 11, ground.midY(), note.bigFace, t.text);
    b.text(note.small, ground.x + 18 + note.bigWidth, ground.midY(), note.smallFace, t.secondaryText);
    return std::move(b.scene);
}

} // namespace meowpuut::ui
