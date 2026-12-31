// SPDX-License-Identifier: MIT
// Small Direct2D / DirectWrite / WIC wrapper used by the AnimalPop scenes.
// All coordinates are DIPs (96 per inch); the render target's DPI converts to
// pixels so the whole interface scales cleanly on high-DPI monitors.
#pragma once

#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <map>
#include <string>
#include <string_view>
#include <tuple>

namespace ui {

using Color = D2D1_COLOR_F;
using Microsoft::WRL::ComPtr;

constexpr Color hex(unsigned rgb, float alpha = 1.0f) {
    return Color{((rgb >> 16) & 0xFF) / 255.0f, ((rgb >> 8) & 0xFF) / 255.0f, (rgb & 0xFF) / 255.0f, alpha};
}
constexpr Color withAlpha(Color c, float alpha) { c.a = alpha; return c; }
inline Color mix(Color a, Color b, float t) {
    return Color{a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
}

struct Rect {
    float l = 0, t = 0, r = 0, b = 0;
    float w() const { return r - l; }
    float h() const { return b - t; }
    float cx() const { return (l + r) * 0.5f; }
    float cy() const { return (t + b) * 0.5f; }
    bool contains(float x, float y) const { return x >= l && x <= r && y >= t && y <= b; }
    Rect inset(float dx, float dy) const { return Rect{l + dx, t + dy, r - dx, b - dy}; }
    Rect inset(float d) const { return inset(d, d); }
    Rect offset(float dx, float dy) const { return Rect{l + dx, t + dy, r + dx, b + dy}; }
    Rect intersect(const Rect& o) const { return Rect{(l > o.l) ? l : o.l, (t > o.t) ? t : o.t, (r < o.r) ? r : o.r, (b < o.b) ? b : o.b}; }
};
inline Rect makeRect(float x, float y, float w, float h) { return Rect{x, y, x + w, y + h}; }
inline D2D1_RECT_F d2d(const Rect& r) { return D2D1::RectF(r.l, r.t, r.r, r.b); }

enum class Align { Left, Center, Right };
enum class VAlign { Top, Middle, Bottom };

class Graphics {
public:
    bool init(HWND hwnd, float dpi);
    void shutdown();
    void setDpi(float dpi);
    void resize(UINT pixelWidth, UINT pixelHeight);
    void discardTarget();

    // Frame lifecycle. begin() returns false when the target cannot be made.
    bool begin();
    void end();
    D2D1_SIZE_F size() const;

    // ---- primitives ------------------------------------------------------
    void fillRect(const Rect& r, Color c);
    void fillGradient(const Rect& r, Color top, Color bottom);
    void fillGradient3(const Rect& r, Color top, Color mid, Color bottom, float midPos = 0.55f);
    void fillRoundGradient(const Rect& r, float radius, Color top, Color mid, Color bottom, float midPos = 0.55f);
    void fillRound(const Rect& r, float radius, Color c);
    void strokeRound(const Rect& r, float radius, Color c, float width = 1.5f);
    void line(float x1, float y1, float x2, float y2, Color c, float width = 2.0f);
    void circle(float cx, float cy, float radius, Color c);
    void ring(float cx, float cy, float radius, Color c, float width = 2.0f);
    void ellipse(float cx, float cy, float rx, float ry, Color c);
    void polygon(const D2D1_POINT_2F* pts, int count, Color fill, bool closed = true);
    void polyline(const D2D1_POINT_2F* pts, int count, Color color, float width, bool closed = false);
    void arc(float cx, float cy, float radius, float startDeg, float sweepDeg, Color color, float width);
    void pushClip(const Rect& r);
    void popClip();

    // ---- images & text ---------------------------------------------------
    // Draw an embedded RCDATA PNG by resource id. Returns false if missing.
    bool image(int resourceId, const Rect& dest, float opacity = 1.0f);
    bool hasImage(int resourceId);
    void releaseImages();

    void text(std::wstring_view s, const Rect& r, float px, Color color,
              DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_NORMAL,
              Align align = Align::Center, VAlign valign = VAlign::Middle,
              bool wrap = false, const wchar_t* family = L"Microsoft YaHei UI");
    float textWidth(std::wstring_view s, float px, DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_NORMAL,
                    const wchar_t* family = L"Microsoft YaHei UI");

    ID2D1HwndRenderTarget* target() const { return rt_.Get(); }
    ID2D1SolidColorBrush* brush(Color c);

private:
    struct TextKey {
        float px;
        int weight;
        int align;
        int valign;
        bool wrap;
        int family;
        bool operator<(const TextKey& o) const {
            return std::tie(px, weight, align, valign, wrap, family) <
                   std::tie(o.px, o.weight, o.align, o.valign, o.wrap, o.family);
        }
    };

    HWND hwnd_ = nullptr;
    float dpi_ = 96.0f;
    UINT pixelW_ = 0, pixelH_ = 0;
    ComPtr<ID2D1Factory> d2d_;
    ComPtr<IDWriteFactory> dwrite_;
    ComPtr<IWICImagingFactory> wic_;
    ComPtr<ID2D1HwndRenderTarget> rt_;
    ComPtr<ID2D1SolidColorBrush> brush_;
    std::map<TextKey, ComPtr<IDWriteTextFormat>> formats_;
    std::map<int, ComPtr<ID2D1Bitmap>> images_;

    bool ensureTarget();
    IDWriteTextFormat* formatFor(float px, DWRITE_FONT_WEIGHT weight, Align align, VAlign valign,
                                 bool wrap, const wchar_t* family);
    IWICBitmapSource* loadBitmapFromResource(int resourceId);
};

} // namespace ui
