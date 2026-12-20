#ifdef _WIN32
#include "CandidateWindow.h"

#include "Blur.h"
#include "PixelType.h"
#include "Scene.h"
#include "../PetLedger.h"
#include "RemoteOff.h"
#include "SkinPack.h"
#include "Voyage.h"

#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <windowsx.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <list>
#include <map>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

namespace meowpuut::ui {
namespace {

// Minimal COM pointer (no WRL, so MinGW and MSVC build alike).
template <class T>
class Com {
public:
    Com() = default;
    ~Com() { reset(); }
    Com(const Com &o) : p_(o.p_) { if (p_) p_->AddRef(); }
    Com &operator=(const Com &o) {
        if (this != &o) { reset(); p_ = o.p_; if (p_) p_->AddRef(); }
        return *this;
    }
    Com(Com &&o) noexcept : p_(o.p_) { o.p_ = nullptr; }
    Com &operator=(Com &&o) noexcept {
        if (this != &o) { reset(); p_ = o.p_; o.p_ = nullptr; }
        return *this;
    }
    T *get() const { return p_; }
    T *operator->() const { return p_; }
    explicit operator bool() const { return p_ != nullptr; }
    T **put() { reset(); return &p_; }           // for out parameters
    void attach(T *p) { reset(); p_ = p; }       // takes over one reference
    T *detach() { T *p = p_; p_ = nullptr; return p; }
    void reset() { if (p_) { p_->Release(); p_ = nullptr; } }

private:
    T *p_ = nullptr;
};

const wchar_t kClassName[] = L"MeowpuutCandidateWindow";
const UINT kRedrawMessage = WM_APP + 1;

std::wstring widen(std::string_view s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<std::size_t>(std::max(0, n)), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

// Plain constructors for the Direct2D structs, so the code does not depend on
// which d2d1helper.h conveniences a given SDK (MSVC or MinGW) ships.
D2D1_COLOR_F colorF(float r, float g, float b, float a) {
    D2D1_COLOR_F c;
    c.r = r; c.g = g; c.b = b; c.a = a;
    return c;
}
D2D1_POINT_2F pointF(float x, float y) {
    D2D1_POINT_2F p;
    p.x = x; p.y = y;
    return p;
}
D2D1_RECT_F rectF(float l, float t, float r, float b) {
    D2D1_RECT_F rc;
    rc.left = l; rc.top = t; rc.right = r; rc.bottom = b;
    return rc;
}
D2D1_COLOR_F d2d(const Color &c) { return colorF(c.r, c.g, c.b, c.a); }
D2D1_RECT_F d2d(const RectF &r) { return rectF(r.x, r.y, r.right(), r.bottom()); }
D2D1_POINT_2F d2d(PointF p) { return pointF(p.x, p.y); }
D2D1_MATRIX_3X2_F identity() {
    D2D1_MATRIX_3X2_F m;
    m._11 = 1; m._12 = 0; m._21 = 0; m._22 = 1; m._31 = 0; m._32 = 0;
    return m;
}
// Rotation by `degrees` (clockwise on screen) about (cx, cy).
D2D1_MATRIX_3X2_F rotation(float degrees, float cx, float cy) {
    const float a = degrees * 3.14159265f / 180.0f, c = std::cos(a), s = std::sin(a);
    D2D1_MATRIX_3X2_F m;
    m._11 = c; m._12 = s; m._21 = -s; m._22 = c;
    m._31 = cx - c * cx + s * cy;
    m._32 = cy - s * cx - c * cy;
    return m;
}
D2D1_MATRIX_3X2_F d2d(const Affine &a) {
    D2D1_MATRIX_3X2_F m;
    m._11 = a.a; m._12 = a.b; m._21 = a.c; m._22 = a.d; m._31 = a.e; m._32 = a.f;
    return m;
}
D2D1_PIXEL_FORMAT premultipliedBgra() {
    D2D1_PIXEL_FORMAT f;
    f.format = DXGI_FORMAT_B8G8R8A8_UNORM;
    f.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
    return f;
}
D2D1_BITMAP_PROPERTIES bitmapProperties() {
    D2D1_BITMAP_PROPERTIES p;
    p.pixelFormat = premultipliedBgra();
    p.dpiX = p.dpiY = 96.0f; // DrawBitmap scales to the destination rectangle
    return p;
}
D2D1_SIZE_U sizeU(UINT w, UINT h) {
    D2D1_SIZE_U s;
    s.width = w; s.height = h;
    return s;
}

template <class Fn>
Fn procAddress(HMODULE module, const char *name) {
    if (!module) return nullptr;
    return reinterpret_cast<Fn>(reinterpret_cast<void (*)()>(GetProcAddress(module, name)));
}

// Per-monitor DPI awareness (v2) for the duration of a call, so the window
// and every coordinate it handles are in physical pixels even inside a host
// process that is not DPI aware. Does nothing before Windows 10 1607.
class DpiScope {
public:
    DpiScope() {
        static const SetFn set = procAddress<SetFn>(GetModuleHandleW(L"user32.dll"), "SetThreadDpiAwarenessContext");
        set_ = set;
        if (set_) previous_ = set_(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4))); // PER_MONITOR_AWARE_V2
    }
    ~DpiScope() { if (set_ && previous_) set_(previous_); }
    DpiScope(const DpiScope &) = delete;
    DpiScope &operator=(const DpiScope &) = delete;

private:
    using SetFn = HANDLE(WINAPI *)(HANDLE);
    SetFn set_ = nullptr;
    HANDLE previous_ = nullptr;
};

float monitorScale(HMONITOR monitor) {
    using GetDpiFn = HRESULT(WINAPI *)(HMONITOR, int, UINT *, UINT *);
    static const GetDpiFn getDpi =
        procAddress<GetDpiFn>(LoadLibraryExW(L"shcore.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), "GetDpiForMonitor");
    UINT x = 96, y = 96;
    if (getDpi && SUCCEEDED(getDpi(monitor, 0 /* MDT_EFFECTIVE_DPI */, &x, &y)) && x > 0)
        return static_cast<float>(x) / 96.0f;
    int dpi = 96;
    if (HDC screen = GetDC(nullptr)) {
        dpi = GetDeviceCaps(screen, LOGPIXELSX);
        ReleaseDC(nullptr, screen);
    }
    return static_cast<float>(dpi > 0 ? dpi : 96) / 96.0f;
}

// The light-dismiss events Microsoft asks every IME window to raise ("IME requirements", IME
// candidate window interaction with light dismiss surfaces), with the arguments of Microsoft's
// SampleIME (CandidateWindow.cpp, _FireMessageToLightDismiss).
void imeEvent(DWORD event, HWND window) {
    if (window) NotifyWinEvent(event, window, OBJID_CLIENT, CHILDID_SELF);
}

// Borderless full-screen: the foreground window covers its whole monitor and has no title bar
// (a maximised ordinary window keeps its caption; the desktop is not a program). Coordinates are
// physical: callers run under DpiScope.
//
// Exclusive full-screen is not detected and cannot be helped: while a game owns the display
// through an exclusive-mode swap chain, the desktop compositor shows no other window, this one
// included. Only the game itself can show candidates there, through TSF's UI-less mode (the text
// service's ITfCandidateListUIElement). Otherwise the person still types, without seeing the list.
bool foregroundFillsMonitor() {
    HWND front = GetForegroundWindow();
    if (!front || front == GetShellWindow() || front == GetDesktopWindow()) return false;
    if ((GetWindowLongPtrW(front, GWL_STYLE) & WS_CAPTION) == WS_CAPTION) return false;
    wchar_t name[16] = {};
    if (GetClassNameW(front, name, 16) && (lstrcmpW(name, L"Progman") == 0 || lstrcmpW(name, L"WorkerW") == 0)) return false;
    RECT box{};
    MONITORINFO info{};
    info.cbSize = sizeof info;
    const HMONITOR monitor = MonitorFromWindow(front, MONITOR_DEFAULTTONULL);
    if (!monitor || !GetWindowRect(front, &box) || !GetMonitorInfoW(monitor, &info)) return false;
    return box.left <= info.rcMonitor.left && box.top <= info.rcMonitor.top && box.right >= info.rcMonitor.right &&
           box.bottom >= info.rcMonitor.bottom;
}

bool readDword(const wchar_t *path, const wchar_t *name, DWORD &out) {
    DWORD size = sizeof out;
    return RegGetValueW(HKEY_CURRENT_USER, path, name, RRF_RT_REG_DWORD, nullptr, &out, &size) == ERROR_SUCCESS;
}

Color sysColor(int index) {
    const COLORREF c = GetSysColor(index);
    return {static_cast<float>(GetRValue(c)) / 255.0f, static_cast<float>(GetGValue(c)) / 255.0f,
            static_cast<float>(GetBValue(c)) / 255.0f, 1};
}

// The folder of the module this code is linked into: the text service DLL,
// or the preview executable.
// Premultiplied, one over the other.
std::uint32_t over(std::uint32_t top, std::uint32_t under) {
    const std::uint32_t rest = 255 - (top >> 24);
    const auto part = [rest](std::uint32_t two) { // two channels at once, rounded
        const std::uint32_t v = two * rest + 0x00800080u;
        return ((v + ((v >> 8) & 0x00FF00FFu)) >> 8) & 0x00FF00FFu;
    };
    return top + part(under & 0x00FF00FFu) + (part((under >> 8) & 0x00FF00FFu) << 8);
}

std::wstring moduleDirectory() {
    static const int marker = 0; // any address inside this module
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&marker), &module))
        module = nullptr;
    std::wstring path(MAX_PATH, L'\0');
    for (;;) {
        const DWORD n = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
        if (n == 0) return L".";
        if (n < path.size()) { path.resize(n); break; }
        if (path.size() >= 32768) return L".";
        path.resize(path.size() * 2);
    }
    const auto slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"." : path.substr(0, slash);
}

// DirectWrite text. One single-line layout per (face, text) is kept with its
// width and baseline, so typing does not shape the same candidates again and
// again. The candidate lists measure with it too, so it may outlive the window.
class TextCache : public TextMeasurer {
public:
    struct Line {
        IDWriteTextLayout *layout = nullptr; // owned by the cache; valid until the next call
        float width = 0, baseline = 0;
    };

    TextCache(Com<IDWriteFactory> factory, std::unique_ptr<PixelType> pixel, std::wstring family, std::wstring locale)
        : factory_(std::move(factory)), pixel_(std::move(pixel)), family_(std::move(family)), locale_(std::move(locale)) {}

    float measure(std::string_view text, const TextFace &face) override { return line(text, face).width; }

    Line line(std::string_view text, const TextFace &face) {
        std::string key;
        key.reserve(text.size() + 16);
        key += face.pixel ? 'P' : face.strong ? 'S' : 'R';
        key += std::to_string(std::lround(face.size * 64));
        key += '|';
        key.append(text.data(), text.size());
        if (auto it = index_.find(key); it != index_.end()) {
            order_.splice(order_.begin(), order_, it->second);
            return view(*it->second);
        }
        Entry entry;
        entry.key = key;
        if (face.pixel && pixel_) entry.layout.attach(pixel_->layout(text, face.size, locale_));
        if (!entry.layout) {
            IDWriteTextFormat *textFormat = format(face.size, face.strong);
            if (!textFormat) return {};
            const auto wide = widen(text);
            if (FAILED(factory_->CreateTextLayout(wide.c_str(), static_cast<UINT32>(wide.size()), textFormat, 16384.0f,
                                                  512.0f, entry.layout.put())))
                return {};
        }
        DWRITE_TEXT_METRICS metrics{};
        if (SUCCEEDED(entry.layout->GetMetrics(&metrics))) entry.width = metrics.widthIncludingTrailingWhitespace;
        DWRITE_LINE_METRICS first{};
        UINT32 lines = 0;
        // E_NOT_SUFFICIENT_BUFFER cannot happen: the format never wraps.
        if (SUCCEEDED(entry.layout->GetLineMetrics(&first, 1, &lines)) && lines > 0) entry.baseline = first.baseline;
        else entry.baseline = face.size * 0.88f;
        order_.push_front(std::move(entry));
        index_[key] = order_.begin();
        if (order_.size() > kCapacity) {
            index_.erase(order_.back().key);
            order_.pop_back();
        }
        return view(order_.front());
    }

    void setFamily(std::wstring family, std::wstring locale) {
        if (family == family_ && locale == locale_) return;
        family_ = std::move(family);
        locale_ = std::move(locale);
        formats_.clear();
        index_.clear();
        order_.clear();
    }

    void trim(std::size_t keep) {
        while (order_.size() > keep) {
            index_.erase(order_.back().key);
            order_.pop_back();
        }
    }

private:
    static constexpr std::size_t kCapacity = 512;
    struct Entry {
        std::string key;
        Com<IDWriteTextLayout> layout;
        float width = 0, baseline = 0;
    };
    static Line view(const Entry &e) {
        Line l;
        l.layout = e.layout.get();
        l.width = e.width;
        l.baseline = e.baseline;
        return l;
    }
    IDWriteTextFormat *format(float size, bool strong) {
        const long key = std::lround(size * 64) * 2 + (strong ? 1 : 0);
        if (auto it = formats_.find(key); it != formats_.end()) return it->second.get();
        Com<IDWriteTextFormat> f;
        if (FAILED(factory_->CreateTextFormat(family_.c_str(), nullptr,
                                              strong ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                                              DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size,
                                              locale_.c_str(), f.put())))
            return nullptr;
        // Candidates stay on one line; the shared rules have shortened what did not fit.
        if (FAILED(f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP))) return nullptr;
        IDWriteTextFormat *raw = f.get();
        formats_[key] = std::move(f);
        return raw;
    }
    Com<IDWriteFactory> factory_;
    std::unique_ptr<PixelType> pixel_;
    std::wstring family_, locale_;
    std::map<long, Com<IDWriteTextFormat>> formats_;
    std::list<Entry> order_;
    std::unordered_map<std::string, std::list<Entry>::iterator> index_;
};

enum TimerId : UINT_PTR { kCatFrame = 1, kMotion, kPicture, kHint, kFlight, kSeated };

// The picture moves at this pace for this long after a key, then stands still.
constexpr UINT kPictureMs = 83;
constexpr ULONGLONG kPictureRun = 3000;
constexpr UINT kHintMs = 1000;
constexpr float kSeatedMs = 33; // between two pictures of a package's cats, at least
// 「回家」 is drawn this long at a time, and the keys waiting meanwhile go first.
constexpr double kFlightSliceMs = 4;
constexpr std::uint32_t kNight = 0xFF0E0F1Au;

float motionMs(ListChange change) {
    switch (change) {
    case ListChange::Open: return 120;
    case ListChange::Close:
    case ListChange::Select: return 80;
    case ListChange::Sift:
    case ListChange::ScrollDown:
    case ListChange::ScrollUp: return 90;
    case ListChange::None: break;
    }
    return 0;
}

// cubic-bezier(.2, .8, .2, 1), solved for x by halving.
float eased(float x) {
    const auto at = [](float a, float b, float u) { return 3 * (1 - u) * (1 - u) * u * a + 3 * (1 - u) * u * u * b + u * u * u; };
    float lo = 0, hi = 1;
    for (int i = 0; i < 12; ++i) {
        const float mid = (lo + hi) / 2;
        (at(0.2f, 0.2f, mid) < x ? lo : hi) = mid;
    }
    return at(0.8f, 1, (lo + hi) / 2);
}

// How long a cat's answer to a click lasts, in ms.
constexpr ULONGLONG kReactionMs = 600;

// Windows that share the class in this module. A DLL has to unregister its
// classes itself before it unloads. A text service can live on several UI
// threads of one process, hence the lock.
SRWLOCK g_classLock = SRWLOCK_INIT;
int g_classUsers = 0;


const wchar_t kSettings[] = L"Software\\Meowpuut";

void saveSetting(const wchar_t *name, DWORD type, const void *value, std::size_t size) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kSettings, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
    RegSetValueExW(key, name, 0, type, static_cast<const BYTE *>(value), static_cast<DWORD>(size));
    RegCloseKey(key);
}

std::vector<std::wstring> readStrings(const wchar_t *name) {
    DWORD size = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, kSettings, name, RRF_RT_REG_MULTI_SZ, nullptr, nullptr, &size) != ERROR_SUCCESS) return {};
    std::wstring all(size / sizeof(wchar_t), L'\0');
    if (RegGetValueW(HKEY_CURRENT_USER, kSettings, name, RRF_RT_REG_MULTI_SZ, nullptr, all.data(), &size) != ERROR_SUCCESS) return {};
    std::vector<std::wstring> strings;
    for (std::size_t at = 0, end; at < all.size() && (end = all.find(L'\0', at)) != std::wstring::npos && end > at; at = end + 1)
        strings.push_back(all.substr(at, end - at));
    return strings;
}

} // namespace

std::optional<FestivalToday> festivalToday() {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    std::int32_t year = 0;
    switch (mp_cand_festival(now.wYear, now.wMonth, now.wDay, &year)) {
    case 1: return FestivalToday{CandidateSkin::Christmas, L"christmas-" + std::to_wstring(year)};
    case 2: return FestivalToday{CandidateSkin::Home, L"home-" + std::to_wstring(year)};
    default: return std::nullopt;
    }
}

bool festivalWorn(const FestivalToday &festival) {
    const auto skipped = readStrings(L"FestivalsSkipped");
    return std::find(skipped.begin(), skipped.end(), festival.id) == skipped.end();
}

void wearFestival(const FestivalToday &festival, bool on) {
    auto ids = readStrings(L"FestivalsSkipped");
    ids.erase(std::remove(ids.begin(), ids.end(), festival.id), ids.end());
    if (!on) ids.push_back(festival.id);
    std::wstring all;
    for (const auto &id : ids) all.append(id).push_back(L'\0');
    all.push_back(L'\0');
    saveSetting(L"FestivalsSkipped", REG_MULTI_SZ, all.data(), all.size() * sizeof(wchar_t));
}

bool festivalOutfits() {
    DWORD value = 1;
    return !readDword(kSettings, L"FestivalOutfits", value) || value != 0;
}

void saveFestivalOutfits(bool on) {
    const DWORD value = on ? 1 : 0;
    saveSetting(L"FestivalOutfits", REG_DWORD, &value, sizeof value);
}

CandidateSkin storedCandidateSkin() {
    DWORD value = 0;
    return readDword(kSettings, L"CandidateSkin", value) && value <= static_cast<DWORD>(CandidateSkin::Pack) ? static_cast<CandidateSkin>(value) : CandidateSkin::Paper;
}

void saveCandidateSkin(CandidateSkin skin) {
    const DWORD value = static_cast<DWORD>(skin);
    saveSetting(L"CandidateSkin", REG_DWORD, &value, sizeof value);
}

void loadCandidateSettings(CandidateWindowOptions &o) {
    const auto read = [](const wchar_t *name, DWORD missing) {
        DWORD value = 0;
        return readDword(kSettings, name, value) ? value : missing;
    };
    const DWORD size = read(L"CandidateTextSize", static_cast<DWORD>(CandidateTextSize::Standard));
    o.textSize = size <= static_cast<DWORD>(CandidateTextSize::Large) ? static_cast<CandidateTextSize>(size) : CandidateTextSize::Standard;
    o.skin = storedCandidateSkin();
    wchar_t pack[68]{}; // a list of one id
    DWORD bytes = sizeof pack;
    o.pack.clear();
    if (RegGetValueW(HKEY_CURRENT_USER, kSettings, L"CandidatePack", RRF_RT_REG_MULTI_SZ, nullptr, pack, &bytes) == ERROR_SUCCESS) o.pack = std::filesystem::path(pack).u8string();
    if (const auto festival = festivalToday(); festival && festivalOutfits() && festivalWorn(*festival)) o.skin = festival->skin;
    const DWORD count = read(L"CandidateCount", 7);
    o.count = count == 5 || count == 9 ? count : 7;
    o.vertical = read(L"CandidateDirection", 0) == 1;
    o.pixel = read(L"CandidateFace", 0) == 1;
    std::vector<std::string> rules;
    for (const auto &rule : readStrings(L"RemoteOff")) rules.push_back(std::filesystem::path(rule).u8string());
    o.off = turnedOff(rules, MEOWPUUT_BUILD);
    o.picture = read(L"CandidatePicture", 1) != 0 && !(o.skin == CandidateSkin::Home && isOff(o.off, "home-scene"));
    o.modeHint = read(L"ModeHint", 1) != 0;
}

void saveCandidateTextSize(CandidateTextSize size) {
    const DWORD value = static_cast<DWORD>(size);
    saveSetting(L"CandidateTextSize", REG_DWORD, &value, sizeof value);
}

struct CandidateWindow::Impl {
    HINSTANCE instance = nullptr;
    HWND hwnd = nullptr;
    HWND owner = nullptr;       // top-level window on this thread that owns hwnd, or null
    int handling = 0;           // depth of handle(): hwnd is not replaced from inside its own messages
    bool compact = false;       // borderless full-screen in front: the plain single row
    CandidateWindowOptions options;
    CandidateWindowCallbacks callbacks;
    bool comInitialized = false;
    bool classRegistered = false;

    std::shared_ptr<CandidateList> list;
    std::uint64_t listRevision = 0, listActs = 0; // of the list when it was last laid out
    CandidateViewModel model;
    bool stale = true;          // lay the list out again although it did not change (scale, settings, display)
    bool hint = false;          // the window shows 中 or 英 instead of the list
    bool hintEnglish = false, hintZhuyin = false;
    ULONGLONG motionStart = 0;
    CandidateLayout layout;
    float scale = 1;
    RECT work{0, 0, 1920, 1080};
    RECT caret{0, 0, 0, 0};
    bool haveCaret = false;
    bool shown = false;
    bool dirty = false;         // the content changed since the last frame
    bool redrawPosted = false;  // kRedrawMessage is in the queue
    bool rendering = false;     // inside render(); guards against re-entry
    POINT position{0, 0};
    SIZE pixels{0, 0};
    SIZE presented{0, 0};       // the size last handed to the window

    bool systemDark = false, transparency = true, highContrast = false;

    // Device-independent.
    Com<ID2D1Factory> d2dFactory;
    Com<IDWriteFactory> dwrite;
    Com<IWICImagingFactory> wic;
    Com<ID2D1StrokeStyle> roundStroke;
    std::shared_ptr<TextCache> text;
    std::wstring assetDir;
    std::map<std::wstring, Com<IWICBitmap>> decoded; // a null entry is a file that failed once

    // The frame is drawn into a top-down DIB section and handed to the
    // layered window from there.
    HDC memDC = nullptr;
    HBITMAP dib = nullptr;
    HGDIOBJ oldBitmap = nullptr;
    UINT dibW = 0, dibH = 0;
    void *dibBits = nullptr;    // the DIB's pixels, top-down, dibW * 4 bytes a row

    // 字景's picture: rendered by the core, laid into the DIB over the finished frame.
    std::uint32_t place = 0;
    CandidateList::Act act = CandidateList::Act::Rest;
    ULONGLONG actAt = 0, typedAt = 0;
    bool pictureRunning = false;
    float walked = 0;           // points the cats have walked, while keys came in
    ULONGLONG walkedAt = 0;
    std::vector<std::uint32_t> picturePixels; // pictureW x pictureH, one per k device pixels
    int pictureW = 0, pictureH = 0;
    std::unique_ptr<Voyage> flight;           // 「回家」 only, while the window is up

    // A skin package and its cats, blended over the finished frame like the picture.
    std::unique_ptr<SkinPack> pack;
    std::filesystem::path packFile;
    std::optional<PackCats> catsNow;
    CandidateList::Act catAct = CandidateList::Act::Rest; // not told yet
    struct Box { int x0, y0, x1, y1; };
    Box catsAt{0, 0, 0, 0};
    std::vector<std::uint32_t> catsUnder;     // the frame at `catsAt`, without them

    // Device-dependent: dropped together when the target is lost.
    Com<ID2D1DCRenderTarget> rt;
    Com<ID2D1SolidColorBrush> brush;
    std::map<std::wstring, Com<ID2D1Bitmap>> sprites; // key: path|w|h|blur
    struct ShadowEntry {
        std::string key;
        Com<ID2D1Bitmap> bitmap;
        float width = 0, height = 0; // DIPs the bitmap covers
    };
    std::vector<ShadowEntry> shadows; // one per Shadow command of the scene
    enum class Open { Nothing, Layer, Box };
    std::vector<Open> clips;          // what each open clip or fade pushed
    D2D1_MATRIX_3X2_F base = identity(); // of an open PushFade
    std::vector<Com<ID2D1Layer>> layerPool; // reused across frames to avoid per-clip COM allocation
    std::size_t layerDepth = 0;

    std::optional<std::size_t> hovered;
    Hit pressed;
    bool trackingLeave = false;
    int wheel = 0;
    ULONGLONG petStart[2] = {0, 0}; // GetTickCount64 when each cat was last clicked; 0 when still
    int momoPets = 0;            // pets on 莫莫 in a row
    ULONGLONG lastMomoPet = 0;   // GetTickCount64 of the last one

    // --- setup --------------------------------------------------------------
    void create() {
        // S_FALSE (already initialised) also needs a matching CoUninitialize.
        // RPC_E_CHANGED_MODE means the thread already runs COM another way,
        // which is fine for the in-process objects used here.
        comInitialized = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
        if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), nullptr,
                                     reinterpret_cast<void **>(d2dFactory.put()))))
            d2dFactory.reset();
        if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                       reinterpret_cast<IUnknown **>(dwrite.put()))))
            dwrite.reset();
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, __uuidof(IWICImagingFactory),
                                    reinterpret_cast<void **>(wic.put()))))
            wic.reset();
        if (d2dFactory) {
            D2D1_STROKE_STYLE_PROPERTIES round;
            round.startCap = round.endCap = round.dashCap = D2D1_CAP_STYLE_ROUND;
            round.lineJoin = D2D1_LINE_JOIN_ROUND;
            round.miterLimit = 10.0f;
            round.dashStyle = D2D1_DASH_STYLE_SOLID;
            round.dashOffset = 0.0f;
            if (FAILED(d2dFactory->CreateStrokeStyle(&round, nullptr, 0, roundStroke.put()))) roundStroke.reset();
        }
        assetDir = options.assetDirectory.empty() ? moduleDirectory() + L"\\Assets" : options.assetDirectory;
        if (dwrite) text = std::make_shared<TextCache>(dwrite, PixelType::create(assetDir + L"\\fonts"), fontFamily(), locale());
        readSystemTheme();
        wearPack();

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof wc;
        wc.lpfnWndProc = &Impl::proc;
        wc.hInstance = instance;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kClassName;
        AcquireSRWLockExclusive(&g_classLock);
        if (RegisterClassExW(&wc) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
            classRegistered = true;
            ++g_classUsers;
        }
        ReleaseSRWLockExclusive(&g_classLock);
        makeWindow(nullptr);
        memDC = CreateCompatibleDC(nullptr);
    }

    // Top-level, topmost, never activated, no taskbar button; owned by `next` when given
    // (Microsoft, "IME requirements", Owned window; SampleIME passes the view's window to
    // CreateWindowEx the same way).
    bool makeWindow(HWND next) {
        if (!classRegistered) return false;
        if (next && !IsWindow(next)) next = nullptr;
        // Created under per-monitor v2, the window stays that way whatever the
        // host process is: its messages and coordinates are in physical pixels.
        // It is top-level (owned, not a child), so it may differ from its
        // owner's DPI awareness ("Mixed-Mode DPI Scaling and DPI-aware APIs").
        DpiScope dpi;
        CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kClassName, L"", WS_POPUP,
                        0, 0, 1, 1, next, nullptr, instance, this); // proc() stores hwnd
        owner = hwnd ? next : nullptr;
        return hwnd != nullptr;
    }

    void dropWindow() {
        if (!hwnd) return;
        if (GetCapture() == hwnd) ReleaseCapture();
        DestroyWindow(hwnd); // WM_NCDESTROY clears hwnd and shown and raises the hide event; timers die with the window
        hwnd = nullptr;
        owner = nullptr;
        hovered.reset();
        pressed = {};
        trackingLeave = false;
        wheel = 0;
        petStart[0] = petStart[1] = 0;
        pictureRunning = hint = false;
    }

    void setOwner(HWND window) {
        HWND root = window ? GetAncestor(window, GA_ROOT) : nullptr;
        // A cross-thread owner attaches the threads' input queues (Raymond Chen, "Is it legal to have
        // a cross-process parent/child or owner/owned window relationship?", The Old New Thing,
        // 2013-04-12): one hung thread would then stall the other.
        if (root && GetWindowThreadProcessId(root, nullptr) != GetCurrentThreadId()) root = nullptr;
        if (hwnd && root == owner) return;
        if (handling > 0 && hwnd) return; // replaced on a later call, outside this window's messages
        dropWindow();
        makeWindow(root);
    }

    void destroy() {
        dropWindow();
        hwnd = nullptr;
        if (classRegistered) {
            AcquireSRWLockExclusive(&g_classLock);
            if (--g_classUsers == 0) UnregisterClassW(kClassName, instance);
            ReleaseSRWLockExclusive(&g_classLock);
        }
        classRegistered = false;
        discardDevice();
        releaseDib();
        if (memDC) { DeleteDC(memDC); memDC = nullptr; }
        decoded.clear();
        text.reset();
        roundStroke.reset();
        wic.reset();
        dwrite.reset();
        d2dFactory.reset();
        if (comInitialized) CoUninitialize();
        comInitialized = false;
    }

    // Looks for the package of the settings again: a newer one may have come.
    void wearPack() {
        std::filesystem::path file;
        if (options.skin == CandidateSkin::Pack)
            file = SkinPack::newest({PetLedger::defaultDirectory() / L"Skins", std::filesystem::path(assetDir).parent_path() / L"Skins"}, options.pack, options.off);
        if (file != packFile) {
            pack = file.empty() ? nullptr : SkinPack::open(file);
            packFile = std::move(file);
            catsNow.reset();
        }
        if (options.skin == CandidateSkin::Pack && !pack) options.skin = CandidateSkin::Paper;
    }

    MPCandSkinLook packLook() const {
        SYSTEMTIME clock{};
        GetLocalTime(&clock);
        return SkinPack::look(dark(), scale, clock.wYear, clock.wMonth, clock.wDay, clock.wHour, clock.wMinute);
    }

    // The window itself may be gone with its owner; showNear() makes a new one.
    bool valid() const { return classRegistered && memDC && d2dFactory && wic && text; }

    std::wstring fontFamily() const { return options.simplified ? L"Microsoft YaHei UI" : L"Microsoft JhengHei UI"; }
    std::wstring locale() const { return options.simplified ? L"zh-CN" : L"zh-TW"; }

    void readSystemTheme() {
        const wchar_t *personalize = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
        DWORD value = 1;
        systemDark = readDword(personalize, L"AppsUseLightTheme", value) && value == 0;
        value = 1;
        transparency = !readDword(personalize, L"EnableTransparency", value) || value != 0;
        HIGHCONTRASTW hc{};
        hc.cbSize = sizeof hc;
        highContrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof hc, &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON);
    }

    bool dark() const {
        if (options.skin == CandidateSkin::Home) return true; // always by night
        switch (options.tone) {
        case ToneSetting::Light: return false;
        case ToneSetting::Dark: return true;
        case ToneSetting::System: break;
        }
        return systemDark;
    }

    Theme theme() const {
        const Appearance look = dark() ? Appearance::Dark : Appearance::Light;
        if (pack && !highContrast) return pack->theme(dark());
        if (options.skin != CandidateSkin::Glass)
            return makePaperTheme(look, options.skin == CandidateSkin::Christmas, highContrast, sysColor(COLOR_WINDOW),
                                  sysColor(COLOR_WINDOWTEXT), sysColor(COLOR_HIGHLIGHT), sysColor(COLOR_HIGHLIGHTTEXT), sysColor(COLOR_GRAYTEXT));
        return makeTheme(look, options.palette, transparency && !compact, highContrast, sysColor(COLOR_WINDOW),
                         sysColor(COLOR_WINDOWTEXT), sysColor(COLOR_HIGHLIGHT), sysColor(COLOR_HIGHLIGHTTEXT), sysColor(COLOR_GRAYTEXT));
    }

    // --- bitmaps ------------------------------------------------------------
    IWICBitmap *decode(const std::wstring &path) {
        if (auto it = decoded.find(path); it != decoded.end()) return it->second.get();
        Com<IWICBitmap> result;
        Com<IWICBitmapDecoder> decoder;
        Com<IWICBitmapFrameDecode> frame;
        Com<IWICFormatConverter> converter;
        if (SUCCEEDED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand,
                                                     decoder.put())) &&
            SUCCEEDED(decoder->GetFrame(0, frame.put())) && SUCCEEDED(wic->CreateFormatConverter(converter.put())) &&
            SUCCEEDED(converter->Initialize(frame.get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr,
                                            0.0, WICBitmapPaletteTypeCustom))) {
            // Decode once into memory; the file can change or vanish later.
            if (FAILED(wic->CreateBitmapFromSource(converter.get(), WICBitmapCacheOnLoad, result.put()))) result.reset();
        }
        IWICBitmap *raw = result.get();
        decoded[path] = std::move(result);
        return raw;
    }

    // The bitmap resampled to exactly w×h device pixels. With a blur it grows
    // by `pad` pixels on every side so the soft edge is not cut off. With a
    // tint only its shape is kept, in the tint's colour.
    ID2D1Bitmap *sprite(const std::wstring &path, UINT w, UINT h, float sigma, UINT pad, const Color &tint) {
        if (path.empty() || w == 0 || h == 0 || w > 4096 || h > 4096 || !rt) return nullptr;
        wchar_t suffix[96];
        std::swprintf(suffix, 96, L"|%ux%u|%d|%02x%02x%02x", w, h, static_cast<int>(std::lround(sigma * 10)),
                      static_cast<unsigned>(std::lround(tint.r * 255 * tint.a)), static_cast<unsigned>(std::lround(tint.g * 255 * tint.a)),
                      static_cast<unsigned>(std::lround(tint.b * 255 * tint.a)));
        const std::wstring key = path + suffix;
        if (auto it = sprites.find(key); it != sprites.end()) return it->second.get();
        Com<ID2D1Bitmap> bitmap;
        if (IWICBitmap *source = decode(path)) {
            Com<IWICBitmapScaler> scaler;
            if (SUCCEEDED(wic->CreateBitmapScaler(scaler.put())) &&
                (SUCCEEDED(scaler->Initialize(source, w, h, static_cast<WICBitmapInterpolationMode>(4))) || // HighQualityCubic
                 SUCCEEDED(scaler->Initialize(source, w, h, WICBitmapInterpolationModeFant)))) {
                const UINT fullW = w + 2 * pad, fullH = h + 2 * pad;
                std::vector<std::uint8_t> px(static_cast<std::size_t>(fullW) * fullH * 4, 0);
                // Straight into the middle of the padded buffer.
                const std::size_t first = (static_cast<std::size_t>(pad) * fullW + pad) * 4;
                if (SUCCEEDED(scaler->CopyPixels(nullptr, fullW * 4, static_cast<UINT>(px.size() - first), px.data() + first))) {
                    if (tint.a > 0)
                        for (std::size_t i = 0; i < px.size(); i += 4) {
                            const float a = px[i + 3];
                            px[i + 0] = static_cast<std::uint8_t>(std::lround(tint.b * a));
                            px[i + 1] = static_cast<std::uint8_t>(std::lround(tint.g * a));
                            px[i + 2] = static_cast<std::uint8_t>(std::lround(tint.r * a));
                        }
                    if (pad > 0) blurPremultiplied(px, static_cast<int>(fullW), static_cast<int>(fullH), sigma);
                    const auto props = bitmapProperties();
                    if (FAILED(rt->CreateBitmap(sizeU(fullW, fullH), px.data(), fullW * 4, &props, bitmap.put())))
                        bitmap.reset();
                }
            }
        }
        ID2D1Bitmap *raw = bitmap.get();
        sprites[key] = std::move(bitmap); // failures are kept too: a broken file is tried once per target
        return raw;
    }

    void drawSprite(const std::wstring &path, const RectF &box, float opacity, float blurDips, const Color &tint) {
        // Whole device pixels, so the art is resampled once and not again by DrawBitmap.
        const float x0 = std::round(box.x * scale), y0 = std::round(box.y * scale);
        const float x1 = std::round(box.right() * scale), y1 = std::round(box.bottom() * scale);
        if (x1 <= x0 || y1 <= y0) return;
        const float sigma = blurDips * scale;
        const UINT pad = sigma >= 0.5f ? static_cast<UINT>(std::ceil(sigma * 3)) : 0;
        if (ID2D1Bitmap *bitmap = sprite(path, static_cast<UINT>(x1 - x0), static_cast<UINT>(y1 - y0), sigma, pad, tint)) {
            const float p = static_cast<float>(pad);
            const auto dest = rectF((x0 - p) / scale, (y0 - p) / scale, (x1 + p) / scale, (y1 + p) / scale);
            rt->DrawBitmap(bitmap, &dest, opacity, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, nullptr);
        }
    }

    // In whole device pixels from the corner of its box, so nothing is resampled but the middle that stretches.
    void drawPlate(const DrawCommand &c, ID2D1Brush *fallback) {
        const PackPicture *p = pack ? pack->plate(c.plate, c.rect.width, c.rect.height, packLook()) : nullptr;
        if (!p) {
            if (!fallback) return;
            D2D1_ROUNDED_RECT rr;
            rr.rect = d2d(c.rect);
            rr.radiusX = rr.radiusY = c.radius;
            rt->FillRoundedRectangle(&rr, fallback);
            return;
        }
        Com<ID2D1Bitmap> &bitmap = sprites[L"plate|" + std::to_wstring(p->serial)];
        if (!bitmap) {
            const auto props = bitmapProperties();
            if (FAILED(rt->CreateBitmap(sizeU(p->width, p->height), p->pixels.data(), p->width * 4, &props, bitmap.put()))) return;
        }
        const RectF box = c.rect.inset(-SkinPack::kBleed, -SkinPack::kBleed);
        const float x = std::round(box.x * scale), y = std::round(box.y * scale);
        for (const PackSlice &s : slices(*p, std::round(box.right() * scale) - x, std::round(box.bottom() * scale) - y)) {
            const auto from = d2d(s.from), to = rectF((x + s.to.x) / scale, (y + s.to.y) / scale, (x + s.to.right()) / scale, (y + s.to.bottom()) / scale);
            rt->DrawBitmap(bitmap.get(), &to, 1, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR, &from);
        }
    }

    // --- target -------------------------------------------------------------
    void releaseDib() {
        if (dib) {
            if (memDC && oldBitmap) SelectObject(memDC, oldBitmap);
            DeleteObject(dib);
        }
        dib = nullptr;
        oldBitmap = nullptr;
        dibW = dibH = 0;
        dibBits = nullptr;
    }

    void discardDevice() {
        sprites.clear();
        shadows.clear();
        layerPool.clear();
        layerDepth = 0;
        brush.reset();
        rt.reset();
    }

    // The top-down 32-bit DIB the frame is handed to the layered window from, at least w x h.
    bool ensureDib(UINT w, UINT h) {
        if (w == 0 || h == 0 || w > 16384 || h > 16384) return false;
        if (!dib || w > dibW || h > dibH) {
            // Grow with some slack: the bar changes width on every keystroke.
            const UINT newW = std::max(w, dibW + dibW / 4), newH = std::max(h, dibH + dibH / 4);
            releaseDib();
            BITMAPINFO bmi{};
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = static_cast<LONG>(newW);
            bmi.bmiHeader.biHeight = -static_cast<LONG>(newH); // top-down
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;
            void *bits = nullptr;
            dib = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
            if (!dib) return false;
            oldBitmap = SelectObject(memDC, dib);
            dibW = newW;
            dibH = newH;
            dibBits = bits;
        }
        return true;
    }

    bool ensureTarget(UINT w, UINT h) {
        if (!ensureDib(w, h)) return false;
        if (!rt) {
            // Software on purpose: an input method lives inside every
            // application, and a Direct3D device in each of them costs far
            // more than rasterising one small bar on the CPU.
            D2D1_RENDER_TARGET_PROPERTIES props;
            props.type = D2D1_RENDER_TARGET_TYPE_SOFTWARE;
            props.pixelFormat = premultipliedBgra();
            props.dpiX = props.dpiY = 0.0f;
            props.usage = D2D1_RENDER_TARGET_USAGE_NONE;
            props.minLevel = D2D1_FEATURE_LEVEL_DEFAULT;
            if (FAILED(d2dFactory->CreateDCRenderTarget(&props, rt.put()))) {
                rt.reset();
                return false;
            }
            // ClearType needs an opaque background; this one is see-through.
            rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            const auto black = colorF(0, 0, 0, 1);
            if (FAILED(rt->CreateSolidColorBrush(&black, nullptr, brush.put()))) {
                discardDevice();
                return false;
            }
        }
        const RECT bind{0, 0, static_cast<LONG>(w), static_cast<LONG>(h)};
        if (FAILED(rt->BindDC(memDC, &bind))) {
            discardDevice();
            return false;
        }
        rt->SetDpi(96.0f * scale, 96.0f * scale);
        return true;
    }

    // --- replaying the scene -----------------------------------------------
    Com<ID2D1PathGeometry> outlineGeometry(const BezierPath &path) {
        Com<ID2D1PathGeometry> g;
        Com<ID2D1GeometrySink> sink;
        if (path.empty() || FAILED(d2dFactory->CreatePathGeometry(g.put())) || FAILED(g->Open(sink.put()))) return {};
        sink->SetFillMode(D2D1_FILL_MODE_WINDING);
        sink->BeginFigure(d2d(path.start), D2D1_FIGURE_BEGIN_FILLED);
        for (const auto &s : path.segments) {
            D2D1_BEZIER_SEGMENT segment;
            segment.point1 = d2d(s.c1);
            segment.point2 = d2d(s.c2);
            segment.point3 = d2d(s.end);
            sink->AddBezier(&segment);
        }
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        if (FAILED(sink->Close())) return {};
        return g;
    }

    Com<ID2D1PathGeometry> polyline(const std::vector<PointF> &points) {
        Com<ID2D1PathGeometry> g;
        Com<ID2D1GeometrySink> sink;
        if (points.size() < 2 || FAILED(d2dFactory->CreatePathGeometry(g.put())) || FAILED(g->Open(sink.put()))) return {};
        sink->BeginFigure(d2d(points[0]), D2D1_FIGURE_BEGIN_HOLLOW);
        for (std::size_t i = 1; i < points.size(); ++i) sink->AddLine(d2d(points[i]));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        if (FAILED(sink->Close())) return {};
        return g;
    }

    // The brush for a paint. Solid paints reuse the one solid brush; a
    // gradient is created into `hold`, which must outlive the draw call.
    ID2D1Brush *brushFor(const Paint &p, Com<ID2D1Brush> &hold) {
        if (p.kind == Paint::Kind::Solid || p.stops.empty()) {
            const auto color = d2d(p.kind == Paint::Kind::Solid ? p.color : Color{0, 0, 0, 0});
            brush->SetColor(&color);
            return brush.get();
        }
        std::vector<D2D1_GRADIENT_STOP> stops(p.stops.size());
        for (std::size_t i = 0; i < p.stops.size(); ++i) {
            stops[i].position = p.stops[i].offset;
            stops[i].color = d2d(p.stops[i].color);
        }
        Com<ID2D1GradientStopCollection> collection;
        if (FAILED(rt->CreateGradientStopCollection(stops.data(), static_cast<UINT32>(stops.size()), D2D1_GAMMA_2_2,
                                                    D2D1_EXTEND_MODE_CLAMP, collection.put())))
            return nullptr;
        if (p.kind == Paint::Kind::Linear) {
            D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES props;
            props.startPoint = d2d(p.from);
            props.endPoint = d2d(p.to);
            Com<ID2D1LinearGradientBrush> gradient;
            if (FAILED(rt->CreateLinearGradientBrush(&props, nullptr, collection.get(), gradient.put()))) return nullptr;
            hold.attach(gradient.detach());
        } else {
            D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES props;
            props.center = d2d(p.from);
            props.gradientOriginOffset = pointF(0, 0);
            props.radiusX = std::max(0.01f, p.to.x);
            props.radiusY = std::max(0.01f, p.to.y);
            Com<ID2D1RadialGradientBrush> gradient;
            if (FAILED(rt->CreateRadialGradientBrush(&props, nullptr, collection.get(), gradient.put()))) return nullptr;
            hold.attach(gradient.detach());
        }
        return hold.get();
    }

    // Drop shadow: the outline's coverage blurred on the CPU, tinted, and kept
    // until the outline or the scale changes.
    void drawShadow(const DrawCommand &c, const GlassOutline &outline, SizeF size, std::size_t slot) {
        const Color tint = c.paint.color;
        // A tight shadow needs the display's pixels; a wide one has no detail.
        const float perDip = c.blur < 2.5f ? std::min(scale, 2.0f) : 1.0f;
        char key[200];
        std::snprintf(key, sizeof key, "%d|%zu|%.2f,%.2f,%.2f,%.2f|%.2fx%.2f|%.2f|%.2f|%.3f,%.3f,%.3f,%.3f",
                      static_cast<int>(layout.shape), outline.polygon.size(), static_cast<double>(outline.bounds.x),
                      static_cast<double>(outline.bounds.y), static_cast<double>(outline.bounds.width),
                      static_cast<double>(outline.bounds.height), static_cast<double>(size.width),
                      static_cast<double>(size.height), static_cast<double>(c.blur), static_cast<double>(perDip),
                      static_cast<double>(tint.r), static_cast<double>(tint.g), static_cast<double>(tint.b),
                      static_cast<double>(tint.a));
        if (shadows.size() <= slot) shadows.resize(slot + 1);
        ShadowEntry &entry = shadows[slot];
        if (entry.key != key) {
            entry.key = key;
            entry.bitmap.reset();
            const AlphaMask mask = shadowMask(outline.polygon, size, perDip, c.blur);
            if (mask.width > 0 && mask.height > 0) {
                std::vector<std::uint8_t> px(mask.alpha.size() * 4);
                for (std::size_t i = 0; i < mask.alpha.size(); ++i) {
                    const float a = static_cast<float>(mask.alpha[i]) * tint.a; // 0…255, premultiplies the colour
                    px[i * 4 + 0] = static_cast<std::uint8_t>(std::lround(tint.b * a));
                    px[i * 4 + 1] = static_cast<std::uint8_t>(std::lround(tint.g * a));
                    px[i * 4 + 2] = static_cast<std::uint8_t>(std::lround(tint.r * a));
                    px[i * 4 + 3] = static_cast<std::uint8_t>(std::lround(a));
                }
                const auto props = bitmapProperties();
                const UINT w = static_cast<UINT>(mask.width), h = static_cast<UINT>(mask.height);
                if (FAILED(rt->CreateBitmap(sizeU(w, h), px.data(), w * 4, &props, entry.bitmap.put())))
                    entry.bitmap.reset();
                entry.width = static_cast<float>(mask.width) / perDip;
                entry.height = static_cast<float>(mask.height) / perDip;
            }
        }
        if (entry.bitmap) {
            const auto dest = rectF(0, c.offsetY, entry.width, c.offsetY + entry.height);
            rt->DrawBitmap(entry.bitmap.get(), &dest, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, nullptr);
        }
    }

    void drawText(const DrawCommand &c) {
        const TextCache::Line line = text->line(c.text, c.face);
        if (!line.layout) return;
        const float left = c.align == TextAlign::Trailing ? c.x - line.width : c.x;
        const auto color = d2d(c.paint.color);
        brush->SetColor(&color);
        const auto snap = [this](float v) { return std::round(v * scale) / scale; };
        if (c.face.pixel) rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_ALIASED);
        // 4 = D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT (emoji), which older SDK headers lack.
        rt->DrawTextLayout(pointF(snap(left), snap(c.baseline) - line.baseline), line.layout, brush.get(),
                           static_cast<D2D1_DRAW_TEXT_OPTIONS>(4));
        if (c.face.pixel) rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    }

    // A clip that cannot be made still counts, so its PopClip has a partner.
    void pushClip(ID2D1Geometry *g, const D2D1_MATRIX_3X2_F &transform, const D2D1_RECT_F &bounds) {
        pushLayer(g, transform, bounds, g ? 1.0f : 0.0f); // no clip available: draw nothing rather than spill
    }

    void pushLayer(ID2D1Geometry *g, const D2D1_MATRIX_3X2_F &transform, const D2D1_RECT_F &bounds, float opacity) {
        ID2D1Layer *layer = nullptr;
        if (layerDepth < layerPool.size()) {
            layer = layerPool[layerDepth].get();
        } else {
            Com<ID2D1Layer> created;
            if (SUCCEEDED(rt->CreateLayer(nullptr, created.put()))) {
                layer = created.get();
                layerPool.push_back(std::move(created));
            }
        }
        D2D1_LAYER_PARAMETERS params;
        params.contentBounds = bounds;
        params.geometricMask = g;
        params.maskAntialiasMode = D2D1_ANTIALIAS_MODE_PER_PRIMITIVE;
        params.maskTransform = transform;
        params.opacity = opacity;
        params.opacityBrush = nullptr;
        params.layerOptions = D2D1_LAYER_OPTIONS_NONE;
        if (layer) {
            rt->PushLayer(&params, layer);
            ++layerDepth;
        }
        clips.push_back(layer ? Open::Layer : Open::Nothing);
    }

    void popClip() {
        if (clips.empty()) return;
        if (clips.back() == Open::Box) rt->PopAxisAlignedClip();
        if (clips.back() == Open::Layer) {
            rt->PopLayer();
            if (layerDepth > 0) --layerDepth;
        }
        clips.pop_back();
    }

    void replay(const Scene &scene) {
        std::vector<Com<ID2D1PathGeometry>> outlines;
        outlines.reserve(scene.outlines.size());
        for (const auto &o : scene.outlines) outlines.push_back(outlineGeometry(o.path));
        const auto outline = [&](std::size_t index) -> ID2D1Geometry * {
            return index < outlines.size() ? outlines[index].get() : nullptr;
        };
        const auto sceneBounds = rectF(0, 0, scene.size.width, scene.size.height);
        std::size_t shadowSlot = 0;
        clips.clear();
        layerDepth = 0;
        using Kind = DrawCommand::Kind;
        for (const DrawCommand &c : scene.commands) {
            Com<ID2D1Brush> hold;
            switch (c.kind) {
            case Kind::Shadow:
                if (c.path < scene.outlines.size()) drawShadow(c, scene.outlines[c.path], scene.size, shadowSlot);
                ++shadowSlot;
                break;
            case Kind::FillPath:
                if (ID2D1Geometry *g = outline(c.path))
                    if (ID2D1Brush *b = brushFor(c.paint, hold)) rt->FillGeometry(g, b, nullptr);
                break;
            case Kind::StrokePath:
                if (ID2D1Geometry *g = outline(c.path))
                    if (ID2D1Brush *b = brushFor(c.paint, hold)) rt->DrawGeometry(g, b, c.width, nullptr);
                break;
            case Kind::PushClip:
                pushClip(outline(c.path), identity(), sceneBounds);
                break;
            case Kind::PushClipOut: {
                // The window's rectangle with the outline taken out.
                Com<ID2D1RectangleGeometry> all;
                Com<ID2D1GeometryGroup> outside;
                ID2D1Geometry *g = outline(c.path);
                const auto box = rectF(-40, -40, scene.size.width + 40, scene.size.height + 40);
                if (g && SUCCEEDED(d2dFactory->CreateRectangleGeometry(&box, all.put()))) {
                    ID2D1Geometry *parts[] = {all.get(), g};
                    if (FAILED(d2dFactory->CreateGeometryGroup(D2D1_FILL_MODE_ALTERNATE, parts, 2, outside.put()))) outside.reset();
                }
                pushClip(outside.get(), identity(), sceneBounds);
                break;
            }
            case Kind::PushClipOvals: {
                std::vector<Com<ID2D1EllipseGeometry>> ovals;
                std::vector<ID2D1Geometry *> parts;
                for (const RectF &o : c.ovals) {
                    D2D1_ELLIPSE e;
                    e.point = pointF(o.midX(), o.midY());
                    e.radiusX = o.width / 2;
                    e.radiusY = o.height / 2;
                    Com<ID2D1EllipseGeometry> g;
                    if (SUCCEEDED(d2dFactory->CreateEllipseGeometry(&e, g.put()))) {
                        parts.push_back(g.get());
                        ovals.push_back(std::move(g));
                    }
                }
                Com<ID2D1GeometryGroup> group;
                if (parts.empty() || FAILED(d2dFactory->CreateGeometryGroup(D2D1_FILL_MODE_WINDING, parts.data(),
                                                                            static_cast<UINT32>(parts.size()), group.put())))
                    group.reset();
                pushClip(group.get(), d2d(c.transform), sceneBounds);
                break;
            }
            case Kind::PushClipRect: {
                const auto box = d2d(c.rect);
                rt->PushAxisAlignedClip(&box, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                clips.push_back(Open::Box);
                break;
            }
            case Kind::PushFade:
                pushLayer(nullptr, identity(), sceneBounds, c.opacity);
                base = d2d(c.transform);
                rt->SetTransform(&base);
                break;
            case Kind::PopFade:
                popClip();
                base = identity();
                rt->SetTransform(&base);
                break;
            case Kind::PopClip:
                popClip();
                break;
            case Kind::Picture: // drawPicture(), after the frame
                break;
            case Kind::Plate:
                drawPlate(c, brushFor(c.paint, hold));
                break;
            case Kind::StrokeLine:
                if (auto g = polyline(c.points))
                    if (ID2D1Brush *b = brushFor(c.paint, hold)) rt->DrawGeometry(g.get(), b, c.width, roundStroke.get());
                break;
            case Kind::FillRoundRect:
                if (ID2D1Brush *b = brushFor(c.paint, hold)) {
                    D2D1_ROUNDED_RECT rr;
                    rr.rect = d2d(c.rect);
                    rr.radiusX = rr.radiusY = c.radius;
                    rt->FillRoundedRectangle(&rr, b);
                }
                break;
            case Kind::FillEllipse:
                if (ID2D1Brush *b = brushFor(c.paint, hold)) {
                    D2D1_ELLIPSE e;
                    e.point = pointF(c.rect.midX(), c.rect.midY());
                    e.radiusX = c.rect.width / 2;
                    e.radiusY = c.rect.height / 2;
                    if (c.rotation != 0) {
                        auto turned = rotation(c.rotation, e.point.x, e.point.y);
                        turned._31 += base._31; // a fade only moves
                        turned._32 += base._32;
                        rt->SetTransform(&turned);
                    }
                    rt->FillEllipse(&e, b);
                    if (c.rotation != 0) rt->SetTransform(&base);
                }
                break;
            case Kind::Image: {
                const auto moved = d2d(c.transform);
                if (!c.transform.identity()) rt->SetTransform(&moved);
                drawSprite(assetDir + L"\\" + widen(spriteFile(c.sprite)), c.rect, c.opacity, c.blur, c.tint);
                if (!c.transform.identity()) rt->SetTransform(&base);
                break;
            }
            case Kind::Text:
                drawText(c);
                break;
            }
        }
        // EndDraw fails on an open layer; close whatever a malformed scene left.
        while (!clips.empty()) popClip();
    }

    // --- layout, placement, presentation -----------------------------------
    // Brings the model up to the list, and starts the transition its change calls for.
    void layoutList() {
        const bool fresh = list->revision() != listRevision;
        if (fresh || stale) {
            const bool pixel = glyph(options.skin);
            const bool decorations = options.skin == CandidateSkin::Glass && !highContrast && !compact;
            CandidateFrame frame;
            frame.skin = options.skin;
            frame.size = options.textSize;
            frame.vertical = options.vertical;
            frame.decorations = decorations;
            frame.plain = compact;
            frame.workWidth = static_cast<float>(work.right - work.left) / scale;
            model.type = CandidateType::of(pixel, pixel && options.pixel, options.textSize, scale);
            list->configure(candidateOptions(frame), model.type, text);
            const ListLayout was = model.list;
            model.list = list->layout();
            listRevision = list->revision();
            stale = false;
            model.size = options.textSize;
            model.skin = options.skin;
            model.scenery = options.picture && !highContrast && !compact;
            model.simplified = list->simplified();
            model.decorations = decorations; // none in the plain row, so nothing to pet or animate
            model.motion = {};
            if (shown && fresh && model.list.change != ListChange::None && !compact && animationsOn()) {
                model.motion.change = model.list.change;
                model.motion.height = layout.ground.height;
                if (const ListCell *cell = layout.list.selected()) model.motion.mark = cell->frame;
                motionStart = GetTickCount64();
                SetTimer(hwnd, kMotion, 15, nullptr);
            }
            if (fresh) {
                typedAt = GetTickCount64();
                if (list->acts() != listActs) {
                    listActs = list->acts();
                    act = list->act();
                    actAt = typedAt;
                    if (flight) flight->react(act);
                    if (act != CandidateList::Act::Rest) catAct = act;
                }
            }
        }
        model.shape = options.shape;
        model.hovered = hovered;
        if (pressed.kind == HitKind::Candidate) model.pressed = pressed.index;
        else model.pressed.reset();
        const ULONGLONG now = GetTickCount64();
        if (model.motion.change != ListChange::None) {
            const float t = static_cast<float>(now - motionStart) / motionMs(model.motion.change);
            if (t >= 1) {
                model.motion = {};
                KillTimer(hwnd, kMotion);
            } else {
                model.motion.t = eased(t);
            }
        }
        for (int cat = 0; cat < 2; ++cat)
            model.reactions[cat] = petStart[cat] != 0
                ? catReaction(static_cast<Cat>(cat), static_cast<float>(now - petStart[cat]) / kReactionMs) : CatReaction{};
    }

    // --- the picture of 字景 and 「回家」 ----------------------------------------------------------------------------------
    // Whole device pixels a point, so its pixels stay square.
    int pictureScale() const { return std::max(1, static_cast<int>(std::lround(scale))); }

    // Inside the paper's frame, without the rule at its foot.
    Box pictureBox() const {
        RectF r = *layout.picture;
        r.height -= 1;
        const auto px = [this](float v) { return static_cast<int>(std::lround(v * scale)); };
        return {px(r.x), px(r.y), px(r.right()), px(r.bottom())};
    }

    // Its pixels: the width in whole steps, so that it is not another place at every key. Both ends are behind the frame.
    SIZE pictureSize(const Box &box) const {
        const int k = pictureScale(), step = static_cast<int>(kLandStep);
        return {((box.x1 - box.x0 + k - 1) / k + step - 1) / step * step, (box.y1 - box.y0 + k - 1) / k};
    }

    void renderPicture() {
        if (!layout.picture) return;
        const SIZE size = pictureSize(pictureBox());
        const int w = size.cx, h = size.cy;
        if (w <= 0 || h <= 0) return;
        if (options.skin == CandidateSkin::Home) return renderFlight(w, h);
        flight.reset();
        pictureW = w;
        pictureH = h;
        picturePixels.resize(static_cast<std::size_t>(w) * static_cast<std::size_t>(h));
        const ULONGLONG now = GetTickCount64();
        if (now - actAt > (act == CandidateList::Act::Key ? 450u : 700u)) act = CandidateList::Act::Rest;
        const bool still = !animationsOn();
        if (act == CandidateList::Act::Key && !still) walked += static_cast<float>(std::min<ULONGLONG>(now - walkedAt, 100)) * 0.024f;
        walkedAt = now;
        SYSTEMTIME clock{};
        GetLocalTime(&clock);
        MPCandPicture scene{};
        scene.place = place;
        scene.dark = dark() ? 1 : 0;
        scene.hour = static_cast<float>(clock.wHour) + static_cast<float>(clock.wMinute) / 60.0f;
        scene.time = still ? 0.0f : static_cast<float>(now % 3600000) / 1000.0f;
        scene.act = still ? 0u : static_cast<std::uint32_t>(act);
        scene.age = static_cast<float>(now - actAt) / 1000.0f;
        scene.walked = walked;
        mp_cand_picture(&scene, static_cast<std::uint32_t>(w), static_cast<std::uint32_t>(h), picturePixels.data());
    }

    // Starts the flight's next picture; it arrives in onFlightTimer. Until the first one there is the night.
    void renderFlight(int w, int h) {
        if (!flight || flight->width() != w || flight->height() != h) {
            flight = std::make_unique<Voyage>(w, h);
            if (picturePixels.empty() || pictureW != w || pictureH != h)
                picturePixels.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), kNight);
            pictureW = w;
            pictureH = h;
        }
        if (flight->under()) return;
        SYSTEMTIME clock{};
        GetLocalTime(&clock);
        MPVoyageMoment moment{};
        moment.year = clock.wYear;
        moment.month = clock.wMonth;
        moment.day = clock.wDay;
        moment.second = clock.wHour * 3600.0 + clock.wMinute * 60.0; // without animations it is the minute
        if (animationsOn()) moment.second += clock.wSecond + clock.wMilliseconds / 1000.0;
        flight->begin(moment);
        SetTimer(hwnd, kFlight, USER_TIMER_MINIMUM, nullptr);
    }

    void onFlightTimer() {
        if (!shown || hint || !flight || !layout.picture || !flight->under()) {
            KillTimer(hwnd, kFlight);
            return;
        }
        if (!flight->draw(kFlightSliceMs)) return;
        KillTimer(hwnd, kFlight);
        picturePixels = flight->picture();
        if (dirty || rendering) return; // the next frame takes it along
        drawPicture();
        present();
    }

    // Lays the picture into the finished frame, inside the frame's stepped corners and, while the paper
    // unrolls, inside what shows of it.
    void drawPicture() {
        if (!layout.picture || !dibBits || picturePixels.empty()) return;
        GdiFlush();
        const Box box = pictureBox();
        const int k = pictureScale(), aside = (pictureW - (box.x1 - box.x0 + k - 1) / k) / 2;
        const float l = layout.ground.x + 1, t = layout.ground.y + 1, r = layout.ground.right() - 1, b = layout.ground.bottom() - 1;
        const float hidden = model.motion.change == ListChange::Open
            ? std::max(0.0f, layout.ground.height - model.motion.height) * (1 - model.motion.t) : 0;
        const float from = model.motion.above ? hidden : 0, to = model.motion.above ? layout.size.height : layout.size.height - hidden;
        auto *bits = static_cast<std::uint32_t *>(dibBits);
        for (int y = std::max(0, box.y0); y < std::min(box.y1, static_cast<int>(pixels.cy)); ++y) {
            const float cy = (static_cast<float>(y) + 0.5f) / scale;
            if (cy < from || cy > to) continue;
            const float edge = std::min(cy - t, b - cy);
            const float cut = edge < 2 ? 4.0f : edge < 4 ? 2.0f : 0.0f;
            const int row = std::min((y - box.y0) / k, pictureH - 1);
            for (int x = std::max(0, box.x0); x < std::min(box.x1, static_cast<int>(pixels.cx)); ++x) {
                const float cx = (static_cast<float>(x) + 0.5f) / scale;
                if (cx < l + cut || cx > r - cut) continue;
                const int column = std::clamp((x - box.x0) / k + aside, 0, pictureW - 1);
                bits[static_cast<std::size_t>(y) * dibW + static_cast<std::size_t>(x)] =
                    picturePixels[static_cast<std::size_t>(row) * static_cast<std::size_t>(pictureW) + static_cast<std::size_t>(column)] | 0xFF000000u;
            }
        }
    }

    // The frame goes out with the last picture; the next tick brings it up to the key.
    void placePicture() {
        if (!layout.picture) return;
        const SIZE size = pictureSize(pictureBox());
        if (picturePixels.empty() || (options.skin == CandidateSkin::Home && !flight) || pictureW != size.cx || pictureH != size.cy) renderPicture();
        drawPicture();
        if (!pictureRunning && animationsOn() && GetTickCount64() - typedAt < kPictureRun)
            pictureRunning = SetTimer(hwnd, kPicture, kPictureMs, nullptr) != 0;
    }

    void onPictureTimer() {
        if (!shown || hint || !layout.picture) {
            KillTimer(hwnd, kPicture);
            pictureRunning = false;
            return;
        }
        if (GetTickCount64() - typedAt > kPictureRun) {
            KillTimer(hwnd, kPicture);
            pictureRunning = false;
            act = CandidateList::Act::Rest;
        }
        if (dirty || rendering) return; // the next frame follows at once
        renderPicture();
        if (flight) return; // it follows when it is drawn
        drawPicture();
        present();
    }

    // --- the cats of a skin package ------------------------------------------------------------------------------------
    std::uint32_t *dibRow(int y) { return static_cast<std::uint32_t *>(dibBits) + static_cast<std::size_t>(y) * dibW; }

    // Over the finished frame; what was under them is kept, so the next picture needs no new frame.
    void drawCats() {
        catsUnder.clear();
        if (!catsNow || !dibBits) return;
        GdiFlush();
        const PackPicture &p = catsNow->picture;
        const int x = static_cast<int>(std::lround((layout.ground.right() + catsNow->frame.x) * scale));
        const int y = static_cast<int>(std::lround((layout.ground.y + catsNow->frame.y) * scale));
        const Box at{std::max(x, 0), std::max(y, 0), std::min(x + static_cast<int>(p.width), static_cast<int>(pixels.cx)),
                     std::min(y + static_cast<int>(p.height), static_cast<int>(pixels.cy))};
        if (at.x0 >= at.x1 || at.y0 >= at.y1) return;
        catsAt = at;
        for (int row = at.y0; row < at.y1; ++row) {
            std::uint32_t *to = dibRow(row);
            catsUnder.insert(catsUnder.end(), to + at.x0, to + at.x1);
            const std::uint32_t *from = p.pixels.data() + static_cast<std::size_t>(row - y) * p.width;
            for (int column = at.x0; column < at.x1; ++column) to[column] = over(from[column - x], to[column]);
        }
    }

    void takeCatsOff() {
        if (catsUnder.empty() || !dibBits) return;
        GdiFlush();
        auto from = catsUnder.begin();
        for (int row = catsAt.y0; row < catsAt.y1; ++row, from += catsAt.x1 - catsAt.x0)
            std::copy(from, from + (catsAt.x1 - catsAt.x0), dibRow(row) + catsAt.x0);
        catsUnder.clear();
    }

    // The words go out with this key; the cats follow when they have not been drawn yet or were told something.
    void placeCats() {
        if (!pack || highContrast || compact || !options.picture) {
            catsNow.reset();
            catsUnder.clear();
            KillTimer(hwnd, kSeated);
            return;
        }
        if (!catsNow || catAct != CandidateList::Act::Rest) SetTimer(hwnd, kSeated, USER_TIMER_MINIMUM, nullptr);
        drawCats();
    }

    void onSeatedTimer() {
        if (dirty || rendering) return; // after the frame that follows at once
        KillTimer(hwnd, kSeated);
        if (!shown || hint || !pack) return;
        takeCatsOff();
        catsNow = pack->cats(catAct, packRow(options.textSize), packLook(), static_cast<double>(GetTickCount64()));
        catAct = CandidateList::Act::Rest;
        drawCats();
        present();
        if (catsNow && catsNow->wait >= 0 && animationsOn())
            SetTimer(hwnd, kSeated, static_cast<UINT>(std::max(catsNow->wait, kSeatedMs)), nullptr);
    }

    // Draws the current content and hands it to the window. False when
    // nothing new reached the screen.
    bool render() {
        dirty = false;
        if (!valid() || !hwnd || !(hint || list)) return false;
        if (rendering) {
            // Reached from a message sent while this frame is being presented.
            dirty = true;
            return false;
        }
        rendering = true;
        const bool ok = renderFrame();
        rendering = false;
        if (dirty && shown) requestRedraw();
        return ok;
    }

    bool renderFrame() {
        DpiScope dpi;
        Scene scene;
        if (hint) {
            scene = hintScene();
        } else {
            layoutList();
            layout = layoutCandidates(model);
            scene = buildScene(layout, model, theme());
        }
        pixels.cx = static_cast<LONG>(std::ceil(layout.size.width * scale));
        pixels.cy = static_cast<LONG>(std::ceil(layout.size.height * scale));
        if (pixels.cx <= 0 || pixels.cy <= 0) return false;
        const POINT before = position;
        if (haveCaret) {
            const PixelPoint at = placeNearCaret(layout, scale, {caret.left, caret.top, caret.right, caret.bottom},
                                                 {work.left, work.top, work.right, work.bottom});
            position.x = at.x;
            position.y = at.y;
        }
        if (!hint && model.motion.change == ListChange::Open) {
            const bool above = position.y + static_cast<LONG>(layout.content.y * scale) < caret.top;
            if (above != model.motion.above) {
                model.motion.above = above;
                scene = buildScene(layout, model, theme());
            }
        }
        bool drawn = false;
        for (int attempt = 0; attempt < 2 && !drawn; ++attempt) {
            if (!ensureTarget(static_cast<UINT>(pixels.cx), static_cast<UINT>(pixels.cy))) return false;
            rt->BeginDraw();
            base = identity();
            rt->SetTransform(&base);
            const auto clear = colorF(0, 0, 0, 0);
            rt->Clear(&clear);
            replay(scene);
            const HRESULT hr = rt->EndDraw();
            if (hr == static_cast<HRESULT>(D2DERR_RECREATE_TARGET)) {
                discardDevice(); // bitmaps and brushes belong to the lost target
                continue;
            }
            if (FAILED(hr)) return false;
            drawn = true;
        }
        if (!drawn) return false;
        catsUnder.clear();
        if (!hint) {
            placePicture();
            placeCats();
        }
        return commit(before, pixels);
    }

    Scene hintScene() {
        const CandidateType type = CandidateType::of(true, false, CandidateTextSize::Standard, scale);
        const TextFace small{13, false, false};
        const std::string big = hintEnglish ? "\xE8\x8B\xB1" : "\xE4\xB8\xAD"; // 英, 中
        const std::string way = hintEnglish ? "" : hintZhuyin ? "\xE6\xB3\xA8\xE9\x9F\xB3" : "\xE6\x8B\xBC\xE9\x9F\xB3"; // 注音, 拼音
        const ModeHint note{big, way, type.strong, small, std::ceil(text->measure(big, type.strong)),
                            way.empty() ? 0.0f : std::ceil(text->measure(way, small))};
        Scene scene = buildModeHint(note, makePaperTheme(dark() ? Appearance::Dark : Appearance::Light, false, highContrast,
                                                         sysColor(COLOR_WINDOW), sysColor(COLOR_WINDOWTEXT), sysColor(COLOR_HIGHLIGHT),
                                                         sysColor(COLOR_HIGHLIGHTTEXT), sysColor(COLOR_GRAYTEXT)));
        layout = {};
        layout.size = scene.size;
        layout.ground = layout.content = {kPaperMargin.left, kPaperMargin.top, scene.size.width - kPaperMargin.left - kPaperMargin.right,
                                          scene.size.height - kPaperMargin.top - kPaperMargin.bottom};
        layout.anchorX = layout.ground.x;
        return scene;
    }

    bool present() {
        POINT source{0, 0};
        BLENDFUNCTION blend;
        blend.BlendOp = AC_SRC_OVER;
        blend.BlendFlags = 0;
        blend.SourceConstantAlpha = 255;
        blend.AlphaFormat = AC_SRC_ALPHA;
        return UpdateLayeredWindow(hwnd, nullptr, &position, &pixels, memDC, &source, 0, &blend, ULW_ALPHA) != FALSE;
    }

    // The DIB holds premultiplied BGRA, which is what ULW_ALPHA expects. Hands it to the window at `position`
    // and tells the light-dismiss surfaces when the window moved or changed size.
    bool commit(const POINT &before, SIZE size) {
        if (!present()) return false;
        if (shown && (before.x != position.x || before.y != position.y || presented.cx != size.cx ||
                      presented.cy != size.cy))
            imeEvent(EVENT_OBJECT_IME_CHANGE, hwnd);
        presented = size;
        return true;
    }

    // One redraw on the next trip through the message loop, however many
    // changes arrive before it.
    void requestRedraw() {
        dirty = true;
        if (!shown || redrawPosted || !hwnd) return;
        redrawPosted = PostMessageW(hwnd, kRedrawMessage, 0, 0) != FALSE;
    }

    void showNear(const RECT &where) {
        if (!valid() || !list) return;
        if (list->empty()) {
            hide();
            return;
        }
        if (hint) {
            hint = false;
            stale = dirty = true;
            KillTimer(hwnd, kHint);
        }
        show(where);
    }

    void show(const RECT &where) {
        DpiScope dpi;
        // Gone with its owner (owned windows are destroyed with it): a new one, owned by the same
        // window if that still exists.
        if (!hwnd && !makeWindow(owner)) return;
        caret = where;
        haveCaret = true;
        const bool filled = !hint && foregroundFillsMonitor();
        if (filled != compact) stale = dirty = true;
        compact = filled;
        const HMONITOR monitor = MonitorFromRect(&where, MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{};
        info.cbSize = sizeof info;
        const LONG prevWorkWidth = work.right - work.left;
        if (GetMonitorInfoW(monitor, &info)) work = info.rcWork;
        const bool workWidthChanged = (work.right - work.left) != prevWorkWidth;
        const float next = monitorScale(monitor);
        const bool scaleChanged = std::fabs(next - scale) > 0.001f;
        if (scaleChanged) {
            scale = next;
            sprites.clear(); // sized in device pixels
            shadows.clear();
        }
        stale = stale || scaleChanged || workWidthChanged;
        // Fast path: when only the caret moved (e.g. TSF OnLayoutChange or post-edit
        // caret callback) and the rendered pixels are still current, move the layered
        // window directly without re-running layout or software Direct2D rasterisation.
        if (shown && !dirty && !scaleChanged && !workWidthChanged && pixels.cx > 0 && pixels.cy > 0) {
            const PixelPoint at = placeNearCaret(layout, scale, {caret.left, caret.top, caret.right, caret.bottom},
                                                 {work.left, work.top, work.right, work.bottom});
            if (at.x != position.x || at.y != position.y) {
                position.x = at.x;
                position.y = at.y;
                UpdateLayeredWindow(hwnd, nullptr, &position, nullptr, nullptr, nullptr, 0, nullptr, 0);
            }
            return;
        }
        if (!render() || shown) return;
        shown = true;
        // Shows and raises the window without taking the focus.
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        imeEvent(EVENT_OBJECT_IME_SHOW, hwnd);
    }

    void hide() {
        if (!shown) return;
        shown = false;
        dirty = false;
        hint = false;
        stale = true;
        model.motion = {};
        hovered.reset();
        pressed = {};
        wheel = 0;
        if (hwnd) {
            if (GetCapture() == hwnd) ReleaseCapture();
            stopTimers();
            ShowWindow(hwnd, SW_HIDE);
            imeEvent(EVENT_OBJECT_IME_HIDE, hwnd);
        }
        // Trim per-frame caches when idle so background host processes stay lean.
        flight.reset();
        catsNow.reset();
        shadows.clear();
        decoded.clear();
        if (sprites.size() > 16) sprites.clear();
        if (dibW * dibH > 640u * 320u) releaseDib();
        if (text) text->trim(64);
    }

    // --- cats ---------------------------------------------------------------
    // A click on a cat plays its answer (catReaction), redrawn on a frame timer
    // that runs only while the window is on screen. With the system's
    // animations off the cat stays still.
    void stopTimers() {
        if (hwnd) // never KillTimer(nullptr, …): that is the host's thread timer
            for (const UINT_PTR id : {kCatFrame, kMotion, kPicture, kHint, kFlight, kSeated}) KillTimer(hwnd, id);
        pictureRunning = false;
        petStart[0] = petStart[1] = 0;
    }

    void onTimer(UINT_PTR id) {
        if (id == kMotion) { requestRedraw(); return; }
        if (id == kPicture) { onPictureTimer(); return; }
        if (id == kFlight) { onFlightTimer(); return; }
        if (id == kSeated) { onSeatedTimer(); return; }
        if (id == kHint) { hide(); return; }
        if (id != kCatFrame) return;
        const ULONGLONG now = GetTickCount64();
        bool moving = false;
        for (ULONGLONG &start : petStart) {
            if (start != 0 && now - start >= kReactionMs) start = 0;
            moving = moving || start != 0;
        }
        if (!moving || !shown) KillTimer(hwnd, kCatFrame);
        requestRedraw();
    }

    static bool animationsOn() {
        BOOL on = TRUE;
        return !SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0) || on;
    }

    // Returns true on the fifth pet in a row on 莫莫; a gap of more than 1.6 s
    // starts the count again.
    bool pet(bool mimimo) {
        if (animationsOn()) {
            petStart[mimimo ? 0 : 1] = GetTickCount64();
            SetTimer(hwnd, kCatFrame, 16, nullptr);
        }
        bool fifth = false;
        if (!mimimo) {
            const ULONGLONG now = GetTickCount64();
            momoPets = now - lastMomoPet > 1600 ? 1 : momoPets + 1;
            lastMomoPet = now;
            if (momoPets >= 5) {
                momoPets = 0;
                fifth = true;
            }
        }
        requestRedraw();
        return fifth;
    }

    // The pointer changed the list. The callback may update, move or hide the window.
    void listChanged() {
        requestRedraw();
        if (callbacks.changed) callbacks.changed();
    }

    void showModeHint(bool english, bool zhuyin, const RECT &where) {
        if (!valid() || !options.modeHint || (shown && !hint)) return;
        hint = dirty = true;
        hintEnglish = english;
        hintZhuyin = zhuyin;
        show(where);
        if (shown) SetTimer(hwnd, kHint, kHintMs, nullptr);
        else hint = false;
    }

    // --- input --------------------------------------------------------------
    PointF clientDips(LPARAM lp) const {
        return {static_cast<float>(GET_X_LPARAM(lp)) / scale, static_cast<float>(GET_Y_LPARAM(lp)) / scale};
    }

    PointF screenDips(LPARAM lp) const {
        POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(hwnd, &p);
        return {static_cast<float>(p.x) / scale, static_cast<float>(p.y) / scale};
    }

    void settingsChanged() {
        readSystemTheme();
        stale = true;
        if (shown && highContrast) stopTimers();
        requestRedraw();
    }

    LRESULT handle(UINT msg, WPARAM wp, LPARAM lp) {
        switch (msg) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE; // a click on a candidate never takes the focus from the text field
        case WM_POINTERACTIVATE:
            return PA_NOACTIVATE; // nor a touch or a pen (SampleIME answers the same)
        case WM_NCHITTEST:
            // The shadow around the window lets clicks through to the window below.
            return !hint && coversPoint(layout, screenDips(lp)) ? HTCLIENT : HTTRANSPARENT;
        case WM_MOUSEMOVE: {
            const Hit hit = hitTest(layout, clientDips(lp));
            std::optional<std::size_t> next;
            if (hit.kind == HitKind::Candidate) next = hit.index;
            if (next != hovered) {
                hovered = next;
                requestRedraw();
            }
            if (!trackingLeave) {
                TRACKMOUSEEVENT tme{};
                tme.cbSize = sizeof tme;
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hwnd;
                trackingLeave = TrackMouseEvent(&tme) != FALSE;
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            trackingLeave = false;
            if (hovered) {
                hovered.reset();
                requestRedraw();
            }
            return 0;
        case WM_LBUTTONDOWN:
            pressed = hitTest(layout, clientDips(lp));
            SetCapture(hwnd);
            if (pressed.kind == HitKind::Candidate) requestRedraw();
            return 0;
        case WM_LBUTTONUP: {
            const Hit down = pressed;
            pressed = {};
            if (GetCapture() == hwnd) ReleaseCapture();
            if (down.kind == HitKind::Candidate) requestRedraw();
            const Hit hit = hitTest(layout, clientDips(lp));
            if (down.kind == HitKind::None || hit.kind != down.kind || hit.index != down.index) return 0;
            // A callback may update, move or hide the window; nothing below touches state.
            switch (hit.kind) {
            case HitKind::Candidate: if (callbacks.choose) callbacks.choose(hit.index); break;
            case HitKind::Arrow: list->open(!list->isOpen()); listChanged(); break;
            case HitKind::Tab: list->sift(layout.list.tabs[hit.index]); listChanged(); break;
            case HitKind::Mimimo: pet(true); break;
            case HitKind::Momo: if (pet(false) && callbacks.toggleScript) callbacks.toggleScript(); break;
            case HitKind::None: break;
            }
            return 0;
        }
        case WM_CAPTURECHANGED:
            if (pressed.kind != HitKind::None) {
                pressed = {};
                requestRedraw();
            }
            return 0;
        case WM_MOUSEWHEEL: {
            // One row a notch; precision wheels add up to a notch first.
            wheel += GET_WHEEL_DELTA_WPARAM(wp);
            const int rows = wheel / WHEEL_DELTA;
            wheel -= rows * WHEEL_DELTA;
            if (rows != 0 && shown && layout.list.track) {
                list->scroll(-rows);
                listChanged();
            }
            return 0;
        }
        case WM_SETCURSOR: {
            if (LOWORD(lp) != HTCLIENT) return DefWindowProcW(hwnd, msg, wp, lp);
            POINT p{0, 0};
            Hit hit;
            if (GetCursorPos(&p) && ScreenToClient(hwnd, &p))
                hit = hitTest(layout, clientDips(MAKELPARAM(static_cast<WORD>(static_cast<short>(p.x)), static_cast<WORD>(static_cast<short>(p.y)))));
            SetCursor(LoadCursorW(nullptr, hit.kind != HitKind::None ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        case WM_TIMER:
            onTimer(wp);
            return 0;
        case WM_SETTINGCHANGE:
            settingsChanged();
            // The taskbar moved or resized: place the window again.
            if (wp == SPI_SETWORKAREA && shown && haveCaret && !rendering && !hint) showNear(RECT(caret));
            return 0;
        case WM_THEMECHANGED:
        case WM_SYSCOLORCHANGE:
            settingsChanged();
            return 0;
        case WM_DISPLAYCHANGE:
        case WM_DPICHANGED:
            // The scale and the work area are read again from the caret's
            // monitor. While a frame is being presented that has just happened.
            if (shown && haveCaret && !rendering && !hint) showNear(RECT(caret));
            return 0;
        case WM_ERASEBKGND:
            return 1;
        default:
            if (msg == kRedrawMessage) {
                redrawPosted = false;
                if (dirty && shown) render();
                return 0;
            }
            return DefWindowProcW(hwnd, msg, wp, lp);
        }
    }

    static LRESULT CALLBACK proc(HWND window, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_NCCREATE) {
            auto *created = static_cast<Impl *>(reinterpret_cast<CREATESTRUCTW *>(lp)->lpCreateParams);
            created->hwnd = window;
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(created));
            return DefWindowProcW(window, msg, wp, lp);
        }
        auto *impl = reinterpret_cast<Impl *>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (!impl) return DefWindowProcW(window, msg, wp, lp);
        if (msg == WM_NCDESTROY) {
            // Also reached when something else destroys the window: its owner going away, or the
            // thread ending. showNear() makes a new one.
            if (impl->shown) imeEvent(EVENT_OBJECT_IME_HIDE, window);
            SetWindowLongPtrW(window, GWLP_USERDATA, 0);
            impl->hwnd = nullptr;
            impl->owner = nullptr;
            impl->shown = false;
            impl->redrawPosted = false;
            return DefWindowProcW(window, msg, wp, lp);
        }
        ++impl->handling;
        const LRESULT result = impl->handle(msg, wp, lp);
        --impl->handling;
        return result;
    }
};

CandidateWindow::CandidateWindow(HINSTANCE instance, CandidateWindowOptions options, CandidateWindowCallbacks callbacks)
    : impl_(std::make_unique<Impl>()) {
    impl_->instance = instance;
    impl_->options = std::move(options);
    impl_->callbacks = std::move(callbacks);
    impl_->create();
}

CandidateWindow::~CandidateWindow() { impl_->destroy(); }

bool CandidateWindow::valid() const { return impl_->valid(); }

void CandidateWindow::update(std::shared_ptr<CandidateList> list, unsigned seated) {
    Impl &m = *impl_;
    const bool other = list != m.list;
    if (!other && m.shown && !m.hint && list->revision() == m.listRevision && seated == m.model.seated) return;
    if (other) {
        m.list = std::move(list);
        m.stale = true;
        m.listActs = 0;
    }
    m.model.seated = seated;
    m.hovered.reset();
    m.pressed = {};
    if (m.hint) return; // showNear() puts the candidates in its place
    if (m.shown) m.requestRedraw();
}

void CandidateWindow::setOwner(HWND window) { impl_->setOwner(window); }

void CandidateWindow::showNear(const RECT &caret) { impl_->showNear(caret); }

void CandidateWindow::hide() { impl_->hide(); }

bool CandidateWindow::visible() const { return impl_->shown && !impl_->hint; }

void CandidateWindow::showModeHint(bool english, bool zhuyin, const RECT &caret) { impl_->showModeHint(english, zhuyin, caret); }

void CandidateWindow::setOptions(const CandidateWindowOptions &options) {
    const bool assets = options.assetDirectory != impl_->options.assetDirectory;
    impl_->options = options;
    if (impl_->text) impl_->text->setFamily(impl_->fontFamily(), impl_->locale());
    impl_->stale = true;
    if (assets) {
        impl_->assetDir = options.assetDirectory.empty() ? moduleDirectory() + L"\\Assets" : options.assetDirectory;
        impl_->decoded.clear();
        impl_->sprites.clear();
    }
    impl_->wearPack();
    if (impl_->shown) impl_->requestRedraw();
}

const CandidateWindowOptions &CandidateWindow::options() const { return impl_->options; }

void CandidateWindow::setJourney(std::int64_t committedCharacters) { impl_->place = mp_cand_place(committedCharacters); }

void CandidateWindow::refreshSystemTheme() { impl_->settingsChanged(); }

HWND CandidateWindow::hwnd() const { return impl_->hwnd; }

} // namespace meowpuut::ui
#endif
