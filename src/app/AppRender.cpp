// SPDX-License-Identifier: MIT
// AnimalPop rendering core: layout, frame orchestration, background, title bar,
// shared buttons/icons and toast. Scene-specific drawing lives in
// AppScenes.cpp, AppBoard.cpp and AppOverlays.cpp.
#include "app/App.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "app/Theme.h"
#include "resource.h"

namespace app {

using namespace theme;
using ui::Rect;
using ui::makeRect;

namespace {

constexpr float kPi = 3.14159265358979323846f;

D2D1_POINT_2F pt(float x, float y) { return D2D1::Point2F(x, y); }

void starShape(ui::Graphics& g, float cx, float cy, float radius, ui::Color fill, float rotationDeg = -90.0f) {
    D2D1_POINT_2F pts[10];
    for (int i = 0; i < 10; ++i) {
        const float a = (rotationDeg + 36.0f * static_cast<float>(i)) * kPi / 180.0f;
        const float rr = (i % 2 == 0) ? radius : radius * 0.46f;
        pts[i] = pt(cx + std::cos(a) * rr, cy + std::sin(a) * rr);
    }
    g.polygon(pts, 10, fill, true);
}

} // namespace

// ===========================================================================
// Layout & frame
// ===========================================================================
App::Layout App::computeLayout(float width, float height) const {
    Layout L;
    L.W = width;
    L.H = height;
    L.content = Rect{0.0f, kTitleBarH, width, height};
    const float cw = width;
    const float ch = height - kTitleBarH;
    L.wide = (cw >= 760.0f && ch >= 520.0f && cw / std::max(1.0f, ch) >= 1.20f);
    if (L.wide) {
        const float padX = std::clamp(width * 0.024f, 16.0f, 28.0f);
        const float padY = std::clamp(ch * 0.032f, 14.0f, 24.0f);
        const float panelW = std::clamp(width * 0.245f, 196.0f, 238.0f);
        L.pad = padX;
        L.panel = Rect{padX, kTitleBarH + padY, padX + panelW, height - padY};
        const float gap = std::clamp(width * 0.016f, 10.0f, 18.0f);
        L.boardArea = Rect{L.panel.r + gap, kTitleBarH + padY, width - padX, height - padY};
        // Keep clear air above and below the board so it reads as centred.
        const float vPad = std::clamp(ch * 0.030f, 12.0f, 20.0f);
        const float size = std::min(L.boardArea.w(), L.boardArea.h() - vPad * 2.0f);
        L.board = Rect{L.boardArea.l + (L.boardArea.w() - size) * 0.5f,
                       L.boardArea.t + (L.boardArea.h() - size) * 0.5f,
                       L.boardArea.l + (L.boardArea.w() + size) * 0.5f,
                       L.boardArea.t + (L.boardArea.h() + size) * 0.5f};
    } else {
        const float pad = std::clamp(width * 0.018f, 8.0f, 14.0f);
        L.pad = pad;
        L.topBar = Rect{pad, kTitleBarH + pad, width - pad, kTitleBarH + pad + 62.0f};
        L.bottomBar = Rect{pad, height - pad - 58.0f, width - pad, height - pad};
        const float by0 = L.topBar.b + 8.0f;
        const float by1 = L.bottomBar.t - 8.0f;
        const float areaW = width - pad * 2.0f;
        const float size = std::max(100.0f, std::min(areaW, by1 - by0));
        const float boardY = by0 + (by1 - by0 - size) * 0.5f;
        L.board = Rect{(width - size) * 0.5f, boardY, (width + size) * 0.5f, boardY + size};
        L.boardArea = Rect{L.board.l, by0, L.board.r, by1};
        L.panel = Rect{};
    }
    L.cell = L.board.w() / 8.0f;
    return L;
}

void App::render(float) {
    hits_.clear();
    if (!gfx_.begin()) return;
    const D2D1_SIZE_F sz = gfx_.size();
    layout_ = computeLayout(sz.width, sz.height);

    drawBackground();
    if (screen_ == Screen::Home) drawHome(layout_);
    else if (screen_ == Screen::Levels) drawLevelSelect(layout_);
    else drawGame(layout_);

    drawTitleBar(layout_);
    if (overlay_ != Overlay::None) drawOverlays(layout_);
    drawToast(layout_);
    gfx_.end();
}

void App::drawBackground() {
    const float W = layout_.W, H = layout_.H;
    gfx_.fillGradient3(makeRect(0, 0, W, H), ui::hex(0x9FD9D0), ui::hex(0xC5EBDF), ui::hex(0xF3F6E1), 0.58f);

    // Soft sun glow in the upper right.
    const float sunX = W * 0.84f, sunY = H * 0.12f;
    gfx_.circle(sunX, sunY, H * 0.17f, ui::hex(0xFFF6C9, 0.28f));
    gfx_.circle(sunX, sunY, H * 0.12f, ui::hex(0xFFF3BB, 0.46f));
    gfx_.circle(sunX, sunY, H * 0.075f, ui::hex(0xFFEFB0, 0.72f));

    // Clouds drifting very slowly.
    const float drift = std::fmod(now_ * 5.0f, W + 320.0f);
    auto cloud = [&](float cx, float cy, float s, float alpha) {
        ui::Color c = ui::withAlpha(ui::hex(0xFFFFFF), alpha);
        gfx_.ellipse(cx, cy, s * 1.6f, s * 0.52f, c);
        gfx_.ellipse(cx - s * 0.55f, cy - s * 0.22f, s * 0.62f, s * 0.56f, c);
        gfx_.ellipse(cx + s * 0.25f, cy - s * 0.34f, s * 0.72f, s * 0.66f, c);
        gfx_.ellipse(cx + s * 0.82f, cy - s * 0.10f, s * 0.52f, s * 0.46f, c);
    };
    cloud(W * 0.16f + drift * 0.18f - 60.0f, H * 0.13f, H * 0.040f, 0.55f);
    cloud(W * 0.52f + drift * 0.10f - 40.0f, H * 0.075f, H * 0.028f, 0.40f);
    cloud(W * 0.93f + drift * 0.14f - 180.0f, H * 0.21f, H * 0.034f, 0.38f);

    // Layered rolling hills at the bottom.
    const float hillBase = H + 20.0f;
    gfx_.ellipse(W * 0.12f, hillBase, W * 0.52f, H * 0.20f, ui::hex(0x8BD2B4, 0.50f));
    gfx_.ellipse(W * 0.72f, hillBase + 8.0f, W * 0.58f, H * 0.23f, ui::hex(0x7CC7AA, 0.46f));
    gfx_.ellipse(W * 0.38f, hillBase + 26.0f, W * 0.62f, H * 0.19f, ui::hex(0x68BA9B, 0.42f));
    gfx_.ellipse(W * 0.95f, hillBase + 18.0f, W * 0.36f, H * 0.17f, ui::hex(0x5EB192, 0.36f));

    // Drifting light specks / leaves.
    for (int i = 0; i < 16; ++i) {
        const float fi = static_cast<float>(i);
        const float bx = std::fmod(fi * 137.5f + 43.0f, W);
        const float by = std::fmod(fi * 83.3f + 61.0f, std::max(1.0f, H * 0.88f)) + std::sin(now_ * 0.55f + fi) * 9.0f;
        const float r = 2.0f + static_cast<float>(i % 4) * 1.1f;
        const float a = 0.10f + 0.05f * std::sin(now_ * 0.9f + fi * 1.7f);
        if (i % 3 == 0) gfx_.circle(bx, by, r, ui::hex(0xFFFFFF, a + 0.08f));
        else gfx_.ellipse(bx, by, r * 1.6f, r * 0.8f, ui::hex(0x3E8E72, a));
    }
}

// ===========================================================================
// Title bar
// ===========================================================================
void App::drawTitleBar(const Layout& lay) {
    const float W = lay.W;
    gfx_.fillRect(makeRect(0, 0, W, kTitleBarH), ui::hex(0xFFFDF6, 0.62f));
    gfx_.fillRect(makeRect(0, kTitleBarH - 1.0f, W, 1.0f), ui::hex(0xFFFFFF, 0.55f));

    // App badge + title.
    const Rect badge{14.0f, 8.0f, 42.0f, 36.0f};
    gfx_.fillRound(badge, 11.0f, kAccentDark);
    gfx_.image(IDR_AVATAR_PANDA, Rect{17.0f, 9.0f, 39.0f, 31.0f}, 1.0f);
    gfx_.text(L"动物消消乐", makeRect(48.0f, 0.0f, 120.0f, kTitleBarH), 15.5f, kInk,
              DWRITE_FONT_WEIGHT_BOLD, ui::Align::Left, ui::VAlign::Middle);
    const float tw = gfx_.textWidth(L"动物消消乐", 15.5f, DWRITE_FONT_WEIGHT_BOLD);
    if (W > 560.0f) {
        gfx_.text(L"AnimalPop", makeRect(48.0f + tw + 8.0f, 1.0f, 100.0f, kTitleBarH), 12.0f,
                  ui::withAlpha(kMuted, 0.85f), DWRITE_FONT_WEIGHT_NORMAL, ui::Align::Left, ui::VAlign::Middle);
    }

    static const int ids[kTitleButtonCount] = {HitTitleMusic, HitTitleSfx, HitTitleMin, HitTitleMax, HitTitleClose};
    for (int slot = 0; slot < kTitleButtonCount; ++slot) {
        const Rect r = titleButtonRect(slot, W);
        const int id = ids[slot];
        const bool hover = hoverHit_ == id;
        const bool pressed = hover && pressedHit_ == id;
        drawTitleButton(slot, r, hover, pressed);
        addHit(id, r, true);
    }
}

void App::drawTitleButton(int slot, const ui::Rect& r, bool hovered, bool pressed) {
    const bool isClose = slot == 4;
    const Rect pill = r.inset(6.0f, 5.0f);
    if (hovered || pressed) {
        ui::Color bg = isClose ? ui::hex(0xEF7A5C, pressed ? 0.95f : 0.88f)
                               : ui::withAlpha(ui::hex(0xFFFFFF), pressed ? 0.90f : 0.62f);
        gfx_.fillRound(pill, 12.0f, bg);
    }
    const float cx = r.cx(), cy = r.cy();
    const ui::Color fg = isClose && hovered ? ui::hex(0xFFFFFF) : kInk;
    switch (slot) {
    case 0: {
        ui::Color c = profile_.music ? kAccentDark : kFaint;
        if (isClose) c = fg;
        drawMusicIcon(cx, cy, 21.0f, c);
        if (!profile_.music) gfx_.line(cx - 9.5f, cy + 9.5f, cx + 9.5f, cy - 9.5f, kCoral, 2.2f);
        break;
    }
    case 1: {
        ui::Color c = profile_.sfx ? kAccentDark : kFaint;
        drawSfxIcon(cx - 1.0f, cy, 20.0f, c);
        if (!profile_.sfx) gfx_.line(cx - 11.0f, cy + 9.5f, cx + 11.0f, cy - 9.5f, kCoral, 2.2f);
        break;
    }
    case 2:
        gfx_.line(cx - 7.5f, cy + 1.0f, cx + 7.5f, cy + 1.0f, fg, 2.2f);
        break;
    case 3:
        if (maximized_) {
            gfx_.strokeRound(makeRect(cx - 8.0f, cy - 4.0f, 11.0f, 10.0f), 2.2f, fg, 2.0f);
            gfx_.strokeRound(makeRect(cx - 3.0f, cy - 8.0f, 11.0f, 10.0f), 2.2f, fg, 2.0f);
        } else {
            gfx_.strokeRound(makeRect(cx - 7.0f, cy - 7.0f, 14.0f, 14.0f), 2.6f, fg, 2.1f);
        }
        break;
    case 4:
        gfx_.line(cx - 6.5f, cy - 6.5f, cx + 6.5f, cy + 6.5f, fg, 2.3f);
        gfx_.line(cx + 6.5f, cy - 6.5f, cx - 6.5f, cy + 6.5f, fg, 2.3f);
        break;
    default:
        break;
    }
}

// ===========================================================================
// Shared drawing helpers
// ===========================================================================
void App::drawPanel(const ui::Rect& r, float radius, float shadow) {
    if (shadow > 0.0f) {
        gfx_.fillRound(r.offset(0.0f, 7.0f * shadow), radius, ui::hex(0x153A30, 0.13f * shadow));
        gfx_.fillRound(r.offset(0.0f, 2.0f * shadow), radius, ui::hex(0x153A30, 0.10f * shadow));
    }
    gfx_.fillRound(r, radius, kCream);
    gfx_.strokeRound(r.inset(0.8f), radius - 0.8f, ui::hex(0xFFFFFF, 0.90f), 1.6f);
}

void App::drawPill(const ui::Rect& r, const std::wstring& text, float px, ui::Color bg, ui::Color fg,
                   DWRITE_FONT_WEIGHT weight) {
    gfx_.fillRound(r, r.h() * 0.5f, bg);
    gfx_.text(text, r, px, fg, weight, ui::Align::Center, ui::VAlign::Middle);
}

void App::drawStar(float cx, float cy, float radius, ui::Color fill, float rotationDeg) {
    starShape(gfx_, cx, cy, radius, fill, rotationDeg);
}

void App::drawStarIcon(float cx, float cy, float radius, int filled, bool dim) {
    const ui::Color c = filled > 0 ? (dim ? ui::withAlpha(kGold, 0.55f) : kGold) : ui::hex(0xDCE6E0);
    drawStar(cx, cy, radius, c);
}

void App::drawLock(float cx, float cy, float size, ui::Color color) {
    const float w = size * 0.86f;
    const float sh = size * 0.32f;
    gfx_.arc(cx, cy - size * 0.10f, w * 0.30f, 180.0f, 180.0f, color, size * 0.13f);
    gfx_.line(cx - w * 0.30f, cy - size * 0.10f, cx - w * 0.30f, cy + size * 0.04f, color, size * 0.13f);
    gfx_.line(cx + w * 0.30f, cy - size * 0.10f, cx + w * 0.30f, cy + size * 0.04f, color, size * 0.13f);
    const Rect body{cx - w * 0.5f, cy - sh * 0.10f, cx + w * 0.5f, cy + size * 0.48f};
    gfx_.fillRound(body, size * 0.14f, color);
    gfx_.circle(cx, cy + sh * 0.55f, size * 0.082f, ui::withAlpha(ui::hex(0x000000), 0.28f * color.a));
    gfx_.line(cx, cy + sh * 0.62f, cx, cy + sh * 1.18f, ui::withAlpha(ui::hex(0x000000), 0.28f * color.a), size * 0.075f);
}

void App::drawMusicIcon(float cx, float cy, float size, ui::Color color) {
    const float s = size;
    gfx_.ellipse(cx - s * 0.22f, cy + s * 0.27f, s * 0.19f, s * 0.14f, color);
    gfx_.ellipse(cx + s * 0.21f, cy + s * 0.16f, s * 0.19f, s * 0.14f, color);
    gfx_.line(cx - s * 0.045f, cy + s * 0.25f, cx - s * 0.045f, cy - s * 0.28f, color, s * 0.09f);
    gfx_.line(cx + s * 0.385f, cy + s * 0.14f, cx + s * 0.385f, cy - s * 0.39f, color, s * 0.09f);
    D2D1_POINT_2F beam[4] = {pt(cx - s * 0.08f, cy - s * 0.30f), pt(cx + s * 0.42f, cy - s * 0.42f),
                             pt(cx + s * 0.42f, cy - s * 0.25f), pt(cx - s * 0.08f, cy - s * 0.13f)};
    gfx_.polygon(beam, 4, color, true);
}

void App::drawSfxIcon(float cx, float cy, float size, ui::Color color) {
    const float s = size;
    D2D1_POINT_2F sp[6] = {pt(cx - s * 0.44f, cy - s * 0.14f), pt(cx - s * 0.20f, cy - s * 0.14f),
                           pt(cx + s * 0.06f, cy - s * 0.37f), pt(cx + s * 0.06f, cy + s * 0.37f),
                           pt(cx - s * 0.20f, cy + s * 0.14f), pt(cx - s * 0.44f, cy + s * 0.14f)};
    gfx_.polygon(sp, 6, color, true);
    gfx_.arc(cx + s * 0.08f, cy, s * 0.28f, -48.0f, 96.0f, color, std::max(1.6f, s * 0.10f));
    gfx_.arc(cx + s * 0.08f, cy, s * 0.46f, -48.0f, 96.0f, color, std::max(1.6f, s * 0.10f));
}

std::wstring App::formatNumber(int value) const {
    const bool neg = value < 0;
    std::wstring s = std::to_wstring(neg ? -value : value);
    std::wstring out;
    const int n = static_cast<int>(s.size());
    for (int i = 0; i < n; ++i) {
        if (i > 0 && (n - i) % 3 == 0) out.push_back(L',');
        out.push_back(s[static_cast<size_t>(i)]);
    }
    return neg ? L"-" + out : out;
}

int App::remainingCrates() const {
    if (!engine_) return 0;
    int n = 0;
    for (const game::Tile& t : engine_->board()) if (t.isCrate()) ++n;
    return n;
}

void App::drawButton(int id, const ui::Rect& r, const std::wstring& label, int style, bool enabled,
                     const std::wstring& badge, float fontSize) {
    (void)badge;
    const bool hover = enabled && hoverHit_ == id;
    const bool pressed = hover && pressedHit_ == id;
    const Rect rr = pressed ? r.offset(0.0f, 1.5f) : r;
    const float radius = std::min(17.0f, r.h() * 0.34f);

    ui::Color fill, textColor, border;
    float borderW = 0.0f;
    bool shadow = false;
    if (!enabled) {
        fill = ui::hex(0xE9EFEB);
        textColor = ui::hex(0xA6B5AE);
        border = ui::hex(0xDCE6E0);
        borderW = 1.2f;
    } else if (style == 1) {
        fill = pressed ? kAccentDark : (hover ? ui::hex(0x45BA88) : kAccent);
        textColor = ui::hex(0xFFFFFF);
        border = ui::hex(0xFFFFFF, 0.24f);
        borderW = 1.2f;
        shadow = true;
    } else if (style == 2) {
        fill = pressed ? ui::hex(0xDCEFE5) : (hover ? ui::hex(0xEAF7F0) : ui::hex(0xF4FBF7));
        textColor = kAccentDark;
        border = ui::withAlpha(kAccent, hover ? 0.65f : 0.38f);
        borderW = 1.5f;
    } else if (style == 4) {
        fill = pressed ? ui::hex(0xF5DDB0) : (hover ? ui::hex(0xFCEBCB) : ui::hex(0xFBF1DC));
        textColor = ui::hex(0x84560F);
        border = ui::hex(0xE9B658, 0.65f);
        borderW = 1.4f;
    } else {
        fill = pressed ? ui::hex(0xE5EEE8) : (hover ? ui::hex(0xF3F8F4) : kCream);
        textColor = kInk;
        border = ui::hex(0xD7E4DD);
        borderW = 1.3f;
    }
    if (shadow) gfx_.fillRound(rr.offset(0.0f, 3.0f), radius, ui::hex(0x1F6B4E, 0.30f));
    gfx_.fillRound(rr, radius, fill);
    if (borderW > 0.0f) gfx_.strokeRound(rr.inset(borderW * 0.5f), radius - borderW * 0.5f, border, borderW);
    gfx_.text(label, Rect{rr.l + 6.0f, rr.t, rr.r - 6.0f, rr.b}, fontSize, textColor,
              DWRITE_FONT_WEIGHT_BOLD, ui::Align::Center, ui::VAlign::Middle);
    addHit(id, r, enabled);
}

void App::drawIconButton(int id, const ui::Rect& r, const std::wstring& label, int style, bool enabled,
                         const std::wstring& sub) {
    const bool hover = enabled && hoverHit_ == id;
    const bool pressed = hover && pressedHit_ == id;
    const Rect rr = pressed ? r.offset(0.0f, 1.5f) : r;
    const float radius = std::min(15.0f, r.h() * 0.32f);

    ui::Color fill, textColor, subColor, border;
    float borderW = 0.0f;
    bool shadow = false;
    if (!enabled) {
        fill = ui::hex(0xE9EFEB);
        textColor = ui::hex(0xA6B5AE);
        subColor = ui::hex(0xB7C4BE);
        border = ui::hex(0xDCE6E0);
        borderW = 1.2f;
    } else if (style == 1) {
        fill = pressed ? kAccentDark : (hover ? ui::hex(0x45BA88) : kAccent);
        textColor = ui::hex(0xFFFFFF);
        subColor = ui::hex(0xFFFFFF, 0.78f);
        border = ui::hex(0xFFFFFF, 0.24f);
        borderW = 1.2f;
        shadow = true;
    } else if (style == 2) {
        fill = pressed ? ui::hex(0xDCEFE5) : (hover ? ui::hex(0xEAF7F0) : ui::hex(0xF4FBF7));
        textColor = kAccentDark;
        subColor = ui::withAlpha(kAccentDark, 0.72f);
        border = ui::withAlpha(kAccent, hover ? 0.65f : 0.40f);
        borderW = 1.5f;
    } else {
        fill = pressed ? ui::hex(0xE5EEE8) : (hover ? ui::hex(0xF3F8F4) : kCream);
        textColor = kInk;
        subColor = kMuted;
        border = ui::hex(0xD7E4DD);
        borderW = 1.3f;
    }
    if (shadow) gfx_.fillRound(rr.offset(0.0f, 3.0f), radius, ui::hex(0x1F6B4E, 0.28f));
    gfx_.fillRound(rr, radius, fill);
    if (borderW > 0.0f) gfx_.strokeRound(rr.inset(borderW * 0.5f), radius - borderW * 0.5f, border, borderW);

    if (sub.empty()) {
        gfx_.text(label, Rect{rr.l + 4.0f, rr.t, rr.r - 4.0f, rr.b}, 15.0f, textColor,
                  DWRITE_FONT_WEIGHT_BOLD, ui::Align::Center, ui::VAlign::Middle);
    } else {
        const float h = rr.h();
        gfx_.text(label, Rect{rr.l + 4.0f, rr.t + h * 0.10f, rr.r - 4.0f, rr.t + h * 0.60f}, 15.0f, textColor,
                  DWRITE_FONT_WEIGHT_BOLD, ui::Align::Center, ui::VAlign::Middle);
        gfx_.text(sub, Rect{rr.l + 4.0f, rr.t + h * 0.56f, rr.r - 4.0f, rr.b - h * 0.07f}, 10.5f, subColor,
                  DWRITE_FONT_WEIGHT_BOLD, ui::Align::Center, ui::VAlign::Middle);
    }
    addHit(id, r, enabled);
}

// ===========================================================================
// Toast
// ===========================================================================
void App::drawToast(const Layout& lay) {
    if (toastTime_ <= 0.0f || toastText_.empty()) return;
    const float t = 1.0f - toastTime_ / std::max(0.01f, toastDuration_);
    const float alpha = std::min(clamp01(t / 0.10f), clamp01(toastTime_ / 0.22f));
    if (alpha <= 0.01f) return;
    const float px = 14.0f;
    const float tw = gfx_.textWidth(toastText_, px, DWRITE_FONT_WEIGHT_BOLD);
    const float w = std::min(lay.W - 32.0f, tw + 46.0f);
    const float h = 38.0f;
    const Rect r{(lay.W - w) * 0.5f, kTitleBarH + 20.0f, (lay.W + w) * 0.5f, kTitleBarH + 20.0f + h};
    gfx_.fillRound(r.offset(0.0f, 3.0f), h * 0.5f, ui::hex(0x102E26, 0.20f * alpha));
    gfx_.fillRound(r, h * 0.5f, ui::hex(0x224D41, 0.93f * alpha));
    gfx_.strokeRound(r.inset(0.8f), h * 0.5f - 0.8f, ui::hex(0xFFE9A8, 0.35f * alpha), 1.2f);
    gfx_.text(toastText_, r.inset(12.0f, 0.0f), px, ui::hex(0xFFF9E6, alpha), DWRITE_FONT_WEIGHT_BOLD,
              ui::Align::Center, ui::VAlign::Middle);
}

} // namespace app
