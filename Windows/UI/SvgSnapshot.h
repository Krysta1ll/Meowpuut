#pragma once
// Writes a scene as standalone SVG, to look at the Windows candidate window
// on any machine (rsvg-convert turns it into a PNG).
#include "Scene.h"

#include <functional>
#include <map>
#include <string>

namespace meowpuut::ui {

struct SvgAssets {
    std::map<std::string, std::string> images; // data: URIs (or file paths) by spriteFile()
    std::string picture;   // 字景's place, as it fills DrawCommand::Kind::Picture
    struct Laid { std::string href; RectF rect; };
    std::function<Laid(const DrawCommand &)> plate; // of a skin package
    Laid cats;             // a package's, over everything
};

std::string renderSvg(const Scene &scene, const SvgAssets &assets,
                      const std::string &fontFamily = "Microsoft JhengHei UI, PingFang TC, sans-serif",
                      const std::string &pixelFamily = "Meowpuut Pixel A, Meowpuut Pixel B, PingFang TC, sans-serif",
                      float scale = 2.0f);

} // namespace meowpuut::ui
