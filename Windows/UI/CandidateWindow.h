#pragma once
// Win32 candidate window: a layered, non-activating popup drawn with
// Direct2D, DirectWrite and WIC. It replays the Scene built from
// CandidateLayout, the same list the SVG snapshots and the unit tests use.
//
// Microsoft's IME requirements for it ("IME requirements", UI design guidelines):
// a top-level popup owned by the window being typed in (setOwner), topmost,
// never activated (WS_EX_NOACTIVATE, MA_NOACTIVATE, PA_NOACTIVATE), no taskbar
// button (WS_EX_TOOLWINDOW), and EVENT_OBJECT_IME_SHOW / _HIDE / _CHANGE raised
// with NotifyWinEvent when it appears, disappears, moves or changes size.
//
// Threading: create, use and destroy the window on one thread that runs a
// message loop (the TSF UI thread in a text service, the main thread in the
// preview app).
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "../CandidateList.h"
#include "CandidateLayout.h"
#include "Theme.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace meowpuut::ui {

enum class ToneSetting { System, Light, Dark };

struct CandidateWindowOptions {
    GlassShape shape = GlassShape::Capsule;
    Palette palette = Palette::Rose;
    ToneSetting tone = ToneSetting::System;
    CandidateTextSize textSize = CandidateTextSize::Standard;
    CandidateSkin skin = CandidateSkin::Paper;
    std::string pack;             // the id of CandidateSkin::Pack; the window is 字景 when its package is missing or refused
    std::vector<std::string> off; // the features turned off from afar (RemoteOff.h)
    unsigned count = 7;           // candidates in the closed row: 5, 7 or 9
    bool vertical = false;        // the closed row runs down
    bool pixel = false;           // 字景's candidates in 俐方體
    bool picture = true;          // over the words: 字景's place, the flight, the cats of 聖誕 or a package
    bool modeHint = true;         // 中 or 英 by the caret when they change places
    bool simplified = false;      // picks Microsoft YaHei UI and zh-CN shaping
    std::wstring assetDirectory;  // empty: "Assets" next to this module
};

// The settings the companion and the taskbar menu write (docs/SETTINGS.md): HKCU\\Software\\Meowpuut. The text
// service reads them when a composition starts, so a change shows at the next one, and a festival's skin goes on and
// comes off between two words (docs/FESTIVALS.md), not under the person's eyes. The rest of `options` is kept.
void loadCandidateSettings(CandidateWindowOptions &options);
void saveCandidateTextSize(CandidateTextSize size);
CandidateSkin storedCandidateSkin(); // the person's own, under any festival's
void saveCandidateSkin(CandidateSkin skin); // not a package

// The festival of the device's own date, for the taskbar menu.
struct FestivalToday {
    CandidateSkin skin;
    std::wstring id; // what FestivalsSkipped keeps when the person would rather not wear it this time
};
std::optional<FestivalToday> festivalToday();
bool festivalWorn(const FestivalToday &festival); // not skipped
void wearFestival(const FestivalToday &festival, bool on);
bool festivalOutfits(); // 節日自動換裝
void saveFestivalOutfits(bool on);

// Called from the window's message handler, on the window's thread.
struct CandidateWindowCallbacks {
    std::function<void(std::size_t item)> choose;  // a candidate of the list was clicked
    std::function<void()> changed;                 // the pointer opened, closed, sifted or scrolled the list
    std::function<void()> toggleScript;            // 莫莫 was petted five times: switch Traditional/Simplified
};

class CandidateWindow {
public:
    // `instance` is the module that owns the window class: the DLL's handle in
    // a text service. The class is unregistered when the last window of this
    // module is destroyed, so destroy every window before the DLL unloads.
    CandidateWindow(HINSTANCE instance, CandidateWindowOptions options, CandidateWindowCallbacks callbacks);
    ~CandidateWindow();
    CandidateWindow(const CandidateWindow &) = delete;
    CandidateWindow &operator=(const CandidateWindow &) = delete;

    // False when Direct2D, DirectWrite, WIC or the window class could not be
    // set up; every other call is then a no-op.
    bool valid() const;

    // The window the candidates belong to: ITfContextView::GetWnd, or
    // GetFocus when the view has none (Microsoft, "IME requirements", Owned
    // window). Its top-level ancestor owns the popup. Ownership cannot be
    // transferred after creation ("Window Features", Owned Windows), so a new
    // owner replaces the popup; the next showNear() shows it again. A window of
    // another thread, or none, leaves the popup unowned: a cross-thread owner
    // would attach the two threads' input queues. Inside one of the popup's own
    // callbacks the change waits for the next call.
    void setOwner(HWND window);

    // The list to show, and the cats on the glass (CandidateViewModel::seated). Call it after every change of
    // the list. A visible window redraws once, on the next trip through the message loop or on the next
    // showNear(), whichever comes first.
    void update(std::shared_ptr<CandidateList> list, unsigned seated = 3);
    // Draws and places the window under the caret, above it when there is no
    // room below, inside the monitor work area. `caret` is in physical screen
    // pixels (per-monitor DPI). An empty list hides the window.
    // While the foreground window fills its monitor without a frame (a
    // borderless full-screen game or video), the window is one plain row:
    // no panel, no cats, no picture, opaque, nothing animated.
    void showNear(const RECT &caret);
    void hide();
    bool visible() const;
    // 中 or 英 in a small frame by the caret for a second; nothing while the candidates are up.
    void showModeHint(bool english, bool zhuyin, const RECT &caret);

    void setOptions(const CandidateWindowOptions &options);
    // The characters the ledger has committed (PetLedger::committedGraphemes): how far the journey has gone and so
    // which place 字景 shows. Read it when a composition starts, not on a key.
    void setJourney(std::int64_t committedCharacters);
    const CandidateWindowOptions &options() const;
    // Re-reads light/dark, transparency and high contrast.
    // The window does this itself on WM_SETTINGCHANGE; call it when the host
    // swallows broadcasts.
    void refreshSystemTheme();

    HWND hwnd() const; // null after its owner was destroyed, until the next showNear()

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace meowpuut::ui
#endif
