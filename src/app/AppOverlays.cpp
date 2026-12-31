// SPDX-License-Identifier: MIT
// AnimalPop modal overlays: pause menu, illustrated help sheet and results.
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

D2D1_POINT_2F pt(float x, float y) { return D2D1::Point2F(x, y); }

void closeGlyph(ui::Graphics& g, float cx, float cy, float size, ui::Color c, float width) {
    g.line(cx - size * 0.5f, cy - size * 0.5f, cx + size * 0.5f, cy + size * 0.5f, c, width);
    g.line(cx + size * 0.5f, cy - size * 0.5f, cx - size * 0.5f, cy + size * 0.5f, c, width);
}

void modalHeader(ui::Graphics& g, const Rect& panel, float cx, float cy, float radius, bool win, int avatarResource) {
    g.circle(cx, cy, radius + 7.0f, win ? ui::hex(0xFFE9AE, 0.42f) : ui::hex(0xD7E6DF, 0.55f));
    g.circle(cx, cy, radius, win ? ui::hex(0xFFF3D2) : ui::hex(0xEDF5F0));
    g.ring(cx, cy, radius - 1.0f, win ? ui::hex(0xF3BE4E, 0.60f) : ui::hex(0xBED4CA, 0.75f), 2.0f);
    if (win) {
        // Five-point star with a smaller bright star on top.
        D2D1_POINT_2F pts[10];
        for (int i = 0; i < 10; ++i) {
            const float a = (-90.0f + 36.0f * static_cast<float>(i)) * 3.1415926535f / 180.0f;
            const float rr = (i % 2 == 0) ? radius * 0.62f : radius * 0.29f;
            pts[i] = pt(cx + std::cos(a) * rr, cy + 1.0f + std::sin(a) * rr);
        }
        g.polygon(pts, 10, kGold, true);
        g.polygon(pts, 10, ui::hex(0xFFE7A0, 0.26f), true);
    } else {
        const float img = radius * 1.18f;
        g.image(avatarResource, makeRect(cx - img * 0.5f, cy - img * 0.5f, img, img), 1.0f);
    }
    (void)panel;
}

// Small rounded badge used in the help sheet.
void helpBadge(ui::Graphics& g, float cx, float cy, float size, ui::Color fill, const std::wstring& glyph) {
    (void)g;
    (void)cx;
    (void)cy;
    (void)size;
    (void)fill;
    (void)glyph;
}

} // namespace

// ===========================================================================
// Overlay dispatcher
// ===========================================================================
void App::drawOverlays(const Layout& lay) {
    if (overlay_ == Overlay::None) return;
    const float fade = easeOutCubic(clamp01(overlayTime_ / 0.20f));
    gfx_.fillRect(makeRect(0.0f, 0.0f, lay.W, lay.H), ui::hex(0x0C2A22, 0.50f * fade));
    // Blocks every control underneath. Pause / Help close on backdrop click,
    // Result ignores clicks outside its modal (see activateHit).
    addHit(HitOverlayBackdrop, makeRect(0.0f, 0.0f, lay.W, lay.H), true);

    if (overlay_ == Overlay::Pause) drawPauseOverlay(lay);
    else if (overlay_ == Overlay::Help) drawHelpOverlay(lay);
    else if (overlay_ == Overlay::Result) drawResultOverlay(lay);
}

// ===========================================================================
// Pause
// ===========================================================================
void App::drawPauseOverlay(const Layout& lay) {
    const float slide = (1.0f - easeOutCubic(clamp01(overlayTime_ / 0.24f))) * 18.0f;
    const float panelW = std::min(420.0f, lay.W - 36.0f);
    const float panelH = 392.0f;
    const float contentCy = kTitleBarH + (lay.H - kTitleBarH) * 0.5f;
    const Rect panel{lay.W * 0.5f - panelW * 0.5f, contentCy - panelH * 0.5f + slide, lay.W * 0.5f + panelW * 0.5f,
                     contentCy + panelH * 0.5f + slide};
    drawPanel(panel, 26.0f, 1.15f);

    const float pad = 24.0f;
    const float x = panel.l + pad;
    const float w = panel.w() - pad * 2.0f;
    float y = panel.t + 22.0f;

    // Pause badge.
    const float ir = 23.0f;
    gfx_.circle(panel.cx(), y + ir, ir + 5.0f, ui::hex(0xDFF3E7, 0.80f));
    gfx_.circle(panel.cx(), y + ir, ir, kAccent);
    gfx_.fillRound(makeRect(panel.cx() - 8.5f, y + ir - 10.0f, 6.0f, 20.0f), 2.6f, ui::hex(0xFFFFFF));
    gfx_.fillRound(makeRect(panel.cx() + 2.5f, y + ir - 10.0f, 6.0f, 20.0f), 2.6f, ui::hex(0xFFFFFF));
    y += ir * 2.0f + 12.0f;

    gfx_.text(L"游戏暂停", makeRect(x, y, w, 34.0f), 27.0f, kInk, DWRITE_FONT_WEIGHT_BOLD, ui::Align::Center,
              ui::VAlign::Middle);
    y += 35.0f;

    std::wstring sub = L"第 " + std::to_wstring(levelIndex_ + 1) + L" 关";
    if (engine_) {
        sub += L" · " + std::wstring(engine_->level().chapterName);
        sub += L" · 剩余 " + std::to_wstring(engine_->movesLeft()) + L" 步";
    }
    gfx_.text(sub, makeRect(x, y, w, 20.0f), 12.5f, ui::withAlpha(kMuted, 0.98f), DWRITE_FONT_WEIGHT_BOLD,
              ui::Align::Center, ui::VAlign::Middle);
    y += 22.0f + 16.0f;

    const float btnH = 48.0f, gap = 10.0f;
    drawButton(HitPauseResume, makeRect(x, y, w, btnH), L"继续游戏", 1, true, L"", 17.0f);
    y += btnH + gap;
    drawButton(HitPauseRestart, makeRect(x, y, w, btnH - 2.0f), L"重新开始本关", 3, true, L"", 15.0f);
    y += btnH - 2.0f + gap;
    drawButton(HitPauseHelp, makeRect(x, y, w, btnH - 2.0f), L"玩法说明", 2, true, L"", 15.0f);
    y += btnH - 2.0f + gap;
    drawButton(HitPauseHome, makeRect(x, y, w, btnH - 2.0f), L"返回首页", 3, true, L"", 15.0f);
}

// ===========================================================================
// Help
// ===========================================================================
void App::drawHelpOverlay(const Layout& lay) {
    const float slide = (1.0f - easeOutCubic(clamp01(overlayTime_ / 0.24f))) * 18.0f;
    const float panelW = std::min(830.0f, lay.W - 32.0f);
    const float panelH = std::min(610.0f, lay.H - 70.0f);
    const float contentCy = kTitleBarH + (lay.H - kTitleBarH) * 0.5f;
    const Rect panel{lay.W * 0.5f - panelW * 0.5f, contentCy - panelH * 0.5f + slide, lay.W * 0.5f + panelW * 0.5f,
                     contentCy + panelH * 0.5f + slide};
    drawPanel(panel, 26.0f, 1.15f);

    const float padX = std::clamp(panelW * 0.034f, 18.0f, 28.0f);
    const float padY = std::clamp(panelH * 0.040f, 16.0f, 24.0f);
    const float innerL = panel.l + padX;
    const float innerR = panel.r - padX;
    const float innerW = innerR - innerL;
    const float bottom = panel.b - padY;
    float top = panel.t + padY;

    // ---- Header ----------------------------------------------------------
    const float headerH = 38.0f;
    gfx_.text(L"玩法说明", makeRect(innerL, top - 1.0f, innerW - 52.0f, headerH), 24.0f, kInk,
              DWRITE_FONT_WEIGHT_BOLD, ui::Align::Left, ui::VAlign::Middle);
    const Rect closeR{innerR - 36.0f, top + 1.0f, innerR, top + 37.0f};
    {
        const bool hover = hoverHit_ == HitHelpClose;
        const bool pressed = hover && pressedHit_ == HitHelpClose;
        const Rect rr = pressed ? closeR.offset(0.0f, 1.0f) : closeR;
        gfx_.fillRound(rr, 11.0f, hover ? ui::hex(0xEEF6F1) : ui::hex(0xF7FAF7));
        gfx_.strokeRound(rr.inset(0.7f), 10.3f, ui::hex(0xDCE8E1), 1.2f);
        closeGlyph(gfx_, rr.cx(), rr.cy(), 10.0f, hover ? kInk : kMuted, 2.2f);
        addHit(HitHelpClose, closeR, true);
    }
    top += headerH + 4.0f;

    // ---- Intro -----------------------------------------------------------
    const float introPx = panelW < 700.0f ? 12.2f : 13.2f;
    const float introH = introPx * 1.52f * 2.0f + 4.0f;
    gfx_.text(L"交换相邻的两只动物，让 3 只或更多同种动物连成一线即可消除。在有限步数内达到目标分数就能过关，连锁消除会带来更高的连击倍率！",
              makeRect(innerL, top, innerW, introH), introPx, ui::withAlpha(kInk, 0.82f), DWRITE_FONT_WEIGHT_NORMAL,
              ui::Align::Left, ui::VAlign::Top, true);
    top += introH + 5.0f;

    // ---- Vertical budget -------------------------------------------------
    const float labelH = 21.0f;
    const float footerH = 40.0f;
    const float rem = bottom - top;
    const float avail = std::max(120.0f, rem - labelH * 2.0f - 20.0f - footerH);
    const float superH = std::clamp(avail * 0.50f, 92.0f, 132.0f);
    const float obsH = std::clamp(avail * 0.36f, 62.0f, 104.0f);
    const float tipsH = std::clamp(avail * 0.14f, 30.0f, 44.0f);
    const float used = superH + obsH + tipsH;
    const float baseGap = 8.0f;
    const float extraGap = std::clamp((avail - used) / 5.0f, 0.0f, 16.0f);

    auto sectionLabel = [&](const std::wstring& text, float y) {
        gfx_.fillRound(makeRect(innerL, y + 4.0f, 4.0f, labelH - 8.0f), 2.0f, kAccent);
        gfx_.text(text, makeRect(innerL + 11.0f, y, innerW - 11.0f, labelH), 14.0f, kInk,
                  DWRITE_FONT_WEIGHT_BOLD, ui::Align::Left, ui::VAlign::Middle);
    };

    // ---- Super animals ---------------------------------------------------
    sectionLabel(L"超级动物：连成特定形状就会诞生", top);
    top += labelH;

    struct SuperCard {
        const wchar_t* title;
        const wchar_t* desc;
        ui::Color badgeBg;
        game::Special first;
        game::Special second;
    };
    const SuperCard supers[4] = {
        {L"火箭", L"横 / 竖 4 连生成\n清空整行或整列", ui::hex(0xFFF1DE), game::Special::RowRocket, game::Special::ColRocket},
        {L"炸弹", L"L / T 形消除生成\n炸掉周围 3×3 范围", ui::hex(0xF2ECFD), game::Special::Bomb, game::Special::None},
        {L"彩虹", L"5 连生成\n清除全场同种动物", ui::hex(0xFFF7DC), game::Special::Rainbow, game::Special::None},
        {L"闪电", L"2×2 方形生成\n清除两条对角线", ui::hex(0xE5F4FF), game::Special::Lightning, game::Special::None},
    };
    const float gap = 9.0f;
    const float cardW = (innerW - gap * 3.0f) / 4.0f;
    for (int i = 0; i < 4; ++i) {
        const Rect r{innerL + static_cast<float>(i) * (cardW + gap), top,
                     innerL + static_cast<float>(i) * (cardW + gap) + cardW, top + superH};
        gfx_.fillRound(r.offset(0.0f, 3.0f), 16.0f, ui::hex(0x1A4437, 0.08f));
        gfx_.fillRound(r, 16.0f, ui::hex(0xF8FBF8));
        gfx_.strokeRound(r.inset(0.8f), 15.2f, ui::withAlpha(kAccent, 0.20f), 1.3f);
        // Soft tinted circle behind the badges.
        const float iconR = std::clamp(superH * 0.105f, 9.5f, 14.0f);
        const float haloR = iconR * 1.80f;
        const float iconCy = r.t + 6.0f + haloR;
        gfx_.circle(r.cx(), iconCy, haloR, ui::withAlpha(supers[i].badgeBg, 0.94f));
        gfx_.ring(r.cx(), iconCy, haloR - 1.0f, ui::hex(0xFFFFFF, 0.72f), 1.4f);

        // drawSpecialBadge places its circular badge at (cx + half*0.62, cy + half*0.62),
        // so shift the anchor to put the badge exactly where we want it.
        auto badgeAt = [&](game::Special sp, float bx, float by, float half) {
            drawSpecialBadge(sp, bx - half * 0.62f, by - half * 0.62f, half, 1.0f, now_);
        };
        if (supers[i].second != game::Special::None) {
            const float half = iconR * 1.70f;
            const float dx = iconR * 0.76f;
            badgeAt(supers[i].first, r.cx() - dx, iconCy, half);
            badgeAt(supers[i].second, r.cx() + dx, iconCy, half);
        } else {
            badgeAt(supers[i].first, r.cx(), iconCy, iconR * 2.12f);
        }

        const float titleTop = iconCy + haloR + 4.0f;
        const float titleH = 20.0f;
        gfx_.text(supers[i].title, makeRect(r.l + 6.0f, titleTop, cardW - 12.0f, titleH), 13.5f, kInk,
                  DWRITE_FONT_WEIGHT_BOLD, ui::Align::Center, ui::VAlign::Middle);
        const float descTop = titleTop + titleH - 2.0f;
        gfx_.text(supers[i].desc, makeRect(r.l + 7.0f, descTop, cardW - 14.0f, r.b - descTop - 4.0f),
                  panelW < 700.0f ? 10.0f : 11.0f, ui::withAlpha(kMuted, 0.98f), DWRITE_FONT_WEIGHT_NORMAL,
                  ui::Align::Center, ui::VAlign::Top, true);
    }
    top += superH + baseGap + extraGap;

    // ---- Obstacles -------------------------------------------------------
    sectionLabel(L"障碍物：先看清再落子", top);
    top += labelH;

    struct ObsCard {
        const wchar_t* title;
        const wchar_t* desc;
        ui::Color tint;
        bool crate;
    };
    const ObsCard obs[2] = {
        {L"木箱（可摧毁）", L"被相邻的消除波及时破裂，也会被火箭、炸弹等爆炸摧毁；木箱会挡住掉落，先炸掉它才能让下面的动物落上来。", ui::hex(0xFBF3E4), true},
        {L"岩石（不可摧毁）", L"无法交换、消除或炸毁，会一直挡住去路；想办法利用它周围的动物制造连锁，绕开岩石完成目标。", ui::hex(0xEEF2F6), false},
    };
    const float obsGap = 10.0f;
    const float obsW = (innerW - obsGap) * 0.5f;
    for (int i = 0; i < 2; ++i) {
        const Rect r{innerL + static_cast<float>(i) * (obsW + obsGap), top,
                     innerL + static_cast<float>(i) * (obsW + obsGap) + obsW, top + obsH};
        gfx_.fillRound(r.offset(0.0f, 3.0f), 16.0f, ui::hex(0x1A4437, 0.08f));
        gfx_.fillRound(r, 16.0f, ui::hex(0xF8FBF8));
        gfx_.strokeRound(r.inset(0.8f), 15.2f, ui::hex(0xE0EBE5), 1.3f);

        const float iconS = std::clamp(obsH * 0.50f, 34.0f, 50.0f);
        const float slot = iconS + 18.0f;
        const Rect tintR{r.l + 10.0f, r.cy() - slot * 0.5f, r.l + 10.0f + slot, r.cy() + slot * 0.5f};
        gfx_.fillRound(tintR, 13.0f, obs[i].tint);
        if (obs[i].crate) drawCrate(tintR.cx(), tintR.cy(), iconS, 1.0f, 0.0f);
        else drawStone(tintR.cx(), tintR.cy(), iconS * 1.06f, 1.0f);

        const float tx = tintR.r + 11.0f;
        const float tw = r.r - 11.0f - tx;
        const float titleH = 21.0f;
        gfx_.text(obs[i].title, makeRect(tx, r.t + 9.0f, tw, titleH), 13.8f, kInk, DWRITE_FONT_WEIGHT_BOLD,
                  ui::Align::Left, ui::VAlign::Middle);
        const float descTop = r.t + 9.0f + titleH;
        gfx_.text(obs[i].desc, makeRect(tx, descTop, tw, r.b - descTop - 7.0f),
                  panelW < 700.0f ? 10.5f : 11.3f, ui::withAlpha(kMuted, 0.98f), DWRITE_FONT_WEIGHT_NORMAL,
                  ui::Align::Left, ui::VAlign::Top, true);
    }
    top += obsH + baseGap + extraGap;

    // ---- Controls / tips strip ------------------------------------------
    {
        const Rect r{innerL, top, innerR, top + tipsH};
        gfx_.fillRound(r, 13.0f, ui::hex(0xECF7F1));
        gfx_.strokeRound(r.inset(0.7f), 12.3f, ui::withAlpha(kAccent, 0.22f), 1.2f);
        const std::wstring tip = L"操作：点击或拖动相邻动物交换 · H 提示 · R 重排（每关 2 次，不耗步数） · Esc 暂停";
        gfx_.text(tip, r.inset(12.0f, 0.0f), panelW < 700.0f ? 10.8f : 11.8f, kAccentDark,
                  DWRITE_FONT_WEIGHT_BOLD, ui::Align::Center, ui::VAlign::Middle);
    }

    // ---- Footer ----------------------------------------------------------
    const float btnW = 136.0f;
    const Rect okR{innerR - btnW, bottom - footerH, innerR, bottom};
    gfx_.text(L"祝你玩得开心，早日集齐 300 颗星星！",
              makeRect(innerL, bottom - footerH, innerW - btnW - 12.0f, footerH), 11.5f,
              ui::withAlpha(kMuted, 0.95f), DWRITE_FONT_WEIGHT_NORMAL, ui::Align::Left, ui::VAlign::Middle);
    drawButton(HitHelpClose, okR, L"知道了", 1, true, L"", 15.0f);
}

// ===========================================================================
// Result
// ===========================================================================
void App::drawResultOverlay(const Layout& lay) {
    const float slide = (1.0f - easeOutCubic(clamp01(overlayTime_ / 0.26f))) * 20.0f;
    const float panelW = std::min(540.0f, lay.W - 36.0f);
    const float panelH = std::min(560.0f, lay.H - 76.0f);
    const float contentCy = kTitleBarH + (lay.H - kTitleBarH) * 0.5f;
    const Rect panel{lay.W * 0.5f - panelW * 0.5f, contentCy - panelH * 0.5f + slide, lay.W * 0.5f + panelW * 0.5f,
                     contentCy + panelH * 0.5f + slide};
    drawPanel(panel, 28.0f, 1.2f);

    // Soft colored glow along the top inside edge.
    if (resultWon_) {
        gfx_.fillRound(makeRect(panel.cx() - panelW * 0.30f, panel.t + 4.0f, panelW * 0.60f, 46.0f), 23.0f,
                       ui::hex(0xFFE7A6, 0.20f));
    }

    const float pad = std::clamp(panelW * 0.050f, 20.0f, 28.0f);
    const float x = panel.l + pad;
    const float w = panel.w() - pad * 2.0f;
    float y = panel.t + pad - 4.0f;

    // ---- Header icon + title --------------------------------------------
    const float ir = 25.0f;
    modalHeader(gfx_, panel, panel.cx(), y + ir, ir, resultWon_, IDR_AVATAR_PANDA);
    y += ir * 2.0f + 7.0f;

    const std::wstring levelName = L"第 " + std::to_wstring(levelIndex_ + 1) + L" 关";
    const game::LevelDef& def = engine_ ? engine_->level() : game::levels()[0];
    std::wstring title = resultWon_ ? L"过关成功！" : L"差一点点！";
    if (resultAllClear_) title = L"全部通关！";
    gfx_.text(title, makeRect(x, y, w, 36.0f), 28.0f, resultWon_ ? kInk : ui::hex(0x60443A),
              DWRITE_FONT_WEIGHT_BOLD, ui::Align::Center, ui::VAlign::Middle);
    y += 36.0f;

    std::wstring sub = levelName + L" · " + def.chapterName;
    if (resultWon_) sub += L" · 完成";
    gfx_.text(sub, makeRect(x, y, w, 20.0f), 12.5f, ui::withAlpha(kMuted, 0.98f), DWRITE_FONT_WEIGHT_BOLD,
              ui::Align::Center, ui::VAlign::Middle);
    y += 22.0f;

    // ---- Score card ------------------------------------------------------
    const float cardH = std::clamp(panelH * 0.155f, 68.0f, 86.0f);
    {
        const Rect sc{x, y, x + w, y + cardH};
        gfx_.fillRound(sc, 18.0f, resultWon_ ? ui::hex(0xEEF8F2) : ui::hex(0xF4F7F5));
        gfx_.strokeRound(sc.inset(0.8f), 17.2f, resultWon_ ? ui::withAlpha(kAccent, 0.22f) : ui::hex(0xDCE6E1), 1.3f);
        const float sx = sc.l + 16.0f;
        gfx_.text(L"本关得分", makeRect(sx, sc.t + 9.0f, 160.0f, 16.0f), 11.2f, kMuted, DWRITE_FONT_WEIGHT_BOLD,
                  ui::Align::Left, ui::VAlign::Middle);
        const float scorePx = std::clamp(cardH * 0.39f, 26.0f, 35.0f);
        gfx_.text(formatNumber(resultScore_), makeRect(sx, sc.t + 23.0f, sc.w() * 0.58f, cardH - 27.0f),
                  scorePx, resultWon_ ? kInk : ui::hex(0x5A4A42), DWRITE_FONT_WEIGHT_BOLD, ui::Align::Left,
                  ui::VAlign::Middle);

        // Right side: new-record pill or previous best, target underneath.
        const float rx = sc.r - 16.0f;
        if (resultNewBest_) {
            const std::wstring pillText = L"新纪录！";
            const float pw = gfx_.textWidth(pillText, 11.5f, DWRITE_FONT_WEIGHT_BOLD) + 24.0f;
            drawPill(makeRect(rx - pw, sc.t + 10.0f, pw, 22.0f), pillText, 11.5f, ui::hex(0xFFF0C9),
                     ui::hex(0xB06D0E), DWRITE_FONT_WEIGHT_BOLD);
        } else {
            gfx_.text(L"最佳 " + formatNumber(resultBestBefore_), makeRect(sc.cx(), sc.t + 10.0f, sc.w() * 0.5f - 16.0f, 20.0f),
                      11.2f, ui::withAlpha(kMuted, 0.96f), DWRITE_FONT_WEIGHT_BOLD, ui::Align::Right, ui::VAlign::Middle);
        }
        const int target = engine_ ? engine_->target() : 0;
        gfx_.text(L"目标 " + formatNumber(target), makeRect(sc.cx(), sc.t + 34.0f, sc.w() * 0.5f - 16.0f, 19.0f),
                  11.5f, resultWon_ ? kAccentDark : ui::hex(0x9A6A56), DWRITE_FONT_WEIGHT_BOLD, ui::Align::Right,
                  ui::VAlign::Middle);
    }
    y += cardH + 8.0f;

    // ---- Stars (revealed one by one with a chime) ------------------------
    const float starR = std::clamp(panelH * 0.068f, 25.0f, 34.0f);
    const float starCy = y + starR + 5.0f;
    const float spacing = starR * 2.62f;
    for (int i = 0; i < 3; ++i) {
        const float cx = panel.cx() + static_cast<float>(i - 1) * spacing;
        const bool earn = resultWon_ && i < resultStars_;
        if (resultWon_) {
            const float at = 0.42f + 0.30f * static_cast<float>(i);
            const float st = clamp01((overlayTime_ - at) / 0.24f);
            if (st <= 0.0f) {
                drawStar(cx, starCy, starR * 0.82f, ui::hex(0xDDE7E1));
            } else {
                const float sc = easeOutBack(st);
                if (earn) {
                    gfx_.circle(cx, starCy, starR * 1.02f * sc, ui::hex(0xFFD35C, 0.22f * st));
                    drawStar(cx, starCy, starR * sc, kGold);
                    drawStar(cx, starCy - starR * 0.06f, starR * 0.48f * sc, ui::hex(0xFFE9A8));
                } else {
                    drawStar(cx, starCy, starR * 0.85f * sc, ui::hex(0xD9E3DD));
                }
            }
        } else {
            drawStar(cx, starCy, starR * 0.85f, ui::hex(0xD9E3DD));
        }
    }
    y += starR * 2.0f + 11.0f;

    // ---- Info line -------------------------------------------------------
    std::wstring info;
    ui::Color infoColor = ui::withAlpha(kMuted, 0.98f);
    if (resultWon_) {
        infoColor = kAccentDark;
        if (resultAllClear_) {
            info = L"恭喜完成全部 100 关，你就是消消乐大师！";
        } else {
            const int nextNo = std::min(game::kLevelCount, levelIndex_ + 2);
            if (resultStars_ > resultPrevStars_ && resultNewBest_) {
                info = L"新纪录！星级提升，第 " + std::to_wstring(nextNo) + L" 关已解锁";
            } else if (resultStars_ > resultPrevStars_) {
                info = L"星级提升！第 " + std::to_wstring(nextNo) + L" 关已解锁";
            } else if (resultNewBest_) {
                info = L"新纪录！第 " + std::to_wstring(nextNo) + L" 关已解锁";
            } else {
                info = L"第 " + std::to_wstring(nextNo) + L" 关已解锁，继续加油！";
            }
        }
    } else {
        const int target = engine_ ? engine_->target() : 0;
        infoColor = kCoralDark;
        if (resultScore_ >= target) {
            info = L"得分已达标，但步数用完啦，再试一次吧！";
        } else {
            info = L"距离目标还差 " + formatNumber(std::max(0, target - resultScore_)) + L" 分，再试一次吧！";
        }
    }
    gfx_.text(info, makeRect(x, y, w, 20.0f), 12.5f, infoColor, DWRITE_FONT_WEIGHT_BOLD, ui::Align::Center,
              ui::VAlign::Middle);

    // ---- Buttons pinned to the bottom -----------------------------------
    const float secH = 40.0f, priH = 48.0f, bgap = 8.0f;
    const float secY = panel.b - pad - secH;
    const float priY = secY - bgap - priH;
    const float halfW = (w - 10.0f) * 0.5f;

    std::wstring primary, secondary, tertiary;
    const bool last = levelIndex_ + 1 >= game::kLevelCount;
    if (resultWon_) {
        primary = last ? L"返回选关" : L"下一关";
        secondary = L"再玩一次";
        tertiary = last ? L"返回首页" : L"选择关卡";
    } else {
        primary = L"再试一次";
        secondary = L"选择关卡";
        tertiary = L"返回首页";
    }
    drawButton(HitResultPrimary, makeRect(x, priY, w, priH), primary, 1, true, L"", 17.0f);
    drawButton(HitResultSecondary, makeRect(x, secY, halfW, secH), secondary, 3, true, L"", 14.5f);
    drawButton(HitResultTertiary, makeRect(x + halfW + 10.0f, secY, halfW, secH), tertiary, 3, true, L"", 14.5f);
}

} // namespace app
