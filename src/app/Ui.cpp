// SPDX-License-Identifier: MIT
#include "app/Ui.h"

#include <shlwapi.h>
#include <wincodec.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ui {

namespace {

constexpr float kPi = 3.14159265358979323846f;

D2D1_POINT_2F pt(float x, float y) { return D2D1::Point2F(x, y); }

} // namespace

bool Graphics::init(HWND hwnd, float dpi) {
    hwnd_ = hwnd;
    dpi_ = dpi > 0 ? dpi : 96.0f;
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, IID_PPV_ARGS(&d2d_)))) return false;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(dwrite_.GetAddressOf())))) return false;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic_)))) return false;
    return ensureTarget();
}

void Graphics::shutdown() {
    releaseImages();
    formats_.clear();
    brush_.Reset();
    rt_.Reset();
    wic_.Reset();
    dwrite_.Reset();
    d2d_.Reset();
}

void Graphics::discardTarget() {
    releaseImages();
    brush_.Reset();
    rt_.Reset();
}

void Graphics::releaseImages() { images_.clear(); }

bool Graphics::ensureTarget() {
    if (rt_) return true;
    if (!d2d_ || !hwnd_ || pixelW_ == 0 || pixelH_ == 0) return false;
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    pixelW_ = static_cast<UINT>(rc.right - rc.left);
    pixelH_ = static_cast<UINT>(rc.bottom - rc.top);
    if (pixelW_ == 0 || pixelH_ == 0) return false;
    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties();
    props.dpiX = dpi_;
    props.dpiY = dpi_;
    D2D1_HWND_RENDER_TARGET_PROPERTIES hwndProps =
        D2D1::HwndRenderTargetProperties(hwnd_, D2D1::SizeU(pixelW_, pixelH_));
    if (FAILED(d2d_->CreateHwndRenderTarget(props, hwndProps, &rt_))) return false;
    rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    rt_->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::Black), &brush_);
    return true;
}

void Graphics::setDpi(float dpi) {
    if (dpi <= 0) dpi = 96.0f;
    if (std::fabs(dpi - dpi_) < 0.01f) return;
    dpi_ = dpi;
    // HwndRenderTarget::SetDpi resizes the pixel surface accordingly; keep
    // pixel size fixed by calling Resize afterwards from resize().
    if (rt_) rt_->SetDpi(dpi_, dpi_);
}

void Graphics::resize(UINT pixelWidth, UINT pixelHeight) {
    pixelW_ = pixelWidth;
    pixelH_ = pixelHeight;
    if (rt_ && pixelW_ > 0 && pixelH_ > 0) {
        D2D1_SIZE_U sz = D2D1::SizeU(pixelW_, pixelH_);
        if (FAILED(rt_->Resize(sz))) discardTarget();
    }
}

D2D1_SIZE_F Graphics::size() const {
    if (rt_) return rt_->GetSize();
    return D2D1::SizeF(pixelW_ * 96.0f / dpi_, pixelH_ * 96.0f / dpi_);
}

bool Graphics::begin() {
    if (!ensureTarget()) return false;
    rt_->BeginDraw();
    rt_->SetTransform(D2D1::Matrix3x2F::Identity());
    return true;
}

void Graphics::end() {
    if (!rt_) return;
    const HRESULT hr = rt_->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) discardTarget();
}

ID2D1SolidColorBrush* Graphics::brush(Color c) {
    if (!brush_) return nullptr;
    brush_->SetColor(c);
    return brush_.Get();
}

void Graphics::fillRect(const Rect& r, Color c) {
    if (auto b = brush(c)) rt_->FillRectangle(d2d(r), b);
}

void Graphics::fillGradient(const Rect& r, Color top, Color bottom) {
    D2D1_GRADIENT_STOP stops[2] = {{0.0f, top}, {1.0f, bottom}};
    ComPtr<ID2D1GradientStopCollection> coll;
    if (FAILED(rt_->CreateGradientStopCollection(stops, 2, &coll))) { fillRect(r, top); return; }
    D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES bp = D2D1::LinearGradientBrushProperties(pt(r.l, r.t), pt(r.l, r.b));
    ComPtr<ID2D1LinearGradientBrush> gb;
    if (FAILED(rt_->CreateLinearGradientBrush(bp, coll.Get(), &gb))) { fillRect(r, top); return; }
    rt_->FillRectangle(d2d(r), gb.Get());
}

void Graphics::fillGradient3(const Rect& r, Color top, Color mid, Color bottom, float midPos) {
    D2D1_GRADIENT_STOP stops[3] = {{0.0f, top}, {midPos, mid}, {1.0f, bottom}};
    ComPtr<ID2D1GradientStopCollection> coll;
    if (FAILED(rt_->CreateGradientStopCollection(stops, 3, &coll))) { fillRect(r, top); return; }
    D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES bp = D2D1::LinearGradientBrushProperties(pt(r.l, r.t), pt(r.l, r.b));
    ComPtr<ID2D1LinearGradientBrush> gb;
    if (FAILED(rt_->CreateLinearGradientBrush(bp, coll.Get(), &gb))) { fillRect(r, top); return; }
    rt_->FillRectangle(d2d(r), gb.Get());
}

void Graphics::fillRoundGradient(const Rect& r, float radius, Color top, Color mid, Color bottom, float midPos) {
    D2D1_GRADIENT_STOP stops[3] = {{0.0f, top}, {midPos, mid}, {1.0f, bottom}};
    ComPtr<ID2D1GradientStopCollection> coll;
    if (FAILED(rt_->CreateGradientStopCollection(stops, 3, &coll))) { fillRound(r, radius, mid); return; }
    D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES bp = D2D1::LinearGradientBrushProperties(pt(r.l, r.t), pt(r.l, r.b));
    ComPtr<ID2D1LinearGradientBrush> gb;
    if (FAILED(rt_->CreateLinearGradientBrush(bp, coll.Get(), &gb))) { fillRound(r, radius, mid); return; }
    const float rr = (std::min)(radius, (std::min)(r.w(), r.h()) * 0.5f);
    rt_->FillRoundedRectangle(D2D1::RoundedRect(d2d(r), rr, rr), gb.Get());
}

void Graphics::fillRound(const Rect& r, float radius, Color c) {
    if (auto b = brush(c)) {
        const float rr = (std::min)(radius, (std::min)(r.w(), r.h()) * 0.5f);
        rt_->FillRoundedRectangle(D2D1::RoundedRect(d2d(r), rr, rr), b);
    }
}

void Graphics::strokeRound(const Rect& r, float radius, Color c, float width) {
    if (auto b = brush(c)) {
        const float rr = (std::min)(radius, (std::min)(r.w(), r.h()) * 0.5f);
        rt_->DrawRoundedRectangle(D2D1::RoundedRect(d2d(r), rr, rr), b, width);
    }
}

void Graphics::line(float x1, float y1, float x2, float y2, Color c, float width) {
    if (auto b = brush(c)) rt_->DrawLine(pt(x1, y1), pt(x2, y2), b, width);
}

void Graphics::circle(float cx, float cy, float radius, Color c) {
    if (auto b = brush(c)) rt_->FillEllipse(D2D1::Ellipse(pt(cx, cy), radius, radius), b);
}

void Graphics::ring(float cx, float cy, float radius, Color c, float width) {
    if (auto b = brush(c)) rt_->DrawEllipse(D2D1::Ellipse(pt(cx, cy), radius, radius), b, width);
}

void Graphics::ellipse(float cx, float cy, float rx, float ry, Color c) {
    if (auto b = brush(c)) rt_->FillEllipse(D2D1::Ellipse(pt(cx, cy), rx, ry), b);
}

void Graphics::polygon(const D2D1_POINT_2F* pts, int count, Color fill, bool closed) {
    if (count < 2) return;
    ComPtr<ID2D1PathGeometry> geo;
    if (FAILED(d2d_->CreatePathGeometry(&geo))) return;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(geo->Open(&sink))) return;
    sink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_FILLED);
    if (count > 1) sink->AddLines(pts + 1, static_cast<UINT32>(count - 1));
    sink->EndFigure(closed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
    if (FAILED(sink->Close())) return;
    if (auto b = brush(fill)) rt_->FillGeometry(geo.Get(), b);
}

void Graphics::polyline(const D2D1_POINT_2F* pts, int count, Color color, float width, bool closed) {
    if (count < 2) return;
    ComPtr<ID2D1PathGeometry> geo;
    if (FAILED(d2d_->CreatePathGeometry(&geo))) return;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(geo->Open(&sink))) return;
    sink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_HOLLOW);
    if (count > 1) sink->AddLines(pts + 1, static_cast<UINT32>(count - 1));
    sink->EndFigure(closed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
    if (FAILED(sink->Close())) return;
    if (auto b = brush(color)) rt_->DrawGeometry(geo.Get(), b, width);
}

void Graphics::arc(float cx, float cy, float radius, float startDeg, float sweepDeg, Color color, float width) {
    ComPtr<ID2D1PathGeometry> geo;
    if (FAILED(d2d_->CreatePathGeometry(&geo))) return;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(geo->Open(&sink))) return;
    const float a0 = startDeg * kPi / 180.0f;
    const float a1 = (startDeg + sweepDeg) * kPi / 180.0f;
    D2D1_POINT_2F p0 = pt(cx + std::cos(a0) * radius, cy + std::sin(a0) * radius);
    D2D1_POINT_2F p1 = pt(cx + std::cos(a1) * radius, cy + std::sin(a1) * radius);
    sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
    D2D1_ARC_SEGMENT seg{};
    seg.point = p1;
    seg.size = D2D1::SizeF(radius, radius);
    seg.rotationAngle = 0;
    seg.sweepDirection = sweepDeg >= 0 ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE;
    seg.arcSize = std::fabs(sweepDeg) > 180.0f ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
    sink->AddArc(seg);
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    if (FAILED(sink->Close())) return;
    if (auto b = brush(color)) rt_->DrawGeometry(geo.Get(), b, width);
}

void Graphics::pushClip(const Rect& r) { rt_->PushAxisAlignedClip(d2d(r), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE); }
void Graphics::popClip() { rt_->PopAxisAlignedClip(); }

IWICBitmapSource* Graphics::loadBitmapFromResource(int resourceId) {
    HMODULE mod = GetModuleHandleW(nullptr);
    HRSRC res = FindResourceW(mod, MAKEINTRESOURCEW(resourceId), RT_RCDATA);
    if (!res) return nullptr;
    const DWORD size = SizeofResource(mod, res);
    HGLOBAL handle = LoadResource(mod, res);
    if (!handle || size == 0) return nullptr;
    const void* raw = LockResource(handle);
    if (!raw) return nullptr;
    ComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(static_cast<const BYTE*>(raw), static_cast<UINT>(size)));
    if (!stream) return nullptr;

    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(wic_->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder))) return nullptr;
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) return nullptr;
    ComPtr<IWICFormatConverter> conv;
    if (FAILED(wic_->CreateFormatConverter(&conv))) return nullptr;
    if (FAILED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0f, WICBitmapPaletteTypeCustom)))
        return nullptr;
    IWICBitmapSource* out = nullptr;
    if (FAILED(conv->QueryInterface(IID_PPV_ARGS(&out)))) return nullptr;
    return out;
}

bool Graphics::image(int resourceId, const Rect& dest, float opacity) {
    if (!rt_) return false;
    auto it = images_.find(resourceId);
    if (it == images_.end()) {
        ComPtr<IWICBitmapSource> src;
        src.Attach(loadBitmapFromResource(resourceId));
        if (!src) return false;
        ComPtr<ID2D1Bitmap> bmp;
        if (FAILED(rt_->CreateBitmapFromWicBitmap(src.Get(), nullptr, &bmp))) return false;
        it = images_.emplace(resourceId, std::move(bmp)).first;
    }
    if (!it->second) return false;
    rt_->DrawBitmap(it->second.Get(), d2d(dest), opacity, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    return true;
}

bool Graphics::hasImage(int resourceId) {
    if (images_.find(resourceId) != images_.end()) return true;
    return FindResourceW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(resourceId), RT_RCDATA) != nullptr;
}

IDWriteTextFormat* Graphics::formatFor(float px, DWRITE_FONT_WEIGHT weight, Align align, VAlign valign,
                                       bool wrap, const wchar_t* family) {
    static const std::wstring families[] = {L"Microsoft YaHei UI", L"Segoe UI", L"Segoe UI Symbol"};
    int familyId = 0;
    for (int i = 0; i < 3; ++i) if (families[i] == family) familyId = i;
    TextKey key{px, static_cast<int>(weight), static_cast<int>(align), static_cast<int>(valign), wrap, familyId};
    auto it = formats_.find(key);
    if (it != formats_.end()) return it->second.Get();
    ComPtr<IDWriteTextFormat> fmt;
    if (FAILED(dwrite_->CreateTextFormat(family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
                                         DWRITE_FONT_STRETCH_NORMAL, px, L"zh-CN", &fmt)))
        return nullptr;
    fmt->SetTextAlignment(align == Align::Left ? DWRITE_TEXT_ALIGNMENT_LEADING
                          : align == Align::Center ? DWRITE_TEXT_ALIGNMENT_CENTER
                                                   : DWRITE_TEXT_ALIGNMENT_TRAILING);
    fmt->SetParagraphAlignment(valign == VAlign::Top ? DWRITE_PARAGRAPH_ALIGNMENT_NEAR
                               : valign == VAlign::Middle ? DWRITE_PARAGRAPH_ALIGNMENT_CENTER
                                                          : DWRITE_PARAGRAPH_ALIGNMENT_FAR);
    fmt->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
    ComPtr<IDWriteInlineObject> sign;
    if (SUCCEEDED(dwrite_->CreateEllipsisTrimmingSign(fmt.Get(), &sign))) fmt->SetTrimming(&trimming, sign.Get());
    auto [ins, ok] = formats_.emplace(key, std::move(fmt));
    return ins->second.Get();
}

void Graphics::text(std::wstring_view s, const Rect& r, float px, Color color, DWRITE_FONT_WEIGHT weight,
                    Align align, VAlign valign, bool wrap, const wchar_t* family) {
    if (s.empty() || !rt_) return;
    IDWriteTextFormat* fmt = formatFor(px, weight, align, valign, wrap, family);
    if (!fmt) return;
    if (auto b = brush(color)) {
        rt_->DrawTextW(s.data(), static_cast<UINT32>(s.size()), fmt, d2d(r), b, D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
}

float Graphics::textWidth(std::wstring_view s, float px, DWRITE_FONT_WEIGHT weight, const wchar_t* family) {
    if (s.empty() || !dwrite_) return 0.0f;
    IDWriteTextFormat* fmt = formatFor(px, weight, Align::Left, VAlign::Middle, false, family);
    if (!fmt) return 0.0f;
    ComPtr<IDWriteTextLayout> layout;
    if (FAILED(dwrite_->CreateTextLayout(s.data(), static_cast<UINT32>(s.size()), fmt, 10000.0f, 1000.0f, &layout)))
        return 0.0f;
    DWRITE_TEXT_METRICS m{};
    layout->GetMetrics(&m);
    return m.widthIncludingTrailingWhitespace;
}

} // namespace ui
