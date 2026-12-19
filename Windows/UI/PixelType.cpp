#ifdef _WIN32
#include "PixelType.h"

#include <dwrite.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>
#include <vector>

namespace meowpuut::ui {
namespace {

template <class T>
class Ptr {
public:
    Ptr() = default;
    ~Ptr() { reset(); }
    Ptr(const Ptr &) = delete;
    Ptr &operator=(const Ptr &) = delete;
    Ptr(Ptr &&o) noexcept : p_(o.p_) { o.p_ = nullptr; }
    Ptr &operator=(Ptr &&o) noexcept {
        if (this != &o) { reset(); p_ = o.p_; o.p_ = nullptr; }
        return *this;
    }
    T *get() const { return p_; }
    T *operator->() const { return p_; }
    explicit operator bool() const { return p_ != nullptr; }
    T **put() { reset(); return &p_; }
    void reset() { if (p_) { p_->Release(); p_ = nullptr; } }

private:
    T *p_ = nullptr;
};

std::wstring widen(std::string_view s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<std::size_t>(std::max(0, n)), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

const wchar_t kFamilyA[] = L"Meowpuut Pixel A";
const wchar_t kFamilyB[] = L"Meowpuut Pixel B";

// The files of the private collection, handed to DirectWrite as the collection key (paths joined by '|').
class FileEnumerator final : public IDWriteFontFileEnumerator {
public:
    FileEnumerator(IDWriteFactory *factory, std::vector<std::wstring> paths) : factory_(factory), paths_(std::move(paths)) {}
    ~FileEnumerator() { if (current_) current_->Release(); }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **object) override {
        if (!object) return E_POINTER;
        if (iid == __uuidof(IUnknown) || iid == __uuidof(IDWriteFontFileEnumerator)) {
            *object = static_cast<IDWriteFontFileEnumerator *>(this);
            AddRef();
            return S_OK;
        }
        *object = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(InterlockedIncrement(&refs_)); }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG n = static_cast<ULONG>(InterlockedDecrement(&refs_));
        if (n == 0) delete this;
        return n;
    }
    HRESULT STDMETHODCALLTYPE MoveNext(BOOL *has) override {
        if (!has) return E_POINTER;
        *has = FALSE;
        if (current_) { current_->Release(); current_ = nullptr; }
        while (++index_ < paths_.size()) {
            if (SUCCEEDED(factory_->CreateFontFileReference(paths_[index_].c_str(), nullptr, &current_)) && current_) {
                *has = TRUE;
                break;
            }
            current_ = nullptr;
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCurrentFontFile(IDWriteFontFile **file) override {
        if (!file) return E_POINTER;
        *file = current_;
        if (current_) current_->AddRef();
        return current_ ? S_OK : E_FAIL;
    }

private:
    LONG refs_ = 1;
    IDWriteFactory *factory_;
    std::vector<std::wstring> paths_;
    std::size_t index_ = static_cast<std::size_t>(-1);
    IDWriteFontFile *current_ = nullptr;
};

class CollectionLoader final : public IDWriteFontCollectionLoader {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **object) override {
        if (!object) return E_POINTER;
        if (iid == __uuidof(IUnknown) || iid == __uuidof(IDWriteFontCollectionLoader)) {
            *object = static_cast<IDWriteFontCollectionLoader *>(this);
            AddRef();
            return S_OK;
        }
        *object = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(InterlockedIncrement(&refs_)); }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG n = static_cast<ULONG>(InterlockedDecrement(&refs_));
        if (n == 0) delete this;
        return n;
    }
    HRESULT STDMETHODCALLTYPE CreateEnumeratorFromKey(IDWriteFactory *factory, const void *key, UINT32 size,
                                                      IDWriteFontFileEnumerator **out) override {
        if (!factory || !key || !out) return E_POINTER;
        const std::wstring all(static_cast<const wchar_t *>(key), size / sizeof(wchar_t));
        std::vector<std::wstring> paths;
        std::size_t from = 0;
        while (from <= all.size()) {
            const std::size_t bar = all.find(L'|', from);
            const std::wstring one = all.substr(from, bar == std::wstring::npos ? std::wstring::npos : bar - from);
            if (!one.empty()) paths.push_back(one);
            if (bar == std::wstring::npos) break;
            from = bar + 1;
        }
        *out = new FileEnumerator(factory, std::move(paths));
        return S_OK;
    }

private:
    LONG refs_ = 1;
};

} // namespace

struct PixelType::Impl {
    Ptr<IDWriteFactory> factory;
    Ptr<IDWriteFontCollection> collection;
    Ptr<IDWriteFontFace> faceA, faceB;
    CollectionLoader *loader = nullptr;
    std::map<std::pair<long, std::wstring>, Ptr<IDWriteTextFormat>> formats; // by size and locale

    ~Impl() {
        formats.clear();
        faceA.reset();
        faceB.reset();
        collection.reset();
        if (loader) {
            if (factory) factory->UnregisterFontCollectionLoader(loader);
            loader->Release();
        }
    }

    static bool faceOf(IDWriteFontCollection *c, const wchar_t *family, IDWriteFontFace **out) {
        UINT32 index = 0;
        BOOL exists = FALSE;
        if (FAILED(c->FindFamilyName(family, &index, &exists)) || !exists) return false;
        Ptr<IDWriteFontFamily> fam;
        Ptr<IDWriteFont> font;
        return SUCCEEDED(c->GetFontFamily(index, fam.put())) &&
               SUCCEEDED(fam->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, font.put())) &&
               SUCCEEDED(font->CreateFontFace(out));
    }

    bool has(IDWriteFontFace *face, UINT32 cp) const {
        if (!face) return false;
        UINT16 g = 0;
        return SUCCEEDED(face->GetGlyphIndices(&cp, 1, &g)) && g != 0;
    }

    IDWriteTextFormat *format(float size, const std::wstring &locale) {
        const auto key = std::pair(std::lround(size * 64), locale);
        auto it = formats.find(key);
        if (it != formats.end()) return it->second.get();
        Ptr<IDWriteTextFormat> f;
        if (FAILED(factory->CreateTextFormat(kFamilyA, collection.get(), DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                             DWRITE_FONT_STRETCH_NORMAL, size, locale.c_str(), f.put())))
            return nullptr;
        f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        IDWriteTextFormat *raw = f.get();
        formats.emplace(key, std::move(f));
        return raw;
    }

    // One line, each code point in the first of Cubic 11 and Fusion Pixel that has it (else the system's fallback).
    bool layout(std::string_view utf8, float size, const std::wstring &locale, IDWriteTextLayout **out) {
        IDWriteTextFormat *f = format(size, locale);
        if (!f) return false;
        const std::wstring w = widen(utf8);
        if (w.empty()) return false;
        if (FAILED(factory->CreateTextLayout(w.c_str(), static_cast<UINT32>(w.size()), f, 16384.0f, 512.0f, out)))
            return false;
        if (faceB) {
            for (UINT32 i = 0; i < w.size();) {
                UINT32 cp = w[i], len = 1;
                if (cp >= 0xD800 && cp < 0xDC00 && i + 1 < w.size() && w[i + 1] >= 0xDC00 && w[i + 1] < 0xE000) {
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (static_cast<UINT32>(w[i + 1]) - 0xDC00);
                    len = 2;
                }
                if (!has(faceA.get(), cp) && has(faceB.get(), cp)) {
                    DWRITE_TEXT_RANGE r;
                    r.startPosition = i;
                    r.length = len;
                    (*out)->SetFontCollection(collection.get(), r);
                    (*out)->SetFontFamilyName(kFamilyB, r);
                }
                i += len;
            }
        }
        return true;
    }
};

PixelType::PixelType() : impl_(std::make_unique<Impl>()) {}
PixelType::~PixelType() = default;

std::unique_ptr<PixelType> PixelType::create(const std::wstring &fontDirectory) {
    std::unique_ptr<PixelType> self(new PixelType());
    Impl &m = *self->impl_;
    // Isolated: the collection loader is this factory's alone, whatever else the host program does with DirectWrite.
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_ISOLATED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown **>(m.factory.put()))))
        return nullptr;
    const std::wstring a = fontDirectory + L"\\pixel_a.ttf", b = fontDirectory + L"\\pixel_b.otf";
    if (GetFileAttributesW(a.c_str()) == INVALID_FILE_ATTRIBUTES) return nullptr;
    std::wstring key = a;
    if (GetFileAttributesW(b.c_str()) != INVALID_FILE_ATTRIBUTES) key += L"|" + b;
    m.loader = new CollectionLoader();
    if (FAILED(m.factory->RegisterFontCollectionLoader(m.loader))) {
        m.loader->Release();
        m.loader = nullptr;
        return nullptr;
    }
    if (FAILED(m.factory->CreateCustomFontCollection(m.loader, key.c_str(), static_cast<UINT32>(key.size() * sizeof(wchar_t)), m.collection.put())))
        return nullptr;
    if (!Impl::faceOf(m.collection.get(), kFamilyA, m.faceA.put())) return nullptr;
    Impl::faceOf(m.collection.get(), kFamilyB, m.faceB.put()); // optional
    return self;
}

IDWriteTextLayout *PixelType::layout(std::string_view utf8, float size, const std::wstring &locale) {
    IDWriteTextLayout *out = nullptr;
    return impl_->layout(utf8, size, locale, &out) ? out : nullptr;
}

} // namespace meowpuut::ui
#endif
