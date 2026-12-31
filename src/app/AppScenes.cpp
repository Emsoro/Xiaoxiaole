// SPDX-License-Identifier: MIT
// AnimalPop scenes: animated home screen and the 10-chapter / 100-level map.
#include "app/App.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "app/Theme.h"
#include "resource.h"

namespace app {

using namespace theme;
using ui::Rect;
using ui::makeRect;

namespace {

void drawChevron(ui::Graphics& g, float cx, float cy, float size, bool right, ui::Color color, float width) {
    const float s = right ? 1.0f : -1.0f;
    g.line(cx - size * 0.28f * s, cy - size * 0.46f, cx + size * 0.28f * s, cy, color, width);
    g.line(cx + size * 0.28f * s, cy, cx - size * 0.28f * s, cy + size * 0.46f, color, width);
}

void drawLockTiny(ui::Graphics& g, float cx, float cy, float size, ui::Color color) {
    g.arc(cx, cy - size * 0.10f, size * 0.27f, 180.0f, 180.0f, color, size * 0.13f);
    g.line(cx - size * 0.27f, cy - size * 0.10f, cx - size * 0.27f, cy + size * 0.04f, color, size * 0.13f);
    g.line(cx + size * 0.27f, cy - size * 0.10f, cx + size * 0.27f, cy + size * 0.04f, color, size * 0.13f);
    g.fillRound(makeRect(cx - size * 0.44f, cy - size * 0.04f, size * 0.88f, size * 0.56f), size * 0.14f, color);
    g.circle(cx, cy + size * 0.16f, size * 0.085f, ui::withAlpha(ui::hex(0x000000), 0.26f * color.a));
}

void drawTinyWood(ui::Graphics& g, float cx, float cy, float size, float alpha) {
    const float s = size;
    g.fillRound(makeRect(cx - s * 0.5f, cy - s * 0.5f, s, s), s * 0.22f, ui::withAlpha(kWood, alpha));
    g.strokeRound(makeRect(cx - s * 0.5f, cy - s * 0.5f, s, s), s * 0.22f, ui::withAlpha(kWoodDark, alpha), 1.6f);
    g.line(cx - s * 0.36f, cy, cx + s * 0.36f, cy, ui::withAlpha(kWoodDark, 0.65f * alpha), 1.6f);
    g.line(cx - s * 0.30f, cy - s * 0.30f, cx + s * 0.30f, cy + s * 0.30f, ui::withAlpha(kWoodDark, 0.7f * alpha), 1.7f);
    g.line(cx + s * 0.30f, cy - s * 0.30f, cx - s * 0.30f, cy + s * 0.30f, ui::withAlpha(kWoodDark, 0.7f * alpha), 1.7f);
}

void drawTinyStone(ui::Graphics& g, float cx, float cy, float size, float alpha) {
    const float s = size * 0.52f;
    D2D1_POINT_2F pts[7] = {D2D1::Point2F(cx - s * 0.86f, cy + s * 0.64f), D2D1::Point2F(cx - s * 0.92f, cy - s * 0.18f),
                            D2D1::Point2F(cx - s * 0.48f, cy - s * 0.82f), D2D1::Point2F(cx + s * 0.22f, cy - s * 0.98f),
                            D2D1::Point2F(cx + s * 0.86f, cy - s * 0.40f), D2D1::Point2F(cx + s * 0.92f, cy + s * 0.38f),
                            D2D1::Point2F(cx + s * 0.40f, cy + s * 0.80f)};
    g.polygon(pts, 7, ui::withAlpha(kStone, alpha), true);
    g.polyline(pts, 7, ui::withAlpha(kStoneDark, alpha), 1.5f, true);
}

// Draws the shared round menu card of the home screen.
void drawHomeMenuCard(App& app, ui::Graphics& g, const Rect& card, bool wide, int unlocked, int totalStars,
                      int levelStars, int levelCount, int activeLevelNumber) {
    (void)levelStars;
    (void)activeLevelNumber;
    const float pad = wide ? 26.0f : 16.0f;
    const float x = card.l + pad;
    const float w = card.w() - pad * 2.0f;

    const int cur = std::clamp(unlocked, 1, levelCount);
    const bool fresh = unlocked <= 1 && totalStars == 0;
    const game::LevelDef& def = game::levels()[static_cast<size_t>(cur - 1)];
    const std::wstring heading = fresh ? L"开始冒险" : (L"继续第 " + std::to_wstring(cur) + L" 关");
    const float headingPx = wide ? 28.0f : 21.0f;
    const float headingH = headingPx * 1.3f;
    const std::wstring tag = fresh ? std::wstring(L"100 个关卡，10 个章节，和小动物一起出发！")
                                   : (std::wstring(def.chapterName) + L" · " + def.tagline);
    const float tagPx = wide ? 13.0f : 12.0f;
    const float tagH = tagPx * 1.5f;
    const float rowPx = wide ? 13.5f : 12.0f;
    const float barH = wide ? 10.0f : 8.0f;
    const float primaryH = wide ? 54.0f : 44.0f;
    const float secH = wide ? 46.0f : 38.0f;
    const float gapY = wide ? 12.0f : 8.0f;
    const float needed = headingH + tagH + gapY + 21.0f + barH + gapY + primaryH + gapY + secH;
    float y = card.t + std::max(pad, (card.h() - needed) * 0.5f);

    g.text(heading, makeRect(x, y, w, headingH), headingPx, kInk, DWRITE_FONT_WEIGHT_BOLD,
           ui::Align::Left, ui::VAlign::Top);
    y += headingH;

    g.text(tag, makeRect(x, y, w, tagH), tagPx, kMuted, DWRITE_FONT_WEIGHT_NORMAL,
           ui::Align::Left, ui::VAlign::Middle);
    y += tagH + gapY;

    // Adventure progress.
    const std::wstring progLabel = L"冒险进度  " + std::to_wstring(cur) + L" / " + std::to_wstring(levelCount) + L" 关";
    g.text(progLabel, makeRect(x, y, w * 0.62f, 20.0f), rowPx, kMuted, DWRITE_FONT_WEIGHT_BOLD,
           ui::Align::Left, ui::VAlign::Middle);
    g.text(L"★ " + std::to_wstring(totalStars) + L" / " + std::to_wstring(levelCount * 3),
           makeRect(x + w * 0.5f, y, w * 0.5f, 20.0f), rowPx, kGoldDeep, DWRITE_FONT_WEIGHT_BOLD,
           ui::Align::Right, ui::VAlign::Middle);
    y += 21.0f;
    const Rect bar{x, y, x + w, y + barH};
    g.fillRound(bar, barH * 0.5f, ui::hex(0xE4EEE8));
    const float frac = static_cast<float>(cur) / static_cast<float>(levelCount);
    const float fillW = std::max(barH, w * frac);
    g.fillRound(makeRect(x, y, fillW, barH), barH * 0.5f, kAccent);
    y += barH + gapY;

    // Primary CTA.
    const std::wstring primaryLabel = fresh ? L"开始游戏" : (L"继续第 " + std::to_wstring(cur) + L" 关");
    app.drawButtonFromScene(HitHomePlay, makeRect(x, y, w, primaryH), primaryLabel, 1, true, L"", wide ? 18.0f : 16.0f);
    y += primaryH + gapY;

    // Secondary row.
    const float gap = 10.0f;
    const float halfW = (w - gap) * 0.5f;
    app.drawButtonFromScene(HitHomeLevels, makeRect(x, y, halfW, secH), L"选择关卡", 2, true, L"", wide ? 15.0f : 14.0f);
    app.drawButtonFromScene(HitHomeHelp, makeRect(x + halfW + gap, y, halfW, secH), L"玩法说明", 3, true, L"", wide ? 15.0f : 14.0f);
}

} // namespace

// Small forwarding wrappers so the anonymous-namespace card helper can call the
// private App drawing helpers without making them public.
void App::drawButtonFromScene(int id, const ui::Rect& r, const std::wstring& label, int style, bool enabled,
                              const std::wstring& badge, float fontSize) {
    drawButton(id, r, label, style, enabled, badge, fontSize);
}

// ===========================================================================
// Home
// ===========================================================================
void App::drawHome(const Layout& lay) {
    ui::Graphics& g = gfx_;
    const Rect C = lay.content;
    const float W = C.w(), H = C.h();
    const float time = now_;
    const int total = totalStars(profile_.stars, 0, game::kLevelCount);
    const bool wide = W >= 760.0f && H >= 470.0f && W / std::max(1.0f, H) >= 1.20f;

    if (wide) {
        const float padX = std::clamp(W * 0.035f, 20.0f, 46.0f);
        const float cardW = std::clamp(W * 0.36f, 360.0f, 432.0f);
        const float cardH = std::min(456.0f, H - 36.0f);
        const Rect card{C.r - padX - cardW, C.t + (H - cardH) * 0.5f, C.r - padX, C.t + (H + cardH) * 0.5f};

        // ---- hero (left) ----
        const float leftX = padX;
        const float leftW = card.l - 24.0f - leftX;
        if (leftW > 200.0f) {
            const float bubble = std::clamp(leftW / 9.4f, 42.0f, 80.0f);
            const float step = (leftW - bubble) / 7.0f;
            const float titlePx = std::clamp(leftW * 0.112f, 42.0f, 64.0f);
            const float subPx = leftW > 520.0f ? 17.0f : 14.5f;
            const float badgeH = 30.0f;
            const float titleH = titlePx * 1.22f;
            const float subH = subPx * 1.5f;
            const float rowH = bubble + 32.0f;
            const float totalH = badgeH + 14.0f + titleH + 4.0f + subH + 22.0f + rowH;
            float y = C.t + std::max(16.0f, (H - totalH) * 0.5f);

            const std::wstring badgeText = L"森林消除冒险 · 100 关";
            const float bw = g.textWidth(badgeText, 13.0f, DWRITE_FONT_WEIGHT_BOLD) + 34.0f;
            drawPill(makeRect(leftX, y, bw, badgeH), badgeText, 13.0f, ui::hex(0xFFFDF6, 0.82f),
                     kAccentDark, DWRITE_FONT_WEIGHT_BOLD);
            y += badgeH + 14.0f;

            g.text(L"动物消消乐", makeRect(leftX - 2.0f, y, leftW + 10.0f, titleH), titlePx, kInk,
                   DWRITE_FONT_WEIGHT_BOLD, ui::Align::Left, ui::VAlign::Middle);
            y += titleH + 4.0f;

            g.text(L"和 8 只小动物一起，交换、连击，闯过 100 个关卡！", makeRect(leftX, y, leftW + 10.0f, subH),
                   subPx, ui::withAlpha(kInk, 0.78f), DWRITE_FONT_WEIGHT_NORMAL, ui::Align::Left, ui::VAlign::Middle);
            y += subH + 22.0f;

            const float rowTop = y;
            for (int i = 0; i < game::kNumKinds; ++i) {
                const float bob = std::sin(time * 1.35f + static_cast<float>(i) * 0.85f) * 4.0f;
                const float cx = leftX + step * static_cast<float>(i) + bubble * 0.5f;
                const float cy = rowTop + bubble * 0.5f + bob + ((i % 2 == 0) ? -2.0f : 3.0f);
                const float r = bubble * 0.5f;
                g.ellipse(cx, rowTop + bubble + 3.0f, r * 0.86f, r * 0.22f, ui::hex(0x173E33, 0.10f));
                g.circle(cx, cy, r, ui::hex(0xFFFDF6, 0.95f));
                g.ring(cx, cy, r - 1.5f, ui::hex(0xFFFFFF, 0.95f), 3.0f);
                g.ring(cx, cy, r - 4.0f, ui::withAlpha(animal(i).edge, 0.75f), 2.2f);
                const float img = bubble * 0.84f;
                g.image(animal(i).avatarResource, makeRect(cx - img * 0.5f, cy - img * 0.5f, img, img), 1.0f);
                g.text(animal(i).name, makeRect(cx - step * 0.5f, rowTop + bubble + 9.0f, step, 18.0f), 11.5f,
                       ui::withAlpha(kInk, 0.72f), DWRITE_FONT_WEIGHT_BOLD, ui::Align::Center, ui::VAlign::Middle);
            }
            y += rowH;
        }

        drawPanel(card, 28.0f, 1.15f);
        drawHomeMenuCard(*this, gfx_, card, true, profile_.unlocked, total, 0, game::kLevelCount, profile_.unlocked);
        return;
    }

    // ---- narrow / stacked layout ----
    const float padX = std::clamp(W * 0.04f, 18.0f, 40.0f);
    const float titlePx = std::clamp(W * 0.080f, 36.0f, 52.0f);
    const float badgeH = 26.0f;
    float y = C.t + 10.0f;
    {
        const std::wstring t = L"森林消除冒险 · 100 关";
        const float bw = g.textWidth(t, 12.5f, DWRITE_FONT_WEIGHT_BOLD) + 32.0f;
        drawPill(makeRect((W - bw) * 0.5f, y, bw, badgeH), t, 12.5f,
                 ui::hex(0xFFFDF6, 0.82f), kAccentDark, DWRITE_FONT_WEIGHT_BOLD);
    }
    y += badgeH + 5.0f;
    {
        const float th = titlePx * 1.16f;
        g.text(L"动物消消乐", makeRect(0.0f, y, W, th), titlePx, kInk, DWRITE_FONT_WEIGHT_BOLD,
               ui::Align::Center, ui::VAlign::Middle);
        y += th;
    }
    {
        const float subPx = W < 700.0f ? 13.0f : 14.5f;
        g.text(L"和 8 只小动物一起，交换、连击，闯过 100 个关卡！", makeRect(padX, y, W - padX * 2.0f, 22.0f),
               subPx, ui::withAlpha(kInk, 0.78f), DWRITE_FONT_WEIGHT_NORMAL, ui::Align::Center, ui::VAlign::Middle);
        y += 24.0f;
    }

    // Avatar bubble row.
    const float innerW = W - padX * 2.0f;
    const float bubble = std::clamp((innerW - 7.0f * 8.0f) / 8.0f, 40.0f, 60.0f);
    const float gap = std::clamp((innerW - bubble * 8.0f) / 7.0f, 4.0f, 16.0f);
    const float rowW = bubble * 8.0f + gap * 7.0f;
    const float rowX = (W - rowW) * 0.5f;
    for (int i = 0; i < game::kNumKinds; ++i) {
        const float bob = std::sin(time * 1.5f + static_cast<float>(i) * 0.8f) * 3.0f;
        const float cx = rowX + bubble * 0.5f + static_cast<float>(i) * (bubble + gap);
        const float cy = y + bubble * 0.5f + 4.0f + bob;
        const float r = bubble * 0.5f;
        g.ellipse(cx, y + bubble + 4.0f, r * 0.84f, r * 0.20f, ui::hex(0x173E33, 0.10f));
        g.circle(cx, cy, r, ui::hex(0xFFFDF6, 0.95f));
        g.ring(cx, cy, r - 1.3f, ui::hex(0xFFFFFF, 0.95f), 2.6f);
        g.ring(cx, cy, r - 3.6f, ui::withAlpha(animal(i).edge, 0.75f), 2.0f);
        const float img = bubble * 0.84f;
        g.image(animal(i).avatarResource, makeRect(cx - img * 0.5f, cy - img * 0.5f, img, img), 1.0f);
    }
    y += bubble + 16.0f;

    // Menu card fills the remaining height.
    const float cardW = std::min(W - padX * 2.0f, 620.0f);
    const float cardX = (W - cardW) * 0.5f;
    const float cardBottom = C.b - 8.0f;
    const float cardTop = std::min(y, cardBottom - 200.0f);
    const Rect card{cardX, cardTop, cardX + cardW, cardBottom};
    drawPanel(card, 24.0f, 1.0f);
    drawHomeMenuCard(*this, gfx_, card, false, profile_.unlocked, total, 0, game::kLevelCount, profile_.unlocked);
}

// ===========================================================================
// Level select
// ===========================================================================
void App::drawLevelSelect(const Layout& lay) {
    const Rect C = lay.content;
    const float W = lay.W;
    const float time = now_;
    const float padX = std::clamp(W * 0.028f, 12.0f, 32.0f);
    const float headerY = C.t + std::clamp(C.h() * 0.025f, 10.0f, 20.0f);
    const bool compact = W < 820.0f || C.h() < 560.0f;
    const float headerH = compact ? 44.0f : 48.0f;

    // Back button.
    const float backSize = compact ? 40.0f : 44.0f;
    const Rect backR{padX, headerY, padX + backSize, headerY + backSize};
    {
        const int id = HitSelectBack;
        const bool hover = hoverHit_ == id;
        const bool pressed = hover && pressedHit_ == id;
        const Rect rr = pressed ? backR.offset(0.0f, 1.5f) : backR;
        gfx_.fillRound(rr.offset(0.0f, 3.0f), 14.0f, ui::hex(0x173E33, hover ? 0.16f : 0.10f));
        gfx_.fillRound(rr, 14.0f, hover ? ui::hex(0xFFFFFF, 0.96f) : ui::hex(0xFFFDF6, 0.92f));
        gfx_.strokeRound(rr.inset(0.7f), 13.3f, ui::hex(0xFFFFFF, 0.85f), 1.4f);
        drawChevron(gfx_, rr.cx() - 1.0f, rr.cy(), 13.0f, false, kInk, 2.4f);
        addHit(id, backR, true);
    }

    // Heading.
    const float titlePx = compact ? 22.0f : 26.0f;
    const float titleX = backR.r + 12.0f;
    gfx_.text(L"选择关卡", makeRect(titleX, headerY - 3.0f, 230.0f, titlePx * 1.25f), titlePx, kInk,
              DWRITE_FONT_WEIGHT_BOLD, ui::Align::Left, ui::VAlign::Middle);
    gfx_.text(compact ? L"10 个章节 · 100 个关卡" : L"10 个章节 · 100 个关卡，逐关解锁，收集全部星星",
              makeRect(titleX, headerY + titlePx * 0.92f, W * 0.5f, 18.0f), compact ? 11.5f : 12.5f,
              ui::withAlpha(kMuted, 0.95f), DWRITE_FONT_WEIGHT_NORMAL, ui::Align::Left, ui::VAlign::Middle);

    const int total = totalStars(profile_.stars, 0, game::kLevelCount);
    const float rightW = compact ? 190.0f : 230.0f;
    gfx_.text(L"已解锁 " + std::to_wstring(profile_.unlocked) + L" / " + std::to_wstring(game::kLevelCount) + L" 关",
              makeRect(W - padX - rightW, headerY + 1.0f, rightW, 23.0f), compact ? 13.0f : 14.5f, kInk,
              DWRITE_FONT_WEIGHT_BOLD, ui::Align::Right, ui::VAlign::Middle);
    gfx_.text(L"★ " + std::to_wstring(total) + L" / " + std::to_wstring(game::kLevelCount * 3),
              makeRect(W - padX - rightW, headerY + 23.0f, rightW, 20.0f), compact ? 12.0f : 13.0f, kGoldDeep,
              DWRITE_FONT_WEIGHT_BOLD, ui::Align::Right, ui::VAlign::Middle);

    // Panel card.
    const float panelTop = headerY + headerH + 8.0f;
    const float panelBottom = C.b - std::clamp(C.h() * 0.018f, 8.0f, 14.0f);
    const Rect panel{padX, panelTop, W - padX, panelBottom};
    drawPanel(panel, compact ? 20.0f : 24.0f, 1.0f);

    const float innerPad = std::clamp(panel.w() * 0.018f, 12.0f, 22.0f);
    const float ix = panel.l + innerPad;
    const float iw = panel.w() - innerPad * 2.0f;
    const float bottom = panel.b - innerPad;
    float y = panel.t + innerPad;

    const int chapter = std::clamp(selectChapter_, 0, game::kChapterCount - 1);

    // Chapter tabs with previous / next arrows.
    const float tabH = panel.h() > 500.0f ? 34.0f : 28.0f;
    const float arrowW = tabH;
    const float arrowGap = 6.0f;
    const Rect prevR{ix, y, ix + arrowW, y + tabH};
    const Rect nextR{ix + iw - arrowW, y, ix + iw, y + tabH};
    auto drawArrow = [&](const Rect& r, bool right, bool enabled, int id) {
        const bool hover = enabled && hoverHit_ == id;
        const bool pressed = hover && pressedHit_ == id;
        const Rect rr = pressed ? r.offset(0.0f, 1.0f) : r;
        gfx_.fillRound(rr, 10.0f, enabled ? (hover ? ui::hex(0xFFFFFF) : ui::hex(0xF7FAF7)) : ui::hex(0xEDF1EE));
        gfx_.strokeRound(rr.inset(0.7f), 9.3f, ui::hex(0xDCE7E1), 1.2f);
        drawChevron(gfx_, rr.cx(), rr.cy(), tabH * 0.36f, right,
                    enabled ? kInk : ui::hex(0xB5C3BC), 2.1f);
        addHit(id, r, enabled);
    };
    drawArrow(prevR, false, chapter > 0, HitSelectPrev);
    drawArrow(nextR, true, chapter < game::kChapterCount - 1, HitSelectNext);

    const float tabsX = prevR.r + arrowGap;
    const float tabsW = nextR.l - arrowGap - tabsX;
    const float tabGap = std::clamp(iw * 0.006f, 3.0f, 8.0f);
    const float tabW = (tabsW - tabGap * 9.0f) / 10.0f;
    for (int c = 0; c < game::kChapterCount; ++c) {
        const Rect r{tabsX + static_cast<float>(c) * (tabW + tabGap), y,
                     tabsX + static_cast<float>(c) * (tabW + tabGap) + tabW, y + tabH};
        const int id = HitSelectChapterBase + c;
        const bool active = c == chapter;
        const bool hover = hoverHit_ == id;
        const bool pressed = hover && pressedHit_ == id;
        const Rect rr = pressed ? r.offset(0.0f, 1.0f) : r;
        const bool chapterDone = totalStars(profile_.stars, c * game::kLevelsPerChapter,
                                            (c + 1) * game::kLevelsPerChapter) == game::kLevelsPerChapter * 3;
        const bool chapterOpen = profile_.unlocked > c * game::kLevelsPerChapter;
        ui::Color bg, fg;
        if (active) {
            bg = kAccent;
            fg = ui::hex(0xFFFFFF);
        } else if (chapterOpen) {
            bg = hover ? ui::hex(0xE3F4EB) : ui::hex(0xECF7F1);
            fg = kAccentDark;
        } else {
            bg = hover ? ui::hex(0xF1F5F2) : ui::hex(0xF5F7F5);
            fg = kFaint;
        }
        gfx_.fillRound(rr, 10.0f, bg);
        if (!active) gfx_.strokeRound(rr.inset(0.7f), 9.3f, ui::withAlpha(chapterOpen ? kAccent : ui::hex(0xCFDAD4), 0.28f), 1.1f);
        const float numPx = tabH > 30.0f ? 14.0f : 12.5f;
        gfx_.text(std::to_wstring(c + 1), rr, numPx, fg, DWRITE_FONT_WEIGHT_BOLD, ui::Align::Center, ui::VAlign::Middle);
        if (chapterDone) {
            drawStar(rr.r - 10.0f, rr.t + 9.0f, 4.2f, active ? ui::hex(0xFFE27A) : kGold);
        } else if (chapterOpen && !active) {
            gfx_.circle(rr.r - 9.0f, rr.t + 9.0f, 2.3f, ui::withAlpha(kAccent, 0.65f));
        }
        addHit(id, r, true);
    }
    y += tabH + (compact ? 8.0f : 12.0f);

    // Chapter heading.
    const int chapterFirst = chapter * game::kLevelsPerChapter;
    const int chapterStars = totalStars(profile_.stars, chapterFirst, chapterFirst + game::kLevelsPerChapter);
    const std::wstring chTitle = L"第 " + std::to_wstring(chapter + 1) + L" 章 · " + game::chapterNames()[static_cast<size_t>(chapter)];
    const float chPx = compact ? 19.0f : 22.0f;
    gfx_.text(chTitle, makeRect(ix, y, iw * 0.68f, chPx * 1.3f), chPx, kInk, DWRITE_FONT_WEIGHT_BOLD,
              ui::Align::Left, ui::VAlign::Middle);
    gfx_.text(L"本章 ★ " + std::to_wstring(chapterStars) + L" / 30", makeRect(ix + iw * 0.60f, y, iw * 0.40f, chPx * 1.3f),
              compact ? 12.5f : 13.5f, kGoldDeep, DWRITE_FONT_WEIGHT_BOLD, ui::Align::Right, ui::VAlign::Middle);
    y += chPx * 1.28f;
    const std::wstring tagline = game::levels()[static_cast<size_t>(chapterFirst)].tagline;
    gfx_.text(tagline, makeRect(ix, y, iw, compact ? 17.0f : 20.0f), compact ? 11.5f : 12.5f,
              ui::withAlpha(kMuted, 0.95f), DWRITE_FONT_WEIGHT_NORMAL, ui::Align::Left, ui::VAlign::Middle);
    y += (compact ? 17.0f : 20.0f) + (compact ? 8.0f : 12.0f);

    // 5 x 2 level cards.
    const float gridH = bottom - y;
    const float gap = std::clamp(iw * 0.011f, 6.0f, 14.0f);
    const float cardW = (iw - gap * 4.0f) / 5.0f;
    const float cardH = (gridH - gap) / 2.0f;
    for (int j = 0; j < game::kLevelsPerChapter; ++j) {
        const int li = chapterFirst + j;
        const int col = j % 5, row = j / 5;
        const Rect card{ix + static_cast<float>(col) * (cardW + gap), y + static_cast<float>(row) * (cardH + gap),
                        ix + static_cast<float>(col) * (cardW + gap) + cardW,
                        y + static_cast<float>(row) * (cardH + gap) + cardH};
        const int id = HitSelectLevelBase + li;
        const bool hover = hoverHit_ == id;
        const bool pressed = hover && pressedHit_ == id;
        const Rect rr = pressed ? card.offset(0.0f, 1.5f) : card;
        const bool unlocked = (li + 1) <= profile_.unlocked;
        const bool current = (li + 1) == profile_.unlocked;
        const bool locked = !unlocked;
        const int stars = profile_.stars[static_cast<size_t>(li)];
        const game::LevelDef& def = game::levels()[static_cast<size_t>(li)];

        const float radius = std::min(18.0f, cardH * 0.13f);
        if (!locked) {
            gfx_.fillRound(rr.offset(0.0f, 4.0f), radius, ui::hex(0x173E33, 0.10f));
        }
        ui::Color fill, border;
        float borderW = 1.3f;
        if (locked) {
            fill = ui::hex(0xEBF0ED, 0.88f);
            border = ui::hex(0xFFFFFF, 0.45f);
            borderW = 1.2f;
        } else if (current) {
            fill = ui::hex(0xF1FBF5);
            border = kAccent;
            borderW = 2.4f;
        } else {
            fill = kCream;
            border = ui::withAlpha(kAccent, hover ? 0.65f : 0.28f);
            borderW = 1.5f;
        }
        if (hover && !locked) {
            fill = ui::mix(fill, ui::hex(0xFFFFFF), 0.45f);
            if (!current) border = ui::withAlpha(kAccent, 0.75f);
        }
        if (current) {
            const float pulse = 0.20f + 0.12f * std::sin(time * 3.0f);
            gfx_.strokeRound(rr.inset(-3.5f), radius + 3.5f, ui::withAlpha(kAccent, pulse), 2.0f);
        }
        gfx_.fillRound(rr, radius, fill);
        gfx_.strokeRound(rr.inset(borderW * 0.5f), radius - borderW * 0.5f, border, borderW);

        const float pad = std::clamp(cardW * 0.10f, 8.0f, 15.0f);
        const float numPx = std::clamp(cardH * 0.17f, 21.0f, 34.0f);
        const std::wstring num = (li + 1 < 10 ? L"0" : L"") + std::to_wstring(li + 1);
        const ui::Color numColor = locked ? ui::hex(0xA6B5AE) : (current ? kAccentDark : kInk);
        gfx_.text(num, makeRect(rr.l + pad, rr.t + pad * 0.55f, cardW - pad * 1.6f, numPx * 1.25f), numPx, numColor,
                  DWRITE_FONT_WEIGHT_BOLD, ui::Align::Left, ui::VAlign::Middle);

        if (locked) {
            drawLockTiny(gfx_, rr.r - pad - 8.0f, rr.t + pad + 10.0f, std::clamp(cardH * 0.10f, 14.0f, 19.0f),
                         ui::hex(0x9BAEA5));
        } else if (current) {
            const float pillW = std::clamp(cardW * 0.32f, 44.0f, 58.0f);
            const float pillH = 20.0f;
            const Rect pr{rr.r - pad - pillW, rr.t + pad * 0.6f, rr.r - pad, rr.t + pad * 0.6f + pillH};
            drawPill(pr, L"进行中", std::clamp(cardH * 0.058f, 9.5f, 11.0f), ui::withAlpha(kAccent, 0.16f), kAccentDark);
        }

        // Bottom-up: stars, target, obstacles.
        const float starR = std::clamp(cardW * 0.062f, 7.5f, 12.5f);
        const float starCy = rr.b - pad * 0.78f - starR;
        for (int k = 0; k < 3; ++k) {
            const float sx = rr.cx() + static_cast<float>(k - 1) * (starR * 2.42f);
            const bool earned = !locked && k < stars;
            const ui::Color sc = earned ? (k < stars ? kGold : ui::hex(0xDCE6E0)) : ui::hex(0xD7E1DC);
            drawStar(sx, starCy, earned && hover ? starR * 1.06f : starR, sc);
        }
        const float targetPx = std::clamp(cardH * 0.064f, 10.5f, 13.0f);
        const float targetY = starCy - starR - targetPx * 1.6f - 4.0f;
        gfx_.text(L"目标 " + formatNumber(def.target), makeRect(rr.l + pad, targetY, cardW - pad * 2.0f, targetPx * 1.5f),
                  targetPx, locked ? ui::hex(0xA6B5AE) : ui::withAlpha(kMuted, 0.95f), DWRITE_FONT_WEIGHT_BOLD,
                  ui::Align::Left, ui::VAlign::Middle);

        const float obsSize = std::clamp(cardH * 0.075f, 11.5f, 15.0f);
        const float obsY = targetY - obsSize - 7.0f;
        if (def.crates > 0 || def.stones > 0) {
            float ox = rr.l + pad;
            const float oa = locked ? 0.45f : 1.0f;
            if (def.crates > 0) {
                drawTinyWood(gfx_, ox + obsSize * 0.5f, obsY + obsSize * 0.5f, obsSize * 1.05f, oa);
                const std::wstring ct = std::to_wstring(def.crates);
                gfx_.text(ct, makeRect(ox + obsSize + 1.0f, obsY - 2.0f, 32.0f, obsSize + 4.0f),
                          std::clamp(cardH * 0.054f, 9.5f, 11.5f), locked ? ui::hex(0x9BAEA5) : ui::hex(0x8A5A2B),
                          DWRITE_FONT_WEIGHT_BOLD, ui::Align::Left, ui::VAlign::Middle);
                ox += obsSize + 22.0f;
            }
            if (def.stones > 0) {
                drawTinyStone(gfx_, ox + obsSize * 0.5f, obsY + obsSize * 0.5f, obsSize * 1.05f, oa);
                const std::wstring st = std::to_wstring(def.stones);
                gfx_.text(st, makeRect(ox + obsSize + 1.0f, obsY - 2.0f, 32.0f, obsSize + 4.0f),
                          std::clamp(cardH * 0.054f, 9.5f, 11.5f), locked ? ui::hex(0x9BAEA5) : ui::hex(0x56636D),
                          DWRITE_FONT_WEIGHT_BOLD, ui::Align::Left, ui::VAlign::Middle);
            }
        } else if (!locked) {
            const std::wstring kinds = std::to_wstring(def.kinds) + L" 种动物";
            gfx_.text(kinds, makeRect(rr.l + pad, obsY - 2.0f, cardW - pad * 2.0f, obsSize + 4.0f),
                      std::clamp(cardH * 0.056f, 9.5f, 12.0f), ui::withAlpha(kFaint, 0.95f), DWRITE_FONT_WEIGHT_NORMAL,
                      ui::Align::Left, ui::VAlign::Middle);
        }
        addHit(id, card, true);
    }
}

} // namespace app
