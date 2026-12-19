// Portable layout tests: run on any C++17 compiler (no Windows headers).
//   c++ -std=c++17 -I Windows/UI Windows/UI/*.cpp Windows/UI/tests/layout_test.cpp -o layout_test && ./layout_test
#include "Blur.h"
#include "CandidateLayout.h"
#include "Festival.h"
#include "Scene.h"
#include "SvgSnapshot.h"
#include "Theme.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

using namespace meowpuut::ui;

namespace {
int failures = 0;
void check(bool ok, const char *what, int line) {
    if (!ok) { ++failures; std::fprintf(stderr, "FAIL line %d: %s\n", line, what); }
}
#define CHECK(x) check((x), #x, __LINE__)

// A row or an open panel as the shared rules hand it over (CandidateList::layout), at standard size with
// the glass's measures. The rules themselves are tested in Engine/crates/meowpuut-candidates.
ListLayout listOf(const std::vector<std::string> &words, bool open = false, std::size_t selected = 0) {
    constexpr float lead = 9, row = 35, bar = 28, arrow = 28, trail = 30;
    ListLayout list;
    list.open = open;
    float x = lead, y = open ? bar + 4 : 0;
    for (std::size_t i = 0; i < words.size(); ++i) {
        const float width = 36 + 16 * static_cast<float>(words[i].size()) / 3;
        if (open && i > 0 && i % 4 == 0) { x = lead; y += row; }
        const float height = open ? row - 2 : row - 10;
        list.cells.push_back({i, words[i], std::to_string(i + 1), i == selected, false,
                              {x, open ? y : 5, width, height}, x + 9, x + 21, -1});
        x += width + 2;
        list.size.width = std::max(list.size.width, x);
    }
    list.size.width = open ? std::max(list.size.width + lead, 348.0f) : list.size.width + arrow + trail;
    list.size.height = open ? y + row + 4 : row;
    list.arrow = open ? RectF{list.size.width - arrow - lead, 0, arrow, bar} : RectF{list.size.width - arrow - trail, 0, arrow, row};
    if (open) {
        for (unsigned kind = 0; kind < 4; ++kind) list.tabs.push_back({kind, 0, kind == 0, {lead + 40 * static_cast<float>(kind), 0, 38, bar}});
        list.total = words.size();
        list.totalRight = list.arrow->x - 2;
    }
    return list;
}

const std::vector<std::string> kWords = {"你好", "妳好", "你好呀", "擬好", "泥好", "尼好", "すし"};

CandidateViewModel sample(bool open = false, std::size_t selected = 0) {
    CandidateViewModel m;
    m.paper = false;
    m.type = CandidateType::of(false, false, CandidateTextSize::Standard, 1);
    m.list = listOf(kWords, open, selected);
    m.list.cells.back().japanese = true;
    m.list.cells.back().pawX = m.list.cells.back().frame.right() - 17;
    return m;
}

CandidateViewModel paperSample(bool open = false) {
    auto m = sample(open);
    m.paper = true;
    m.type = CandidateType::of(true, false, CandidateTextSize::Standard, 1);
    m.list.picture = RectF{m.list.size.width, 0, 84, m.list.size.height};
    m.list.size.width += 84;
    return m;
}

void testShapes() {
    const RectF box{10, 20, 400, 40};
    for (auto shape : {GlassShape::Capsule, GlassShape::Wave, GlassShape::Cloud}) {
        const auto o = makeBarOutline(shape, box);
        CHECK(!o.path.empty());
        CHECK(o.polygon.size() > 40);
        CHECK(outlineContains(o, {box.midX(), o.body.midY()}));
        CHECK(!outlineContains(o, {box.x + 0.5f, box.y + 0.5f}));          // corner is outside
        CHECK(!outlineContains(o, {box.right() + 2, box.midY()}));
        for (const auto &p : o.polygon) {
            CHECK(p.x >= box.x - 0.01f && p.x <= box.right() + 0.01f);
            CHECK(p.y >= box.y - 0.01f && p.y <= box.bottom() + 0.01f);
        }
        const float bodyHeight = o.body.height;
        CHECK(bodyHeight > 0 && bodyHeight <= box.height);
    }
    // Capsule: the ends are semicircles of radius h/2.
    const auto cap = makeBarOutline(GlassShape::Capsule, box);
    CHECK(outlineContains(cap, {box.x + 20, box.midY()}));
    CHECK(!outlineContains(cap, {box.x + 3, box.y + 3}));
    // Wave: both edges swell inside the box and the body keeps a constant band.
    const auto wave = makeBarOutline(GlassShape::Wave, box);
    CHECK(std::fabs(wave.body.height - box.height * (1 - 2 * 0.065f)) < 0.01f);
    // Cloud: bumps rise above the body; the gap between two bumps does not.
    const auto cloud = makeBarOutline(GlassShape::Cloud, box);
    const float rise = cloudRise(box.height);
    CHECK(outlineContains(cloud, {box.x + 0.15f * box.width, box.y + rise * 0.4f}));
    CHECK(outlineContains(cloud, {box.x + 0.47f * box.width, box.y + rise * 0.6f}));
    CHECK(!outlineContains(cloud, {box.x + 0.31f * box.width, box.y + rise * 0.2f}));
    // The bottom stays flat: nothing below the box.
    for (const auto &p : cloud.polygon) CHECK(p.y <= box.bottom() + 0.01f);
    // Highlight streak lies inside the glass.
    CHECK(!outlineHighlight(cap, 2, 0.02f, 0.3f).empty());
    for (const auto &p : outlineHighlight(cap, 2, 0.02f, 0.3f)) CHECK(outlineContains(cap, p));
    // The inset outline (the body inside the rim) and the run along the
    // bottom edge stay inside every shape.
    for (auto shape : {GlassShape::Capsule, GlassShape::Wave, GlassShape::Cloud}) {
        for (const auto &o : {makeBarOutline(shape, box), makePanelOutline(shape, {0, 0, 360, 200}, 18, 40)}) {
            const auto inner = insetOutline(o, 3);
            CHECK(inner.polygon.size() > 40 && !inner.path.empty());
            for (const auto &p : inner.polygon) CHECK(outlineContains(o, p));
            CHECK(outlineContains(inner, {o.bounds.midX(), o.body.midY()}));
            CHECK(!outlineContains(inner, {o.bounds.midX(), o.body.bottom() - 1}));   // the rim is outside it
            const auto bottom = outlineRun(o, OutlineEdge::Bottom, 1.5f, 0, 1);
            CHECK(bottom.size() > 20);
            for (std::size_t i = 0; i < bottom.size(); ++i) {
                CHECK(outlineContains(o, bottom[i]));
                CHECK(bottom[i].y > o.body.midY());
                if (i > 0) CHECK(bottom[i].x >= bottom[i - 1].x - 0.01f);
            }
        }
    }
    // Panel outline for every shape.
    for (auto shape : {GlassShape::Capsule, GlassShape::Wave, GlassShape::Cloud}) {
        const auto panel = makePanelOutline(shape, {0, 0, 360, 200}, 18, 40);
        CHECK(outlineContains(panel, {180, 100}));
        CHECK(!outlineContains(panel, {1, 1}));
        CHECK(outlineContains(panel, {4, 100}));   // straight left side
    }
    CHECK(parseGlassShape("wave") == GlassShape::Wave && parseGlassShape("cloud") == GlassShape::Cloud);
    CHECK(parseGlassShape("nope") == GlassShape::Capsule);
}

std::size_t count(const Scene &scene, DrawCommand::Kind kind) {
    std::size_t n = 0;
    for (const auto &c : scene.commands) n += c.kind == kind;
    return n;
}

void testGlass() {
    auto model = sample();
    for (auto shape : {GlassShape::Capsule, GlassShape::Wave, GlassShape::Cloud}) {
        model.shape = shape;
        const auto bar = layoutCandidates(model);
        // The body band is the same height for every shape, and the row stands in it.
        CHECK(std::fabs(bar.glass.body.height - glassHeight(model.size)) < 0.05f);
        CHECK(bar.glass.bounds.bottom() <= bar.size.height);
        for (const auto &c : bar.list.cells) CHECK(outlineContains(bar.glass, {c.frame.midX(), c.frame.midY()}));
        // Both cats, 米米莫 at the left end and 莫莫 at the right.
        CHECK(bar.cats.size() == 2 && bar.cats[0].cat == Cat::Mimimo && bar.cats[1].cat == Cat::Momo);
        CHECK(bar.cats[0].anchor.x < bar.glass.bounds.midX() && bar.cats[1].anchor.x > bar.glass.bounds.midX());
        // Opening the panel does not move the glass's corner, and 米米莫 keeps his seat.
        auto open = sample(true);
        open.shape = shape;
        const auto panel = layoutCandidates(open);
        CHECK(std::fabs(panel.anchorX - bar.anchorX) < 0.01f);
        CHECK(std::fabs(panel.glass.bounds.x - bar.glass.bounds.x) < 0.01f);
        for (const auto &c : panel.list.cells) CHECK(outlineContains(panel.glass, {c.frame.midX(), c.frame.midY()}));
        if (shape == GlassShape::Capsule)
            CHECK(std::fabs(panel.cats[0].frame.x - bar.cats[0].frame.x) < 0.01f &&
                  std::fabs(panel.cats[0].frame.y - bar.cats[0].frame.y) < 0.3f);
    }
}

void testPaper() {
    for (bool open : {false, true}) {
        const auto model = paperSample(open);
        const auto L = layoutCandidates(model);
        CHECK(L.cats.empty() && !L.ornament);
        CHECK(L.ground.width == model.list.size.width && L.ground.height == model.list.size.height);
        CHECK(L.picture && L.pictureBeside);
        if (!L.picture) continue;
        // The picture stays inside the frame and clear of the words.
        CHECK(L.picture->right() <= L.ground.right() - 1 && L.picture->y >= L.ground.y + 1 && L.picture->bottom() <= L.ground.bottom() - 1);
        for (const auto &c : L.list.cells) CHECK(!c.frame.intersects(*L.picture));
        const auto scene = buildScene(L, model, makePaperTheme(Appearance::Light, false));
        CHECK(count(scene, DrawCommand::Kind::Picture) == 1 && count(scene, DrawCommand::Kind::Image) == 0);
    }
    const auto outline = steppedOutline({10, 10, 100, 40});
    CHECK(!outlineContains(outline, {11, 11}) && outlineContains(outline, {15, 11}) && outlineContains(outline, {11, 15}));
    // 俐方體 stands on whole multiples of 12 device pixels at every display scale.
    for (float scale : {1.0f, 1.25f, 1.5f, 2.0f})
        for (auto size : {CandidateTextSize::Small, CandidateTextSize::Standard, CandidateTextSize::Large}) {
            const float pixels = CandidateType::of(true, true, size, scale).text.size * scale / 12;
            CHECK(pixels >= 1 && std::fabs(pixels - std::round(pixels)) < 1e-4f);
        }
}

// The edge's height at x, from the drawn outline.
float edgeAt(const CandidateLayout &L, float x) {
    const auto run = outlineRun(L.glass, OutlineEdge::Top, 0, 0, 1);
    for (std::size_t i = 1; i < run.size(); ++i)
        if (run[i].x >= x) {
            const PointF a = run[i - 1], b = run[i];
            return a.y + (b.y - a.y) * clampf((x - a.x) / std::max(0.001f, b.x - a.x), 0, 1);
        }
    return run.back().y;
}

void testCatsSeat() {
    // On a short bar or a long one, collapsed or expanded, every cat shown sits
    // on the glass's top edge inside the window, and no paw reaches a
    // candidate or the expand arrow.
    for (auto shape : {GlassShape::Capsule, GlassShape::Wave, GlassShape::Cloud}) {
        for (std::size_t n : {std::size_t(1), std::size_t(2), std::size_t(3), std::size_t(7)}) {
            for (bool expanded : {false, true}) {
                auto model = sample();
                model.list = listOf({kWords.begin(), kWords.begin() + static_cast<std::ptrdiff_t>(n)}, expanded);
                model.shape = shape;
                const auto L = layoutCandidates(model);
                // 莫莫 is always there: five clicks on her switch the script.
                CHECK(!L.cats.empty() && L.cats.back().cat == Cat::Momo);
                if (n >= 3) CHECK(L.cats.size() == 2);
                for (const auto &cat : L.cats) {
                    const RectF body = cat.body();
                    CHECK(body.x >= 0 && body.y >= 0 && body.right() <= L.size.width && body.bottom() <= L.size.height);
                    CHECK(std::fabs(cat.frame.width / cat.frame.height - cat.sprite->width / cat.sprite->height) < 1e-4f);
                    // The anchor is on the lowest point of the edge under the cut: never above the edge.
                    CHECK(cat.anchor.y >= edgeAt(L, cat.anchor.x) - 0.3f);
                    CHECK(cat.anchor.y - edgeAt(L, cat.anchor.x) <= 4.5f);
                    for (int i = 0; i < cat.sprite->pawCount; ++i) {
                        for (const auto &c : L.list.cells) CHECK(!cat.paw(i).intersects(c.frame));
                        CHECK(!cat.paw(i).intersects(L.list.arrow->inset(9, 15)));
                    }
                }
                if (L.cats.size() == 2) CHECK(L.cats[0].body().right() < L.cats[1].body().x);
                if (L.shape == GlassShape::Cloud && !expanded) {
                    // The bumps are still there, right of his eyes.
                    float top = L.glass.body.y;
                    for (const auto &p : L.glass.polygon) top = std::min(top, p.y);
                    CHECK(top < L.glass.body.y - 4);
                }
            }
        }
    }
}

void testHitTesting() {
    const auto L = layoutCandidates(sample());
    for (const auto &c : L.list.cells) {
        const auto hit = hitTest(L, {c.frame.midX(), c.frame.midY()});
        CHECK(hit.kind == HitKind::Candidate && hit.index == c.item);
    }
    CHECK(hitTest(L, {L.list.arrow->midX(), L.list.arrow->midY()}).kind == HitKind::Arrow);
    CHECK(hitTest(L, {L.cats[0].touch().midX(), L.cats[0].touch().midY()}).kind == HitKind::Mimimo);
    CHECK(hitTest(L, {L.cats[1].touch().midX(), L.cats[1].touch().midY()}).kind == HitKind::Momo);
    // A paw over the glass is not a cat to click.
    CHECK(hitTest(L, {L.cats[0].paw(0).midX(), L.cats[0].anchor.y + 0.5f}).kind != HitKind::Mimimo);
    CHECK(hitTest(L, {1, 1}).kind == HitKind::None);
    const auto panel = layoutCandidates(sample(true));
    for (std::size_t i = 0; i < panel.list.tabs.size(); ++i) {
        const auto hit = hitTest(panel, {panel.list.tabs[i].frame.midX(), panel.list.tabs[i].frame.midY()});
        CHECK(hit.kind == HitKind::Tab && hit.index == i);
    }
}

// FINAL.md §4.2 乙: while 米米莫 walks on your window's top edge only 莫莫 sits on the glass, and the
// glass itself does not move or change size when he leaves or comes back.
void testDeskSeat() {
    for (auto shape : {GlassShape::Capsule, GlassShape::Wave, GlassShape::Cloud})
        for (bool expanded : {false, true}) {
            auto model = sample(expanded);
            model.shape = shape;
            const auto both = layoutCandidates(model);
            model.seated = 2;
            const auto L = layoutCandidates(model);
            CHECK(both.cats.size() == 2);
            CHECK(L.cats.size() == 1 && L.cats[0].cat == Cat::Momo);
            if (L.cats.size() != 1 || both.cats.size() != 2) continue;
            CHECK(L.size.width == both.size.width && L.size.height == both.size.height);
            CHECK(L.glass.bounds.x == both.glass.bounds.x && L.anchorX == both.anchorX);
            CHECK(L.cats[0].frame.x == both.cats[1].frame.x && L.cats[0].frame.y == both.cats[1].frame.y);
            CHECK(hitTest(L, {L.cats[0].touch().midX(), L.cats[0].touch().midY()}).kind == HitKind::Momo);
            CHECK(hitTest(L, {both.cats[0].touch().midX(), both.cats[0].touch().midY()}).kind != HitKind::Mimimo);
            model.seated = 0;
            CHECK(layoutCandidates(model).cats.empty());
        }
}

void testThemes() {
    // Selection colours follow Sources/GlassShapes.swift.
    const auto graphite = makeTheme(Appearance::Dark, Palette::Graphite, true, false);
    CHECK(std::fabs(graphite.pillTop.r - Color::rgb(0x7E848D).r) < 1e-4f && std::fabs(graphite.pillBottom.b - Color::rgb(0x666C75).b) < 1e-4f);
    // Light pills: white text at least 3.2:1 at the top and 4:1 at the bottom.
    const struct { Palette palette; std::uint32_t top, bottom; } lightPills[] = {
        {Palette::Rose, 0xAB8689, 0x946D71},     {Palette::Ocean, 0x7892AD, 0x5C7A9B},
        {Palette::Sage, 0x7F9583, 0x647D69},     {Palette::Lavender, 0x9A88B3, 0x816EA0},
        {Palette::Amber, 0xA78B60, 0x927242},    {Palette::Graphite, 0x8B9099, 0x717781}};
    for (const auto &expected : lightPills) {
        const auto light = makeTheme(Appearance::Light, expected.palette, true, false);
        const auto top = Color::rgb(expected.top), bottom = Color::rgb(expected.bottom);
        CHECK(light.pillTop.r == top.r && light.pillTop.g == top.g && light.pillTop.b == top.b);
        CHECK(light.pillBottom.r == bottom.r && light.pillBottom.g == bottom.g && light.pillBottom.b == bottom.b);
    }
    // The dark rim follows the palette: blue for ocean, warm for amber.
    const auto ocean = makeTheme(Appearance::Dark, Palette::Ocean, true, false);
    const auto amber = makeTheme(Appearance::Dark, Palette::Amber, true, false);
    CHECK(ocean.lipStart.b > ocean.lipStart.r && amber.lipStart.r > amber.lipStart.b);
    CHECK(ocean.caustic[0].b > ocean.caustic[0].r && ocean.causticCount == 4);
    const auto hc = makeTheme(Appearance::Light, Palette::Rose, true, true, Color::rgb(0x000000),
                              Color::rgb(0xFFFFFF), Color::rgb(0x1AEBFF), Color::rgb(0x000000));
    CHECK(hc.opaque && hc.causticCount == 0 && hc.shadow.a == 0);
    const auto plain = makeTheme(Appearance::Dark, Palette::Sage, false, false);
    CHECK(plain.opaque && plain.causticCount == 0 && plain.glassTop.a == 1);
    // Without live blur the body must hide the text behind it.
    for (auto appearance : {Appearance::Light, Appearance::Dark}) {
        const auto glassy = makeTheme(appearance, Palette::Rose, true, false);
        CHECK(glassy.glassTop.a >= 0.95f && glassy.glassBottom.a >= 0.95f);
        CHECK(glassy.rimTint.a < glassy.glassTop.a);
    }
}

const DrawCommand *findText(const Scene &scene, const std::string &text) {
    for (const auto &c : scene.commands)
        if (c.kind == DrawCommand::Kind::Text && c.text == text) return &c;
    return nullptr;
}

void testScene() {
    for (auto shape : {GlassShape::Capsule, GlassShape::Wave, GlassShape::Cloud}) {
        for (bool expanded : {false, true}) {
            for (auto appearance : {Appearance::Light, Appearance::Dark}) {
                auto model = sample(expanded, 2);
                model.hovered = 4;
                model.shape = shape;
                const auto L = layoutCandidates(model);
                const auto scene = buildScene(L, model, makeTheme(appearance, Palette::Rose, true, false));
                CHECK(!scene.commands.empty() && scene.commands.front().kind == DrawCommand::Kind::Shadow);
                int depth = 0;
                bool glassSeen = false, textSeen = false;
                std::size_t cats = 0;
                for (const auto &c : scene.commands) {
                    using Kind = DrawCommand::Kind;
                    if (c.kind == Kind::PushClip || c.kind == Kind::PushClipOut || c.kind == Kind::PushClipOvals) ++depth;
                    if (c.kind == Kind::PopClip) --depth;
                    CHECK(depth >= 0 && depth <= 1);
                    if (c.kind == Kind::Shadow || c.kind == Kind::FillPath || c.kind == Kind::StrokePath ||
                        c.kind == Kind::PushClip || c.kind == Kind::PushClipOut)
                        CHECK(c.path < scene.outlines.size());
                    if (c.kind == Kind::FillPath) glassSeen = true;
                    if (c.kind == Kind::Text) textSeen = true;
                    // The cats are in front of the glass and under the candidates, always inside a clip.
                    if (c.kind == Kind::Image) {
                        CHECK(glassSeen && !textSeen && depth == 1);
                        cats += c.tint.a == 0;
                        // Only 米米莫, only in dark, gets the warm light.
                        if (c.tint.a > 0) CHECK(c.sprite == Sprite::Mimimo && appearance == Appearance::Dark);
                    }
                    if (c.kind == Kind::PushClipOvals) CHECK(!c.ovals.empty());
                    if (c.kind == Kind::StrokeLine) CHECK(c.points.size() >= 2);
                    // Stops that differ in alpha keep one RGB (see Paint).
                    for (std::size_t i = 1; i < c.paint.stops.size(); ++i) {
                        const auto &a = c.paint.stops[i - 1].color, &b = c.paint.stops[i].color;
                        CHECK(c.paint.stops[i].offset >= c.paint.stops[i - 1].offset);
                        if (a.a != b.a) CHECK(a.r == b.r && a.g == b.g && a.b == b.b);
                    }
                }
                CHECK(depth == 0);
                // The body is laid inside the rim; the cat shows on it blurred.
                // Outlines: glass, body, lip and the selected pill.
                // Each cat's body once outside the glass and its paws once over it.
                CHECK(cats == 4);
                // The glass, its inner body, its lip, the selected pill and the glass again for the cats.
                CHECK(scene.outlines.size() == 5);
                // The inner body, and the paw shadows on the glass.
                CHECK(count(scene, DrawCommand::Kind::PushClip) == 2);
                CHECK(count(scene, DrawCommand::Kind::PushClipOut) == 1 && count(scene, DrawCommand::Kind::PushClipOvals) == 2);
                // Two under the glass, one under the selected pill.
                CHECK(count(scene, DrawCommand::Kind::Shadow) == 3);
                // The selected pill, the hover wash, and the line under the chosen tab.
                CHECK(count(scene, DrawCommand::Kind::FillRoundRect) == (expanded ? 3u : 2u));
                for (const auto &cell : L.list.cells) {
                    const auto *text = findText(scene, cell.text);
                    CHECK(text != nullptr);
                    if (text) CHECK(text->face == (cell.selected ? model.type.strong : model.type.text));
                }
                CHECK(findText(scene, "1") != nullptr && findText(scene, "7") != nullptr);
            }
        }
    }
    auto model = sample(false, 2);
    // Transparency off: one flat fill, no rim, nothing blurred but the shadow; the only clip is the paw shadows'.
    const auto L = layoutCandidates(model);
    const auto flat = buildScene(L, model, makeTheme(Appearance::Light, Palette::Rose, false, false));
    CHECK(count(flat, DrawCommand::Kind::PushClip) == 1);
    for (const auto &c : flat.commands) CHECK(c.kind != DrawCommand::Kind::Image || c.blur == 0);
    // High contrast: no shadow, no cats.
    model.decorations = false;
    const auto hcLayout = layoutCandidates(model);
    const auto hc = buildScene(hcLayout, model,
                               makeTheme(Appearance::Dark, Palette::Rose, true, true, Color::rgb(0x000000), Color::rgb(0xFFFFFF),
                                         Color::rgb(0x1AEBFF), Color::rgb(0x000000), Color::rgb(0x808080)));
    CHECK(count(hc, DrawCommand::Kind::Shadow) == 0 && count(hc, DrawCommand::Kind::Image) == 0);
    CHECK(count(hc, DrawCommand::Kind::StrokePath) == 1);   // the border
    // A pressed candidate gets its own wash.
    model.decorations = true;
    model.pressed = 5;
    const auto pressed = buildScene(L, model, makeTheme(Appearance::Light, Palette::Rose, true, false));
    CHECK(count(pressed, DrawCommand::Kind::FillRoundRect) == 2);
    // Half way through opening, the words are faded inside a clip that closes again.
    auto opening = paperSample(true);
    opening.motion = {ListChange::Open, 0.5f, 40, {}, false};
    const auto unrolling = buildScene(layoutCandidates(opening), opening, makePaperTheme(Appearance::Dark, false));
    CHECK(count(unrolling, DrawCommand::Kind::PushClipRect) == count(unrolling, DrawCommand::Kind::PopClip));
    CHECK(unrolling.commands.front().kind == DrawCommand::Kind::PushClipRect);
}

void testSvg() {
    const auto model = sample(false, 2);
    const auto scene = buildScene(layoutCandidates(model), model, makeTheme(Appearance::Light, Palette::Rose, true, false));
    const auto svg = renderSvg(scene, SvgAssets{});
    CHECK(svg.find("<svg") == 0);
    CHECK(svg.find("linearGradient") != std::string::npos);
    CHECK(svg.find("\xE4\xBD\xA0\xE5\xA5\xBD\xE5\x91\x80") != std::string::npos); // 你好呀
    CHECK(svg.find("</svg>") != std::string::npos);
    // Every <g> opened for a clip or a filter is closed.
    std::size_t open = 0, close = 0;
    for (std::size_t at = svg.find("<g "); at != std::string::npos; at = svg.find("<g ", at + 1)) ++open;
    for (std::size_t at = svg.find("</g>"); at != std::string::npos; at = svg.find("</g>", at + 1)) ++close;
    CHECK(open == close && open > 0);
}

void testPlacement() {
    const auto L = layoutCandidates(sample());
    const PixelRect work{0, 0, 1920, 1040};
    for (float scale : {1.0f, 1.5f, 2.0f}) {
        const auto px = [scale](float v) { return static_cast<long>(std::lround(v * scale)); };
        // Room below: the cats start just under the caret, the first candidate at its left edge.
        const PixelRect caret{600, 300, 602, 330};
        auto at = placeNearCaret(L, scale, caret, work);
        CHECK(at.x + px(L.anchorX) == caret.left);
        CHECK(at.y + px(L.content.y) == caret.bottom + px(6));
        // Near the bottom: above the caret, glass just over the line.
        const PixelRect low{600, 1000, 602, 1030};
        at = placeNearCaret(L, scale, low, work);
        CHECK(at.y + px(L.content.bottom()) == low.top - px(6));
        // Right edge: the glass and 莫莫 stay inside the work area.
        const PixelRect right{1900, 300, 1902, 330};
        at = placeNearCaret(L, scale, right, work);
        CHECK(at.x + px(L.content.right()) <= work.right);
        CHECK(at.x + px(L.content.right()) >= work.right - 1);
        // Left edge: 米米莫 stays inside; only the shadow margin may hang out.
        const PixelRect left{2, 300, 4, 330};
        at = placeNearCaret(L, scale, left, work);
        CHECK(at.x + px(L.content.x) >= work.left);
        CHECK(at.x <= work.left);
        // A work area on a monitor to the left of the primary one.
        const PixelRect second{-2560, -200, 0, 1200};
        at = placeNearCaret(L, scale, {-2500, 100, -2498, 130}, second);
        CHECK(at.x + px(L.content.x) >= second.left && at.x + px(L.content.right()) <= second.right);
        CHECK(at.y + px(L.content.y) >= 130);
        // A screen too short for either side: the content still fits inside it.
        const PixelRect tiny{0, 0, 1920, px(L.content.height) + 30};
        at = placeNearCaret(L, scale, {600, 20, 602, 50}, tiny);
        CHECK(at.y + px(L.content.y) >= tiny.top && at.y + px(L.content.bottom()) <= tiny.bottom);
    }
    // The shadow margins are not part of the content; the cats are.
    CHECK(L.content.x > 0 && L.content.right() < L.size.width && L.content.bottom() < L.size.height);
    for (const auto &cat : L.cats) CHECK(L.content.y <= cat.body().y);
    // Clicks land on the glass and the cats, not on the shadow around them.
    CHECK(coversPoint(L, {L.glass.bounds.midX(), L.glass.body.midY()}));
    CHECK(coversPoint(L, {L.cats[1].touch().midX(), L.cats[1].touch().y + 3}));
    CHECK(!coversPoint(L, {L.glass.bounds.midX(), L.size.height - 2}));
    CHECK(!coversPoint(L, {L.glass.bounds.midX(), 1}));
}

void testShadowMask() {
    const std::vector<PointF> square{{20, 20}, {80, 20}, {80, 60}, {20, 60}};
    for (float scale : {1.0f, 0.5f}) {
        const auto mask = shadowMask(square, {100, 80}, scale, 4);
        CHECK(mask.width == static_cast<int>(100 * scale) && mask.height == static_cast<int>(80 * scale));
        CHECK(mask.alpha.size() == static_cast<std::size_t>(mask.width * mask.height));
        const auto at = [&](float x, float y) {
            return mask.alpha[static_cast<std::size_t>(static_cast<int>(y * scale) * mask.width + static_cast<int>(x * scale))];
        };
        CHECK(at(50, 40) > 245);              // well inside
        CHECK(at(2, 2) == 0 && at(97, 77) == 0);
        CHECK(at(20, 40) > 90 && at(20, 40) < 165);   // on the edge: about half
        CHECK(at(14, 40) > 0 && at(14, 40) < at(20, 40));
    }
    CHECK(shadowMask({}, {100, 80}, 1, 4).alpha.empty());
    // An unblurred mask is the plain coverage.
    const auto hard = shadowMask(square, {100, 80}, 1, 0);
    CHECK(hard.alpha[40 * 100 + 50] == 255 && hard.alpha[40 * 100 + 10] == 0 && hard.alpha[10 * 100 + 50] == 0);
    // Blurring premultiplied pixels keeps a flat area flat and softens an edge.
    std::vector<std::uint8_t> px(40 * 40 * 4, 0);
    for (int y = 0; y < 40; ++y)
        for (int x = 20; x < 40; ++x)
            for (int c = 0; c < 4; ++c) px[static_cast<std::size_t>((y * 40 + x) * 4 + c)] = 200;
    blurPremultiplied(px, 40, 40, 2);
    CHECK(px[(20 * 40 + 34) * 4] > 195 && px[(20 * 40 + 4) * 4] == 0);
    CHECK(px[(20 * 40 + 20) * 4] > 60 && px[(20 * 40 + 20) * 4] < 140);
}
std::string readFile(const std::string &path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// The repository root, from this file's path.
std::string repoRoot() {
    const std::string file = __FILE__;
    const auto at = file.rfind("Windows/UI/tests/");
    return at == std::string::npos ? std::string() : file.substr(0, at); // "" when compiled from the root
}

LocalDate date(const std::string &text) {
    LocalDate d;
    parseLocalDate(text, d);
    return d;
}

// The same cases as iOS/tests/FestivalsTests.swift and Android's LogicTest.
void testFestivals() {
    const std::string root = repoRoot();
    std::string error;
    const auto fixture = parseFestivalManifest(readFile(root + "Windows/UI/tests/festivals/fixture.json"), &error);
    CHECK(fixture.themes.size() == 4 && fixture.leadDays == 7 && !error.empty());
    CHECK(fixture.themes.size() == 4 && fixture.themes[0].id == "alpha" && fixture.themes[1].id == "beta" &&
          fixture.themes[2].id == "gamma" && fixture.themes[3].id == "delta");
    if (fixture.themes.size() != 4) return;
    const auto &alpha = fixture.themes[0];
    CHECK(alpha.trim.caps.left == 70 && alpha.trim.caps.right == 70 && alpha.trim.safeText.left == 90);
    CHECK(alpha.momo.image == "alpha_momo" && alpha.ja == "\xE3\x82\xA2\xE3\x83\xAB\xE3\x83\x95\xE3\x82\xA1");
    CHECK(alpha.days.size() == 1 && alpha.days[0].first.key() == 20270205 && alpha.days[0].main.key() == 20270206 &&
          alpha.days[0].last.key() == 20270212);
    CHECK(alpha.colors.dark.size() == 2 && alpha.colors.dark[1] == "#990000");

    const auto worn = [&](const char *day, const FestivalWardrobe &wardrobe) {
        const auto *theme = wornTheme(fixture, date(day), wardrobe);
        return theme ? theme->id : std::string("-");
    };
    const FestivalWardrobe all;
    const char *days[] = {"2027-01-28", "2027-01-29", "2027-02-02", "2027-02-06", "2027-02-07", "2027-02-09",
                          "2027-02-10", "2027-02-12", "2027-02-13", "2027-02-14", "2027-02-15"};
    const char *want[] = {"-", "alpha", "alpha", "alpha", "alpha", "delta", "alpha", "alpha", "beta", "gamma", "-"};
    for (int i = 0; i < 11; ++i) CHECK(worn(days[i], all) == want[i]);
    CHECK(worn("2027-02-13", {true, {"beta"}}) == "gamma" && worn("2027-02-14", {true, {"beta"}}) == "gamma");
    CHECK(worn("2027-02-06", {true, {"alpha"}}) == "delta" && worn("2027-02-06", {false, {}}) == "-");
    const auto met = [&](const char *since, const char *today) {
        std::string ids;
        for (const auto *theme : metThemes(fixture, date(since), date(today))) ids += theme->id + " ";
        return ids;
    };
    CHECK(met("2027-02-01", "2027-02-01") == "alpha " && met("2027-02-01", "2027-02-07") == "alpha beta gamma delta ");
    CHECK(met("2027-02-13", "2027-02-13") == "beta gamma " && met("2027-03-01", "2028-02-07") == "beta ");

    // Every day of 2026-2030 against the file the Swift tests write.
    const auto shipped = parseFestivalManifest(readFile(root + "Windows/UI/Assets/festivals/festivals.json"));
    CHECK(shipped.themes.size() == 24);
    std::ifstream lines(root + "Windows/UI/tests/festivals/worn-2026-2030.txt");
    std::string line;
    std::getline(lines, line);
    FestivalWardrobe some;
    {
        std::istringstream ids(line.substr(line.find(": ") + 2));
        for (std::string id; ids >> id;) some.skipped.insert(id);
    }
    int compared = 0, wrong = 0;
    while (std::getline(lines, line)) {
        std::istringstream fields(line);
        std::string day, a, b;
        fields >> day >> a >> b;
        const auto *x = wornTheme(shipped, date(day), all), *y = wornTheme(shipped, date(day), some);
        if ((x ? x->id : "-") != a || (y ? y->id : "-") != b) {
            if (++wrong <= 5) std::fprintf(stderr, "worn on %s differs\n", day.c_str());
        }
        ++compared;
    }
    CHECK(compared == 1826 && wrong == 0 && some.skipped.size() == 4);

    // A festival day: the dressed pair at the ends, the cluster past the arrow, on every shape.
    for (const auto &theme : shipped.themes) {
        const auto art = festivalArt(theme);
        CHECK(art != nullptr && art->rightWidth > 0);
        if (!art) continue;
        for (auto shape : {GlassShape::Capsule, GlassShape::Wave, GlassShape::Cloud}) {
                    auto model = sample();
            model.shape = shape;
            model.festival = art;
            const auto L = layoutCandidates(model);
            CHECK(L.dressed && L.cats.size() == 2 && L.ornament && L.ornament->x > L.list.arrow->midX() && L.ornament->right() <= L.size.width);
            model.seated = 2;  // 米米莫 is out on the desk: the dressed 莫莫 alone
            const auto alone = layoutCandidates(model);
            CHECK(alone.dressed && alone.cats.size() == 1 && alone.cats[0].cat == Cat::Momo);
            model.seated = 3;
            model.decorations = false;  // high contrast: no cats, no ornaments
            const auto plain = layoutCandidates(model);
            CHECK(!plain.dressed && !plain.ornament);
        }
    }

    CHECK(parseFestivalManifest(R"({"version":1,"outfits":[]})").themes.empty());
    CHECK(parseFestivalManifest("").themes.empty());
    CHECK(parseFestivalManifest("{not json").themes.empty());
    // Nesting deeper than the reader allows is refused, not followed.
    const std::string deep = std::string(200, '[') + std::string(200, ']');
    CHECK(parseFestivalManifest("{\"version\":2,\"leadDays\":7,\"x\":" + deep + ",\"themes\":[]}", &error).themes.empty());
    LocalDate d;
    CHECK(parseLocalDate("2028-02-29", d) && !parseLocalDate("2027-02-29", d) && !parseLocalDate("2027-13-01", d));
    CHECK(dayNumber(date("1970-01-01")) == 0 && dayNumber(date("2028-03-01")) - dayNumber(date("2028-02-28")) == 2);
    CHECK(!parseHexColor("C8463C") && parseHexColor("#c8463c"));

    // The capsule takes the theme's light or dark pair.
    auto theme = makeTheme(Appearance::Light, Palette::Rose, true, false);
    applyFestivalPill(theme, alpha);
    CHECK(std::fabs(theme.pillTop.r - 0xBB / 255.0f) < 1e-3f && std::fabs(theme.pillBottom.r - 0xAA / 255.0f) < 1e-3f);
    auto dark = makeTheme(Appearance::Dark, Palette::Rose, true, false);
    applyFestivalPill(dark, alpha);
    CHECK(std::fabs(dark.pillBottom.r - 0x99 / 255.0f) < 1e-3f);
    auto contrast = makeTheme(Appearance::Light, Palette::Rose, true, true);
    const auto before = contrast.pillBottom.r;
    applyFestivalPill(contrast, alpha);
    CHECK(contrast.pillBottom.r == before);

    // The cats' pictures reach the snapshot by name.
    const auto model = sample();
    const auto L = layoutCandidates(model);
    SvgAssets assets;
    assets.mimimo = "mimimo.png";
    assets.momo = "momo.png";
    const auto svg = renderSvg(buildScene(L, model, theme), assets);
    CHECK(svg.find("mimimo.png") != std::string::npos && svg.find("momo.png") != std::string::npos);
}
} // namespace

int main() {
    testShapes();
    testGlass();
    testPaper();
    testCatsSeat();
    testHitTesting();
    testDeskSeat();
    testThemes();
    testScene();
    testSvg();
    testPlacement();
    testShadowMask();
    testFestivals();
    if (failures) { std::fprintf(stderr, "%d failure(s)\n", failures); return 1; }
    std::puts("layout_test: all checks passed");
    return 0;
}
