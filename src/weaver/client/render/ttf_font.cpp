#include "client/render/ttf_font.hpp"
#include "client/render/assets.hpp"
#include "util/logger/loggerUtil.hpp"

#include "imgui_internal.h"

#include <Windows.h>
#include <dwrite_3.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#pragma comment(lib, "dwrite.lib")

namespace weaver::ttf {
namespace {

constexpr const char* kFallbackFace = "segoeui";
constexpr float kContrast = 0.25f;
constexpr float kGlowGain = 1.8f;
constexpr int kMinPx = 6;
constexpr int kMaxPx = 192;
constexpr size_t kMaxRequests = 24;
constexpr ULONGLONG kRequestTtlMs = 60000;

constexpr uint32_t kRanges[][2] = {
    { 0x0020, 0x007E }, { 0x00A0, 0x017F }, { 0x0400, 0x045F }, { 0x0490, 0x0491 },
    { 0x2010, 0x2027 }, { 0x2030, 0x203A }, { 0x20AC, 0x20AC }, { 0x2116, 0x2116 },
    { 0x2122, 0x2122 }, { 0x2190, 0x2193 }, { 0x2212, 0x2212 }, { 0x2219, 0x2219 },
    { 0x25CF, 0x25CF }, { 0xE000, 0xF8FF },
};
const ImWchar kNoGlyphs[] = { 0x0001, 0x0001, 0 };

template <class T>
void releaseCom(T*& p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}

struct Face {
    std::string name;
    std::string file;
    bool bold = false;
    float em_scale = 1.0f;
    IDWriteFontFace* face = nullptr;
    IDWriteFontFace* fallback = nullptr;
    std::vector<uint32_t> cps;
    std::vector<UINT16> ids;
    std::vector<uint8_t> alt;

    IDWriteFontFace* owner(size_t i) const { return alt[i] ? fallback : face; }
};

struct Glyph {
    uint32_t cp = 0;
    int x = 0, y = 0, w = 0, h = 0;
    float adv = 0.0f;
    std::vector<uint8_t> alpha;
};

struct Raster {
    int face = -1;
    int px = 0;
    float glow = 0.0f;
    int ascent = 0;
    int descent = 0;
    std::vector<Glyph> glyphs;
};

struct Live {
    ImFont* font = nullptr;
    int raster = -1;
    std::vector<int> rects;
};

struct Request {
    int face = -1;
    int px = 0;
    float glow = 0.0f;
    ULONGLONG used = 0;
};

IDWriteFactory5* g_factory = nullptr;
IDWriteInMemoryFontFileLoader* g_loader = nullptr;
bool g_factoryFailed = false;
std::vector<Face> g_faces;
std::vector<std::unique_ptr<Raster>> g_rasters;
std::vector<Live> g_live;
std::vector<Request> g_requests;
bool g_dirty = false;

float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

int clampPx(float px) {
    if (!(px == px)) return kMinPx;
    return std::clamp((int)std::lround(px), kMinPx, kMaxPx);
}

bool factory() {
    if (g_factory) return true;
    if (g_factoryFailed) return false;
    g_factoryFailed = true;
    IDWriteFactory5* f = nullptr;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_ISOLATED, __uuidof(IDWriteFactory5),
                                   reinterpret_cast<IUnknown**>(&f))) ||
        !f) {
        LOG_ERR("ttf: DirectWrite 5 недоступен");
        return false;
    }
    IDWriteInMemoryFontFileLoader* loader = nullptr;
    if (FAILED(f->CreateInMemoryFontFileLoader(&loader)) || !loader ||
        FAILED(f->RegisterFontFileLoader(loader))) {
        releaseCom(loader);
        releaseCom(f);
        LOG_ERR("ttf: не удалось создать загрузчик шрифтов из памяти");
        return false;
    }
    g_factory = f;
    g_loader = loader;
    g_factoryFailed = false;
    return true;
}

std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)std::max(n, 0), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

std::string narrow(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s((size_t)std::max(n, 0), '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

bool isFile(const std::wstring& p) {
    const DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring locateAsset(const std::string& name) {
    const std::wstring base = widen(name);
    for (const wchar_t* ext : { L".ttf", L".otf" }) {
        const std::wstring p = assets::find(L"fonts\\ttf\\" + base + ext);
        if (!p.empty() && isFile(p)) return p;
    }
    return {};
}

std::wstring locate(const std::string& name) {
    std::wstring asset = locateAsset(name);
    if (!asset.empty()) return asset;
    const std::wstring base = widen(name);
    wchar_t win[MAX_PATH] = {};
    if (GetWindowsDirectoryW(win, MAX_PATH)) {
        for (const wchar_t* ext : { L".ttf", L".otf" }) {
            const std::wstring p = std::wstring(win) + L"\\Fonts\\" + base + ext;
            if (isFile(p)) return p;
        }
    }
    return {};
}

IDWriteFontFace* openMemory(const void* data, size_t bytes, bool bold) {
    if (!factory() || !data || !bytes || bytes > UINT32_MAX) return nullptr;
    IDWriteFontFile* file = nullptr;
    if (FAILED(g_loader->CreateInMemoryFontFileReference(g_factory, data, (UINT32)bytes,
                                                         nullptr, &file)) ||
        !file)
        return nullptr;
    IDWriteFontFace* face = nullptr;
    BOOL supported = FALSE;
    DWRITE_FONT_FILE_TYPE fileType{};
    DWRITE_FONT_FACE_TYPE faceType{};
    UINT32 faces = 0;
    if (SUCCEEDED(file->Analyze(&supported, &fileType, &faceType, &faces)) && supported && faces)
        g_factory->CreateFontFace(faceType, 1, &file, 0,
                                  bold ? DWRITE_FONT_SIMULATIONS_BOLD : DWRITE_FONT_SIMULATIONS_NONE,
                                  &face);
    releaseCom(file);
    return face;
}

IDWriteFontFace* openFace(const std::wstring& path, bool bold) {
    std::string data;
    if (!assets::read(path, data) || data.empty()) return nullptr;
    return openMemory(data.data(), data.size(), bold);
}

const char* fallbackFor(IDWriteFontFace* face) {
    IDWriteFontFace3* f3 = nullptr;
    if (FAILED(face->QueryInterface(__uuidof(IDWriteFontFace3), reinterpret_cast<void**>(&f3))) || !f3)
        return kFallbackFace;
    const bool italic = f3->GetStyle() != DWRITE_FONT_STYLE_NORMAL;
    const int weight = (int)f3->GetWeight();
    releaseCom(f3);
    if (weight >= 700) return italic ? "segoeuiz" : "segoeuib";
    if (weight >= 600) return italic ? "seguisbi" : "seguisb";
    if (weight <= 300) return italic ? "seguili" : "segoeuil";
    return italic ? "segoeuii" : kFallbackFace;
}

void mapGlyphs(Face& f, bool bold) {
    std::vector<UINT32> cps;
    for (const auto& r : kRanges)
        for (uint32_t c = r[0]; c <= r[1]; ++c) cps.push_back(c);
    std::vector<UINT16> ids(cps.size(), 0);
    if (FAILED(f.face->GetGlyphIndices(cps.data(), (UINT32)cps.size(), ids.data()))) return;
    std::vector<UINT32> missing;
    for (size_t i = 0; i < cps.size(); ++i) {
        if (!ids[i]) {
            missing.push_back(cps[i]);
            continue;
        }
        f.cps.push_back(cps[i]);
        f.ids.push_back(ids[i]);
        f.alt.push_back(0);
    }
    const bool text = std::find(f.cps.begin(), f.cps.end(), (uint32_t)'a') != f.cps.end();
    if (missing.empty() || !text) return;

    const char* altName = fallbackFor(f.face);
    const std::wstring path = locate(altName);
    if (path.empty() || !(f.fallback = openFace(path, bold))) return;
    std::vector<UINT16> altIds(missing.size(), 0);
    if (FAILED(f.fallback->GetGlyphIndices(missing.data(), (UINT32)missing.size(), altIds.data()))) {
        releaseCom(f.fallback);
        return;
    }
    size_t added = 0;
    for (size_t i = 0; i < missing.size(); ++i) {
        if (!altIds[i]) continue;
        f.cps.push_back(missing[i]);
        f.ids.push_back(altIds[i]);
        f.alt.push_back(1);
        ++added;
    }
    if (!added) releaseCom(f.fallback);
    else LOG_INFO("ttf: {} — {} недостающих глифов (кириллица и др.) взяты из {}", f.name, added, altName);
}

int loadFace(const std::string& name, bool bold) {
    for (size_t i = 0; i < g_faces.size(); ++i)
        if (g_faces[i].name == name && g_faces[i].bold == bold)
            return g_faces[i].face ? (int)i : -1;

    Face f;
    f.name = name;
    f.bold = bold;
    std::wstring path = locate(name);
    if (path.empty() && name != kFallbackFace) {
        LOG_WARN("ttf: {} не найден в assets/fonts/ttf — подменяю на {}", name, kFallbackFace);
        path = locate(kFallbackFace);
    }
    if (!path.empty()) {
        f.face = openFace(path, bold);
        const size_t slash = path.find_last_of(L"\\/");
        f.file = narrow(slash == std::wstring::npos ? path : path.substr(slash + 1));
    }
    if (f.face) {
        mapGlyphs(f, bold);
        if (f.cps.empty()) {
            releaseCom(f.fallback);
            releaseCom(f.face);
        }
    }
    if (!f.face) LOG_ERR("ttf: не удалось открыть шрифт {}", name);
    g_faces.push_back(std::move(f));
    return g_faces.back().face ? (int)g_faces.size() - 1 : -1;
}

void gaussianBlur(std::vector<float>& img, int w, int h, float sigma, int radius) {
    sigma = std::max(sigma, 0.5f);
    std::vector<float> kern((size_t)radius * 2 + 1);
    float sum = 0.0f;
    for (int i = -radius; i <= radius; ++i) {
        const float v = std::exp(-(float)(i * i) / (2.0f * sigma * sigma));
        kern[(size_t)(i + radius)] = v;
        sum += v;
    }
    for (float& v : kern) v /= sum;

    std::vector<float> tmp((size_t)w * (size_t)h, 0.0f);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float acc = 0.0f;
            for (int i = -radius; i <= radius; ++i) {
                const int xx = x + i;
                if (xx >= 0 && xx < w) acc += img[(size_t)y * w + xx] * kern[(size_t)(i + radius)];
            }
            tmp[(size_t)y * w + x] = acc;
        }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float acc = 0.0f;
            for (int i = -radius; i <= radius; ++i) {
                const int yy = y + i;
                if (yy >= 0 && yy < h) acc += tmp[(size_t)yy * w + x] * kern[(size_t)(i + radius)];
            }
            img[(size_t)y * w + x] = acc;
        }
}

float contrast(float a) { return a * (kContrast + 1.0f) / (a * kContrast + 1.0f); }

bool rasterGlyph(IDWriteFontFace* face, UINT16 id, float em, int ascent, int pad, float glow,
                 Glyph& g) {
    FLOAT advance = 0.0f;
    DWRITE_GLYPH_OFFSET offset{};
    DWRITE_GLYPH_RUN run{};
    run.fontFace = face;
    run.fontEmSize = em;
    run.glyphCount = 1;
    run.glyphIndices = &id;
    run.glyphAdvances = &advance;
    run.glyphOffsets = &offset;

    IDWriteGlyphRunAnalysis* analysis = nullptr;
    const bool compact_size = em <= 18.0f;
    const auto mode = compact_size ? DWRITE_RENDERING_MODE1_GDI_CLASSIC : DWRITE_RENDERING_MODE1_NATURAL_SYMMETRIC;
    const auto measuring = compact_size ? DWRITE_MEASURING_MODE_GDI_CLASSIC : DWRITE_MEASURING_MODE_NATURAL;
    if (FAILED(g_factory->CreateGlyphRunAnalysis(&run, nullptr, mode, measuring,
                                                 DWRITE_GRID_FIT_MODE_ENABLED,
                                                 DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE, 0.0f, 0.0f,
                                                 &analysis)) ||
        !analysis)
        return false;

    DWRITE_TEXTURE_TYPE type = DWRITE_TEXTURE_CLEARTYPE_3x1;
    int bpp = 3;
    RECT b{};
    analysis->GetAlphaTextureBounds(type, &b);
    if (b.right <= b.left || b.bottom <= b.top) {
        type = DWRITE_TEXTURE_ALIASED_1x1;
        bpp = 1;
        analysis->GetAlphaTextureBounds(type, &b);
    }
    const int bw = (int)(b.right - b.left);
    const int bh = (int)(b.bottom - b.top);
    if (bw <= 0 || bh <= 0 || bw > 512 || bh > 512) {
        releaseCom(analysis);
        g.w = g.h = 0;
        return true;
    }

    std::vector<BYTE> raw((size_t)bw * (size_t)bh * (size_t)bpp);
    const HRESULT hr = analysis->CreateAlphaTexture(type, &b, raw.data(), (UINT32)raw.size());
    releaseCom(analysis);
    if (FAILED(hr)) return false;

    g.w = bw + pad * 2;
    g.h = bh + pad * 2;
    g.x = (int)b.left - pad;
    g.y = ascent + (int)b.top - pad;
    std::vector<float> img((size_t)g.w * (size_t)g.h, 0.0f);
    for (int y = 0; y < bh; ++y)
        for (int x = 0; x < bw; ++x) {
            const BYTE* p = &raw[((size_t)y * bw + x) * bpp];
            unsigned coverage = 0;
            for (int c = 0; c < bpp; ++c) coverage += p[c];
            img[(size_t)(y + pad) * g.w + (x + pad)] = contrast(coverage / (255.0f * bpp));
        }
    if (pad > 0) {
        gaussianBlur(img, g.w, g.h, glow * 0.5f, pad);
        for (float& v : img) v = clamp01(v * kGlowGain);
    }
    g.alpha.resize(img.size());
    for (size_t i = 0; i < img.size(); ++i)
        g.alpha[i] = (uint8_t)std::lround(clamp01(img[i]) * 255.0f);
    return true;
}

bool rasterize(Raster& r) {
    const Face& f = g_faces[(size_t)r.face];
    const float em = std::max(1.0f, std::round(r.px * f.em_scale));
    DWRITE_FONT_METRICS fm{};
    if (FAILED(f.face->GetGdiCompatibleMetrics(em, 1.0f, nullptr, &fm))) f.face->GetMetrics(&fm);
    if (!fm.designUnitsPerEm) return false;
    const float k = em / (float)fm.designUnitsPerEm;
    r.ascent = (int)std::lround(fm.ascent * k);
    r.descent = (int)std::lround(fm.descent * k);

    const size_t n = f.ids.size();
    std::vector<float> adv(n, -1.0f);
    for (IDWriteFontFace* face : { f.face, f.fallback }) {
        if (!face) continue;
        std::vector<size_t> idx;
        std::vector<UINT16> ids;
        for (size_t i = 0; i < n; ++i)
            if (f.owner(i) == face) {
                idx.push_back(i);
                ids.push_back(f.ids[i]);
            }
        if (ids.empty()) continue;
        std::vector<DWRITE_GLYPH_METRICS> gm(ids.size());
        if (FAILED(face->GetGdiCompatibleGlyphMetrics(em, 1.0f, nullptr, em > 18.0f, ids.data(),
                                                      (UINT32)ids.size(), gm.data(), FALSE)) &&
            FAILED(face->GetDesignGlyphMetrics(ids.data(), (UINT32)ids.size(), gm.data(), FALSE)))
            continue;
        DWRITE_FONT_METRICS own{};
        face->GetMetrics(&own);
        const float ku = own.designUnitsPerEm ? em / (float)own.designUnitsPerEm : k;
        for (size_t j = 0; j < idx.size(); ++j)
            adv[idx[j]] = (float)std::lround(gm[j].advanceWidth * ku);
    }

    const int pad = r.glow > 0.0f ? (int)std::ceil(r.glow * 1.5f) : 0;
    r.glyphs.clear();
    r.glyphs.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        if (adv[i] < 0.0f) continue;
        Glyph g;
        g.cp = f.cps[i];
        g.adv = adv[i];
        if (!rasterGlyph(f.owner(i), f.ids[i], em, r.ascent, pad, r.glow, g)) continue;
        r.glyphs.push_back(std::move(g));
    }
    return !r.glyphs.empty();
}

int ensureRaster(int face, int px, float glow) {
    for (size_t i = 0; i < g_rasters.size(); ++i) {
        const Raster& r = *g_rasters[i];
        if (r.face == face && r.px == px && r.glow == glow) return (int)i;
    }
    auto r = std::make_unique<Raster>();
    r->face = face;
    r->px = px;
    r->glow = glow;
    if (!rasterize(*r)) return -1;
    g_rasters.push_back(std::move(r));
    return (int)g_rasters.size() - 1;
}

const Live* liveOf(const ImFont* font) {
    for (const Live& l : g_live)
        if (l.font == font) return &l;
    return nullptr;
}

ImFont* registerLive(ImGuiIO& io, int raster) {
    for (const Live& l : g_live)
        if (l.raster == raster) return l.font;

    const Raster& r = *g_rasters[(size_t)raster];
    const Face& f = g_faces[(size_t)r.face];
    ImFontConfig cfg;
    cfg.SizePixels = (float)r.px;
    cfg.GlyphRanges = kNoGlyphs;
    cfg.OversampleH = 1;
    cfg.OversampleV = 1;
    cfg.PixelSnapH = true;
    snprintf(cfg.Name, sizeof(cfg.Name), "%s%s, %dpx%s", f.name.c_str(), f.bold ? " bold" : "",
             r.px, r.glow > 0.0f ? " glow" : "");
    ImFont* font = io.Fonts->AddFontDefault(&cfg);
    if (!font) return nullptr;

    Live l;
    l.font = font;
    l.raster = raster;
    l.rects.reserve(r.glyphs.size());
    for (const Glyph& g : r.glyphs) {
        const bool empty = g.w <= 0 || g.h <= 0;
        l.rects.push_back(io.Fonts->AddCustomRectFontGlyph(
            font, (ImWchar)g.cp, empty ? 1 : g.w, empty ? 1 : g.h, g.adv,
            empty ? ImVec2(0.0f, 0.0f) : ImVec2((float)g.x, (float)g.y)));
    }
    g_live.push_back(std::move(l));
    return font;
}

bool touch(int face, int px, float glow) {
    for (Request& q : g_requests)
        if (q.face == face && q.px == px && q.glow == glow) {
            q.used = GetTickCount64();
            return true;
        }
    return false;
}

void request(int face, int px, float glow) {
    if (touch(face, px, glow)) return;
    const ULONGLONG now = GetTickCount64();
    if (g_requests.size() >= kMaxRequests) {
        auto oldest = std::min_element(g_requests.begin(), g_requests.end(),
                                       [](const Request& a, const Request& b) { return a.used < b.used; });
        g_requests.erase(oldest);
    }
    g_requests.push_back({ face, px, glow, now });
    g_dirty = true;
}

}

bool has(const char* name) { return name && *name && !locateAsset(name).empty(); }

void begin() {
    g_live.clear();
    g_dirty = false;
}

ImFont* add(ImGuiIO& io, const char* name, float px, Style style) {
    if (!name || !*name || io.Fonts->IsBuilt()) return nullptr;
    const int face = loadFace(name, style.bold);
    if (face < 0) return nullptr;
    const int raster = ensureRaster(face, clampPx(px), std::max(0.0f, style.glow));
    return raster < 0 ? nullptr : registerLive(io, raster);
}

ImFont* addMemory(ImGuiIO& io, const char* name, const void* data, size_t bytes, float px, Style style) {
    if (!name || !*name || !data || !bytes || io.Fonts->IsBuilt()) return nullptr;
    int face = -1;
    for (size_t i = 0; i < g_faces.size(); ++i)
        if (g_faces[i].name == name && g_faces[i].bold == style.bold) { face = (int)i; break; }
    if (face < 0) {
        Face entry;
        entry.name = name;
        entry.bold = style.bold;
        entry.face = openMemory(data, bytes, style.bold);
        if (!entry.face) return nullptr;
        DWRITE_FONT_METRICS metrics{};
        entry.face->GetMetrics(&metrics);
        const unsigned height = unsigned(metrics.ascent) + metrics.descent;
        if (height) entry.em_scale = float(metrics.designUnitsPerEm) / height;
        mapGlyphs(entry, style.bold);
        if (entry.cps.empty()) { releaseCom(entry.fallback); releaseCom(entry.face); return nullptr; }
        g_faces.push_back(std::move(entry));
        face = (int)g_faces.size() - 1;
    }
    const int raster = ensureRaster(face, clampPx(px), std::max(0.0f, style.glow));
    return raster < 0 ? nullptr : registerLive(io, raster);
}

ImFont* at(ImFont* font, float px) {
    const Live* src = liveOf(font);
    if (!src) return font;
    const Raster& base = *g_rasters[(size_t)src->raster];
    const int want = clampPx(px);

    ImFont* best = font;
    int bestDiff = std::abs(base.px - want);
    for (const Live& l : g_live) {
        const Raster& r = *g_rasters[(size_t)l.raster];
        if (r.face != base.face || r.glow != base.glow) continue;
        const int diff = std::abs(r.px - want);
        if (diff < bestDiff) {
            best = l.font;
            bestDiff = diff;
        }
    }
    if (bestDiff == 0) {
        touch(base.face, want, base.glow);
        return best;
    }
    request(base.face, want, base.glow);
    return best;
}

bool dirty() { return g_dirty; }

void addRequested(ImGuiIO& io) {
    const ULONGLONG now = GetTickCount64();
    g_requests.erase(std::remove_if(g_requests.begin(), g_requests.end(),
                                    [now](const Request& q) { return now - q.used > kRequestTtlMs; }),
                     g_requests.end());
    for (const Request& q : g_requests) {
        const int raster = ensureRaster(q.face, q.px, q.glow);
        if (raster >= 0) registerLive(io, raster);
    }
    g_dirty = false;
}

void bake(ImGuiIO& io) {
    if (g_live.empty() || !io.Fonts->IsBuilt()) return;
    unsigned char* tex = nullptr;
    int texW = 0, texH = 0;
    io.Fonts->GetTexDataAsAlpha8(&tex, &texW, &texH);
    if (!tex || texW <= 0 || texH <= 0) return;

    for (const Live& l : g_live) {
        const Raster& r = *g_rasters[(size_t)l.raster];
        for (size_t i = 0; i < l.rects.size() && i < r.glyphs.size(); ++i) {
            const Glyph& g = r.glyphs[i];
            const ImFontAtlasCustomRect* rc = io.Fonts->GetCustomRectByIndex(l.rects[i]);
            if (!rc || !rc->IsPacked()) continue;
            if ((int)rc->X + (int)rc->Width > texW || (int)rc->Y + (int)rc->Height > texH) continue;
            if (g.w <= 0 || g.h <= 0) {
                tex[(size_t)rc->Y * (size_t)texW + rc->X] = 0;
                continue;
            }
            for (int y = 0; y < g.h; ++y)
                memcpy(tex + (size_t)(rc->Y + y) * (size_t)texW + rc->X, &g.alpha[(size_t)y * g.w],
                       (size_t)g.w);
        }
        l.font->Ascent = (float)r.ascent;
        l.font->Descent = -(float)r.descent;
    }
}

void drawGlyph(ImDrawList* dl, ImFont* font, const char* glyph, const ImVec2& center, unsigned int col,
               float angle) {
    if (!dl || !font || !glyph || !*glyph) return;
    unsigned int cp = 0;
    ImTextCharFromUtf8(&cp, glyph, nullptr);
    const ImFontGlyph* g = font->FindGlyphNoFallback((ImWchar)cp);
    if (!g || !g->Visible) return;
    const float n = font->FontSize;
    const ImVec2 p(std::floor(center.x - n * 0.5f + 0.5f), std::floor(center.y - n * 0.5f + 0.5f));
    if (std::fabs(angle) < 1e-3f) {
        dl->AddImage(font->ContainerAtlas->TexID, ImVec2(p.x + g->X0, p.y + g->Y0),
                     ImVec2(p.x + g->X1, p.y + g->Y1), ImVec2(g->U0, g->V0), ImVec2(g->U1, g->V1), col);
        return;
    }
    const float cs = std::cos(angle), sn = std::sin(angle);
    const ImVec2 o(p.x + n * 0.5f, p.y + n * 0.5f);
    auto rot = [&](float x, float y) {
        const float dx = p.x + x - o.x, dy = p.y + y - o.y;
        return ImVec2(o.x + dx * cs - dy * sn, o.y + dx * sn + dy * cs);
    };
    dl->AddImageQuad(font->ContainerAtlas->TexID, rot(g->X0, g->Y0), rot(g->X1, g->Y0), rot(g->X1, g->Y1),
                     rot(g->X0, g->Y1), ImVec2(g->U0, g->V0), ImVec2(g->U1, g->V0), ImVec2(g->U1, g->V1),
                     ImVec2(g->U0, g->V1), col);
}

const char* faceName(const ImFont* font) {
    const Live* l = liveOf(font);
    if (!l) return nullptr;
    const Face& f = g_faces[(size_t)g_rasters[(size_t)l->raster]->face];
    return f.file.empty() ? f.name.c_str() : f.file.c_str();
}

void release() {
    g_live.clear();
    g_requests.clear();
    g_rasters.clear();
    for (Face& f : g_faces) {
        releaseCom(f.fallback);
        releaseCom(f.face);
    }
    g_faces.clear();
    if (g_factory && g_loader) g_factory->UnregisterFontFileLoader(g_loader);
    releaseCom(g_loader);
    releaseCom(g_factory);
    g_factoryFailed = false;
    g_dirty = false;
}

}
