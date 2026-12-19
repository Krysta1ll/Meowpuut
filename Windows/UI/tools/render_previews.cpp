// Writes SVG snapshots of the Windows candidate window for review on macOS.
// The list is the real one (CandidateList.cpp and the shared rules of mp_cand_*),
// so what the snapshots show is what Windows lays out. Text is measured with Core
// Text in PingFang TC, the font rsvg-convert uses for these files; 俐方體 comes
// from Assets/fonts, registered for this process and for rsvg-convert.
// Each state is written twice: the window alone (transparent, as Windows
// composes it) and the same window over a page of text.
//
//   scripts/build-windows-check.sh   (builds this tool and converts to PNG)
#include "../../CandidateList.h"
#include "CandidateLayout.h"
#include "Festival.h"
#include "Scene.h"
#include "SvgSnapshot.h"
#include "Theme.h"

#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#include <ImageIO/ImageIO.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace meowpuut;
using namespace meowpuut::ui;

namespace {

class CoreTextMeasurer : public TextMeasurer {
public:
    float measure(std::string_view text, const TextFace &face) override {
        const std::string key = std::string(face.pixel ? "P" : face.strong ? "M" : "R") + std::to_string(face.size) + "|" + std::string(text);
        if (auto it = cache_.find(key); it != cache_.end()) return it->second;
        CFStringRef str = CFStringCreateWithBytes(nullptr, reinterpret_cast<const UInt8 *>(text.data()),
                                                  static_cast<CFIndex>(text.size()), kCFStringEncodingUTF8, false);
        CTFontRef font = CTFontCreateWithName(face.pixel    ? CFSTR("Meowpuut Pixel A")
                                              : face.strong ? CFSTR("PingFangTC-Medium") : CFSTR("PingFangTC-Regular"),
                                              static_cast<CGFloat>(face.size), nullptr);
        const void *keys[] = {kCTFontAttributeName};
        const void *values[] = {font};
        CFDictionaryRef attrs = CFDictionaryCreate(nullptr, keys, values, 1, &kCFTypeDictionaryKeyCallBacks,
                                                   &kCFTypeDictionaryValueCallBacks);
        CFAttributedStringRef attributed = CFAttributedStringCreate(nullptr, str ? str : CFSTR(""), attrs);
        CTLineRef line = CTLineCreateWithAttributedString(attributed);
        const auto width = static_cast<float>(CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr));
        CFRelease(line);
        CFRelease(attributed);
        CFRelease(attrs);
        CFRelease(font);
        if (str) CFRelease(str);
        cache_[key] = width;
        return width;
    }

private:
    std::map<std::string, float> cache_;
};

std::string base64(const std::string &data) {
    static const char table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((data.size() + 2) / 3 * 4);
    std::size_t i = 0;
    for (; i + 2 < data.size(); i += 3) {
        const unsigned v = (static_cast<unsigned char>(data[i]) << 16) | (static_cast<unsigned char>(data[i + 1]) << 8) |
                           static_cast<unsigned char>(data[i + 2]);
        out += table[(v >> 18) & 63];
        out += table[(v >> 12) & 63];
        out += table[(v >> 6) & 63];
        out += table[v & 63];
    }
    if (i < data.size()) {
        unsigned v = static_cast<unsigned char>(data[i]) << 16;
        if (i + 1 < data.size()) v |= static_cast<unsigned char>(data[i + 1]) << 8;
        out += table[(v >> 18) & 63];
        out += table[(v >> 12) & 63];
        out += i + 1 < data.size() ? table[(v >> 6) & 63] : '=';
        out += '=';
    }
    return out;
}

std::string dataUri(const std::string &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        std::fprintf(stderr, "missing asset %s\n", path.c_str());
        return {};
    }
    const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return "data:image/png;base64," + base64(bytes);
}

// A place 字景 has reached, as the window lays it in: one pixel of the core's picture to a point.
std::string pictureUri(const CandidateLayout &L, bool dark, std::uint32_t place, float hour) {
    if (!L.picture) return {};
    const auto w = static_cast<std::uint32_t>(std::lround(L.picture->width - (L.pictureBeside ? 1 : 0)));
    const auto h = static_cast<std::uint32_t>(std::lround(L.picture->height - (L.pictureBeside ? 0 : 1)));
    MPCandPicture scene{};
    scene.place = place;
    scene.dark = dark ? 1 : 0;
    scene.hour = hour;
    scene.time = 2;
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(w) * h);
    mp_cand_picture(&scene, w, h, pixels.data());
    CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
    // Four pixels to a point, so rsvg-convert does not smooth the picture.
    constexpr std::uint32_t k = 4;
    std::vector<std::uint32_t> large(static_cast<std::size_t>(w) * k * h * k);
    for (std::uint32_t y = 0; y < h * k; ++y)
        for (std::uint32_t x = 0; x < w * k; ++x) large[static_cast<std::size_t>(y) * w * k + x] = pixels[static_cast<std::size_t>(y / k) * w + x / k];
    CGContextRef context = CGBitmapContextCreate(large.data(), w * k, h * k, 8, static_cast<std::size_t>(w) * k * 4, rgb,
                                                 static_cast<std::uint32_t>(kCGImageAlphaNoneSkipFirst) | static_cast<std::uint32_t>(kCGBitmapByteOrder32Little));
    CGImageRef image = CGBitmapContextCreateImage(context);
    CFMutableDataRef data = CFDataCreateMutable(nullptr, 0);
    CGImageDestinationRef file = CGImageDestinationCreateWithData(data, CFSTR("public.png"), 1, nullptr);
    CGImageDestinationAddImage(file, image, nullptr);
    CGImageDestinationFinalize(file);
    const std::string bytes(reinterpret_cast<const char *>(CFDataGetBytePtr(data)), static_cast<std::size_t>(CFDataGetLength(data)));
    for (CFTypeRef object : {static_cast<CFTypeRef>(file), static_cast<CFTypeRef>(data), static_cast<CFTypeRef>(image),
                             static_cast<CFTypeRef>(context), static_cast<CFTypeRef>(rgb)})
        CFRelease(object);
    return "data:image/png;base64," + base64(bytes);
}

struct Words {
    std::string reading;
    std::vector<std::string> row;   // "ja:" marks a Japanese word
};
const Words kSushi{"sushi", {"蘇軾", "素食", "速食", "宿舍", "訴說", "塑身", "ja:寿司", "素什", "蘇", "素", "速", "宿", "訴", "塑", "俗", "酥", "肅",
                             "粟", "溯", "夙", "蔬食", "舒適", "熟識", "書室", "樹石", "數十", "殊勝", "輸", "叔", "淑"}};
const Words kNihao{"nihao", {"你好", "妳好", "你好呀", "擬好", "泥好", "尼好", "你號"}};
const Words kLong{"wojintian", {"ja:我今天想吃寿司然後去河邊散步看夕陽再回家睡覺明天早上還要早起去上班所以不能太晚睡", "我", "握", "窩", "臥"}};
const Words kOne{"miao", {"喵"}};

struct Scenario {
    std::string name;
    Words words = kSushi;
    Appearance appearance = Appearance::Light;
    CandidateFrame frame{};
    GlassShape shape = GlassShape::Capsule;
    Palette palette = Palette::Rose;
    bool open = false, zhuyin = false, pixel = false, highContrast = false, transparency = true;
    int down = 0;                         // times ↓ is pressed after that
    std::size_t place = 0;
    float hour = 15;
    std::optional<std::size_t> hovered = std::nullopt, pressed = std::nullopt;
    float reaction = 0;                   // how far both cats are through their answer to a click
    std::shared_ptr<const FestivalArt> festival = nullptr;
};

CandidateFrame glass() {
    CandidateFrame frame;
    frame.paper = false;
    return frame;
}

// The window laid over a page of body text, the way it sits in an editor.
std::string onPage(const std::string &window, SizeF size, bool dark, float scale) {
    const float pad = 22;
    const float w = size.width + 2 * pad, h = size.height + 2 * pad;
    std::ostringstream s;
    s << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << w * scale << "\" height=\"" << h * scale
      << "\" viewBox=\"0 0 " << w << " " << h << "\">\n<rect width=\"100%\" height=\"100%\" fill=\""
      << (dark ? "#1E1E1E" : "#FFFFFF") << "\"/>\n";
    const char *line = "今天天氣很好，我想去河邊散步，然後吃壽司。The quick brown fox jumps over the lazy dog. "
                       "今天天氣很好，我想去河邊散步，然後吃壽司。The quick brown fox jumps over the lazy dog.";
    for (float y = 15; y < h + 10; y += 24)
        s << "<text x=\"8\" y=\"" << y << "\" font-family=\"PingFang TC\" font-size=\"15\" fill=\""
          << (dark ? "#D4D4D4" : "#1F1F1F") << "\">" << line << "</text>\n";
    std::string nested = window;
    nested.insert(4, " x=\"" + std::to_string(pad) + "\" y=\"" + std::to_string(pad) + "\"");
    s << nested << "</svg>\n";
    return s.str();
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 3 && argc != 5) {
        std::fprintf(stderr, "usage: render_previews <Windows/UI/Assets> <output dir> [<festivals dir> <YYYY-MM-DD or theme id>]\n");
        return 2;
    }
    const std::string assets = argv[1], out = argv[2];
    SvgAssets svgAssets;
    svgAssets.mimimo = dataUri(assets + "/" + catArt(Cat::Mimimo).image);
    svgAssets.momo = dataUri(assets + "/" + catArt(Cat::Momo).image);

    std::vector<Scenario> scenarios;
    for (auto appearance : {Appearance::Light, Appearance::Dark}) {
        const bool dark = appearance == Appearance::Dark;
        const std::string tone = dark ? "dark" : "light";
        // 字景, at another place and hour in each.
        Scenario row{tone + "-paper", kSushi, appearance};
        row.hour = dark ? 22.0f : 15.0f;
        row.hovered = 2;
        scenarios.push_back(row);
        Scenario panel = row;
        panel.name += "-open";
        panel.open = true;
        panel.down = 2;
        panel.place = 3;
        scenarios.push_back(panel);
        Scenario column = row;
        column.name += "-vertical";
        column.frame.vertical = true;
        column.place = 6;
        scenarios.push_back(column);
        Scenario pixel = row;
        pixel.name += "-pixel";
        pixel.pixel = true;
        scenarios.push_back(pixel);
        for (auto shape : {GlassShape::Capsule, GlassShape::Wave, GlassShape::Cloud}) {
            Scenario bar{tone + "-" + glassShapeName(shape), kSushi, appearance, glass(), shape};
            bar.hovered = 2;
            scenarios.push_back(bar);
            Scenario open = bar;
            open.name += "-open";
            open.open = true;
            scenarios.push_back(open);
        }
        for (const char *name : {"ocean", "sage", "lavender", "amber", "graphite"})
            scenarios.push_back({tone + "-capsule-" + name, kSushi, appearance, glass(), GlassShape::Capsule, parsePalette(name)});
        Scenario flat{tone + "-capsule-no-transparency", kSushi, appearance, glass()};
        flat.transparency = false;
        scenarios.push_back(flat);
        scenarios.push_back({tone + "-cloud-single", kOne, appearance, glass(), GlassShape::Cloud});
    }
    for (auto [name, size] : {std::pair{"small", CandidateTextSize::Small}, {"large", CandidateTextSize::Large}})
        for (bool paper : {true, false}) {
            Scenario sized{std::string(paper ? "light-paper-" : "light-capsule-") + name, kSushi};
            sized.frame.paper = paper;
            sized.frame.size = size;
            scenarios.push_back(sized);
        }
    Scenario plain{"light-paper-plain", kSushi};
    plain.frame.plain = true;
    scenarios.push_back(plain);
    scenarios.push_back({"light-paper-single", kOne});
    scenarios.push_back({"light-paper-long", kLong});
    scenarios.push_back({"light-wave-long", kLong, Appearance::Light, glass(), GlassShape::Wave});
    Scenario hello{"light-capsule-nihao", kNihao, Appearance::Light, glass()};
    hello.reaction = 0.33f;
    hello.pressed = 3;
    scenarios.push_back(hello);
    Scenario zhuyin{"dark-cloud-zhuyin", kNihao, Appearance::Dark, glass(), GlassShape::Cloud};
    zhuyin.zhuyin = true;
    scenarios.push_back(zhuyin);
    for (bool open : {false, true}) {
        Scenario contrast{open ? "high-contrast-open" : "high-contrast", kSushi, Appearance::Dark};
        contrast.highContrast = true;
        contrast.frame.picture = false;
        contrast.open = open;
        scenarios.push_back(contrast);
    }

    // Optional festival check: the theme worn on a date, or one theme by id,
    // with its dressed cats, its ornament cluster and its capsule colours.
    std::optional<FestivalTheme> festivalTheme;
    SvgAssets festivalAssets;
    if (argc == 5) {
        const std::string dir = argv[3];
        std::ifstream in(dir + "/festivals.json", std::ios::binary);
        const std::string json((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::string error;
        const auto manifest = parseFestivalManifest(json, &error);
        const FestivalTheme *worn = nullptr;
        for (const auto &theme : manifest.themes)
            if (theme.id == argv[4]) worn = &theme;
        LocalDate day;
        if (!worn && parseLocalDate(argv[4], day)) worn = wornTheme(manifest, day, FestivalWardrobe{});
        if (!worn) { std::fprintf(stderr, "no festival for %s (%s)\n", argv[4], error.c_str()); return 1; }
        festivalTheme = *worn;
        festivalAssets.mimimo = dataUri(dir + "/" + worn->mimimo.image + ".png");
        festivalAssets.momo = dataUri(dir + "/" + worn->momo.image + ".png");
        festivalAssets.ornament = dataUri(dir + "/" + worn->rightImage + ".png");
        const auto art = festivalArt(*worn);
        scenarios.clear();
        for (auto [appearance, shape] : {std::pair{Appearance::Light, GlassShape::Capsule}, {Appearance::Dark, GlassShape::Capsule},
                                         {Appearance::Light, GlassShape::Wave}, {Appearance::Dark, GlassShape::Cloud}}) {
            Scenario festival{"festival-" + worn->id + "-" + (appearance == Appearance::Light ? "light-" : "dark-") + glassShapeName(shape),
                              kSushi, appearance, glass(), shape};
            festival.festival = art;
            scenarios.push_back(festival);
        }
        Scenario panel{"festival-" + worn->id + "-light-open", kSushi, Appearance::Light, glass()};
        panel.open = true;
        panel.festival = art;
        scenarios.push_back(panel);
    }

    for (const char *file : {"pixel_a.ttf", "pixel_b.otf"}) {
        const std::string path = assets + "/fonts/" + file;
        CFURLRef url = CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const UInt8 *>(path.data()),
                                                               static_cast<CFIndex>(path.size()), false);
        if (!CTFontManagerRegisterFontsForURL(url, kCTFontManagerScopeProcess, nullptr)) std::fprintf(stderr, "cannot load %s\n", path.c_str());
        CFRelease(url);
    }
    const auto measurer = std::make_shared<CoreTextMeasurer>();
    const std::string font = "PingFang TC", pixelFont = "Meowpuut Pixel A, Meowpuut Pixel B, PingFang TC";
    const auto write = [&](const std::string &name, const Scene &scene, const SvgAssets &pictures, bool dark) {
        std::ofstream(out + "/" + name + ".svg", std::ios::binary) << renderSvg(scene, pictures, font, pixelFont, 2.0f);
        std::ofstream(out + "/" + name + "-on-page.svg", std::ios::binary)
            << onPage(renderSvg(scene, pictures, font, pixelFont, 1.0f), scene.size, dark, 2.0f);
        std::printf("%s %.0fx%.0f\n", name.c_str(), static_cast<double>(scene.size.width), static_cast<double>(scene.size.height));
    };
    for (const auto &s : scenarios) {
        Snapshot snapshot;
        snapshot.input = snapshot.preedit = s.words.reading;
        for (std::size_t i = 0; i < s.words.row.size(); ++i) {
            const bool japanese = s.words.row[i].rfind("ja:", 0) == 0;
            snapshot.candidates.push_back({japanese ? s.words.row[i].substr(3) : s.words.row[i], i, s.words.reading.size(), japanese});
        }
        const bool dark = s.appearance == Appearance::Dark;
        CandidateViewModel model;
        model.paper = s.frame.paper;
        model.type = CandidateType::of(s.frame.paper, s.pixel, s.frame.size, 2);
        CandidateList list;
        list.setInput(s.zhuyin, false);
        list.configure(candidateOptions(s.frame), model.type, measurer);
        list.sync(snapshot, nullptr, false);
        if (s.open) list.open(true);
        for (int i = 0; i < s.down; ++i) list.key(0xff54, false);
        model.list = list.layout();
        model.size = s.frame.size;
        model.shape = s.shape;
        model.decorations = !s.frame.paper && !s.highContrast;
        model.hovered = s.hovered;
        model.pressed = s.pressed;
        model.festival = s.festival;
        for (Cat cat : {Cat::Mimimo, Cat::Momo}) model.reactions[static_cast<int>(cat)] = catReaction(cat, s.reaction);
        const auto layout = layoutCandidates(model);
        // High contrast uses the colours of Windows' "Night sky" theme.
        const Color window = Color::rgb(0x000000), text = Color::rgb(0xFFFFFF), chosen = Color::rgb(0xD6B4FD),
                    chosenText = Color::rgb(0x2B2B2B), gray = Color::rgb(0xA6A6A6);
        Theme theme = s.frame.paper ? makePaperTheme(s.appearance, s.highContrast, window, text, chosen, chosenText, gray)
                                    : makeTheme(s.appearance, s.palette, s.transparency, s.highContrast, window, text, chosen, chosenText, gray);
        if (festivalTheme) applyFestivalPill(theme, *festivalTheme);
        const Scene scene = buildScene(layout, model, theme);
        // A dressed scene takes the festival's cats; the cluster is the festival's either way.
        SvgAssets pictures = scene.dressed ? festivalAssets : svgAssets;
        pictures.ornament = festivalAssets.ornament;
        pictures.picture = pictureUri(layout, dark, static_cast<std::uint32_t>(s.place), s.hour);
        write(s.name, scene, pictures, dark);
    }
    if (!festivalTheme)
        for (auto appearance : {Appearance::Light, Appearance::Dark})
            for (bool english : {false, true}) {
                ModeHint note;
                note.big = english ? "英" : "中";
                note.small = english ? "" : "注音";
                note.bigFace = {18, true, false};
                note.smallFace = CandidateType::of(true, false, CandidateTextSize::Standard, 2).small;
                note.bigWidth = measurer->measure(note.big, note.bigFace);
                note.smallWidth = measurer->measure(note.small, note.smallFace);
                const bool dark = appearance == Appearance::Dark;
                write(std::string(dark ? "dark" : "light") + "-hint-" + (english ? "english" : "chinese"),
                      buildModeHint(note, makePaperTheme(appearance, false)), {}, dark);
            }
    return 0;
}
