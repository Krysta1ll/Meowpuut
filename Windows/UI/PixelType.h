#pragma once
// 俐方體 on Windows: Cubic 11 (the family "Meowpuut Pixel A") with Fusion Pixel ("Meowpuut Pixel B") for what it
// lacks and the system's fallback for the rest. Both fonts are SIL OFL 1.1 files next to the DLL (Assets\fonts,
// THIRD_PARTY.md §10), loaded privately into an isolated DirectWrite factory's own font collection: nothing is
// installed, and no other program sees them. Set it at whole multiples of 12 device pixels, without antialiasing.
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <memory>
#include <string>
#include <string_view>

struct IDWriteTextLayout;

namespace meowpuut::ui {

class PixelType {
public:
    // `fontDirectory` holds pixel_a.ttf and (optionally) pixel_b.otf. Null when DirectWrite or pixel_a.ttf is missing.
    static std::unique_ptr<PixelType> create(const std::wstring &fontDirectory);
    ~PixelType();

    // One line at `size` DIPs; the caller releases it. Null when it cannot be made.
    IDWriteTextLayout *layout(std::string_view utf8, float size, const std::wstring &locale);

private:
    PixelType();
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace meowpuut::ui
#endif
