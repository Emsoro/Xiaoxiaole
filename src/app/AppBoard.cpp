// SPDX-License-Identifier: MIT
// AnimalPop in-game HUD (wide side panel / compact bars) and board rendering.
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

} // namespace

// ===========================================================================
// In-game scene
// ===========================================================================
void App::drawGame(const Layout& lay) {
    if (!engine_) return;
    if (lay.wide) drawWidePanel(lay, now_);
    else drawCompactBars(lay);
    drawBoard(lay, now_);
    drawBanner(lay.board, lay.cell);
    drawEffects(lay.board, lay.cell);
}

void App::drawWidePanel(const Layout& lay, float time) {
    (void)time;
    const Rect panel = lay.panel;

    const int score = engine_->score();
    const int target = engine_->target();
    const int star2 = engine_->star2();
    const int star3 = std::max(1, engine_->star3());
    const int stars = engine_->starsForScore(score);
    const int moves = engine_->movesLeft();

    const float pad = std::clamp(panel.w() * 0.075f, 12.0f, 18.0f);
    const float x = panel.l + pad;
    const float w = panel.w() - pad * 2.0f;

    // Score font metrics come first so the card can hug its content instead of
    // stretching over the whole column with dead space.
    const std::wstring scoreLabel = formatNumber(score);
    float bigPx = std::clamp(w * 0.30f, 34.0f, 46.0f);
    const float scoreTextW = gfx_.textWidth(scoreLabel, bigPx, DWRITE_FONT_WEIGHT_BOLD);
    if (scoreTextW > w) bigPx = std::max(20.0f, bigPx * w / scoreTextW);
    const float scoreH = bigPx * 1.12f;

    const float barH = 10.0f;
    const float btnH = 38.0f;
    const float moveH = 64.0f;
    const float contentH = pad + 30.0f + 18.0f + scoreH + 10.0f + barH + 16.0f + moveH + 12.0f + btnH + pad;
    const float cardTop = panel.t + std::max(0.0f, (panel.h() - contentH) * 0.5f);
    const Rect card{panel.l, cardTop, panel.r, cardTop + contentH};
    drawPanel(card, 22.0f, 1.0f);

    float y = card.t + pad;

    // One quiet line: level on the left, target on the right.
    gfx_.text(L"第 " + std::to_wstring(levelIndex_ + 1) + L" 关", makeRect(x, y, w * 0.5f, 20.0f), 13.5f, kAccentDark,
              DWRITE_FONT_WEIGHT_BOLD, ui::Align::Left, ui::VAlign::Middle);
    gfx_.text(L"目标 " + formatNumber(target), makeRect(x + w * 0.40f, y, w * 0.60f, 20.0f), 11.5f,
              ui::withAlpha(kMuted, 0.96f), DWRITE_FONT_WEIGHT_BOLD, ui::Align::Right, ui::VAlign::Middle);
    y += 30.0f;

    // Score, large and central.
    gfx_.text(L"得分", makeRect(x, y, w, 16.0f), 11.5f, kMuted, DWRITE_FONT_WEIGHT_BOLD, ui::Align::Left,
              ui::VAlign::Middle);
    y += 18.0f;
    gfx_.text(scoreLabel, makeRect(x, y, w, scoreH), bigPx, kInk, DWRITE_FONT_WEIGHT_BOLD, ui::Align::Left,
              ui::VAlign::Middle);
    y += scoreH + 10.0f;

    // Star progress: one bar with the three thresholds marked as stars.
    const float barCy = y + barH * 0.5f;
    const Rect bar{x, y, x + w, y + barH};
    gfx_.fillRound(bar, barH * 0.5f, ui::hex(0xDCE9E2));
    const float frac = clamp01(static_cast<float>(score) / static_cast<float>(star3));
    if (frac > 0.0f) {
        gfx_.fillRound(makeRect(x, y, std::max(barH, w * frac), barH), barH * 0.5f,
                       score >= target ? kAccent : ui::hex(0x74C7A2));
    }
    const int thresholds[3] = {target, star2, star3};
    const float starR = 8.0f;
    for (int k = 0; k < 3; ++k) {
        const float f = clamp01(static_cast<float>(thresholds[k]) / static_cast<float>(star3));
        const float sx = x + w * f;
        drawStar(sx, barCy, starR + 2.0f, ui::hex(0xFFFFFF));
        drawStar(sx, barCy, k < stars ? starR + 0.4f : starR - 1.0f, k < stars ? kGold : ui::hex(0xC9D8D0));
    }

    // Moves left: one compact tinted card, grouped with the controls at the bottom.
    const float moveY = card.b - pad - btnH - 12.0f - moveH;
    const Rect mv{x, moveY, x + w, moveY + moveH};
    gfx_.fillRound(mv, 16.0f, ui::hex(0xEEF8F2));
    gfx_.strokeRound(mv.inset(0.8f), 15.2f, ui::withAlpha(kAccent, 0.22f), 1.4f);
    gfx_.text(L"剩余步数", makeRect(mv.l + 12.0f, mv.t, mv.w() * 0.55f, moveH), 12.0f, kMuted,
              DWRITE_FONT_WEIGHT_BOLD, ui::Align::Left, ui::VAlign::Middle);
    gfx_.text(std::to_wstring(moves), makeRect(mv.l + mv.w() * 0.42f, mv.t, mv.w() * 0.58f - 14.0f, moveH), 30.0f,
              moves <= 5 ? kCoralDark : kAccentDark, DWRITE_FONT_WEIGHT_BOLD, ui::Align::Right, ui::VAlign::Middle);

    // Small controls pinned to the bottom of the card.
    const float gap = 4.0f;
    const float bx0 = card.l + 3.0f;
    const float bw = (card.w() - 6.0f - gap * 4.0f) / 5.0f;
    const float by = card.b - pad - btnH;
    const float fpx = std::clamp(bw * 0.28f, 10.5f, 12.5f);
    drawButton(HitGameHint, makeRect(bx0, by, bw, btnH), L"提示", 2, true, L"", fpx);
    drawButton(HitGameShuffle, makeRect(bx0 + (bw + gap), by, bw, btnH), L"重排", 4, true, L"", fpx);
    drawButton(HitGamePause, makeRect(bx0 + (bw + gap) * 2.0f, by, bw, btnH), L"暂停", 3, true, L"", fpx);
    drawButton(HitGameRestart, makeRect(bx0 + (bw + gap) * 3.0f, by, bw, btnH), L"重开", 3, true, L"", fpx);
    drawButton(HitGameHome, makeRect(bx0 + (bw + gap) * 4.0f, by, bw, btnH), L"首页", 3, true, L"", fpx);

    // Remaining manual shuffles as a tiny badge on the 重排 button.
    const int left = engine_->shufflesLeft();
    if (left > 0) {
        const float br = 9.0f;
        const float bx = bx0 + (bw + gap) + bw - 3.0f;
        const float byy = by + 3.0f;
        gfx_.circle(bx, byy, br, ui::hex(0xE7A93A));
        gfx_.ring(bx, byy, br - 0.6f, ui::hex(0xFFFFFF, 0.85f), 1.4f);
        gfx_.text(std::to_wstring(left), makeRect(bx - br, byy - br, br * 2.0f, br * 2.0f), 10.5f, ui::hex(0xFFFFFF),
                  DWRITE_FONT_WEIGHT_BOLD, ui::Align::Center, ui::VAlign::Middle);
    }
}

void App::drawCompactBars(const Layout& lay) {
    const int score = engine_->score();
    const int target = engine_->target();
    const int star2 = engine_->star2();
    const int star3 = std::max(1, engine_->star3());
    const int moves = engine_->movesLeft();

    // ---- Top status bar: level / score / moves ---------------------------
    const Rect bar = lay.topBar;
    drawPanel(bar, 18.0f, 0.65f);
    const float innerPadX = 14.0f;
    const float ix = bar.l + innerPadX, iw = bar.w() - innerPadX * 2.0f;

    const float leftW = std::clamp(iw * 0.21f, 86.0f, 150.0f);
    const float rightW = std::clamp(iw * 0.16f, 66.0f, 108.0f);

    gfx_.text(L"第 " + std::to_wstring(levelIndex_ + 1) + L" 关", makeRect(ix, bar.t + 7.0f, leftW, 28.0f), 18.0f, kInk,
              DWRITE_FONT_WEIGHT_BOLD, ui::Align::Left, ui::VAlign::Middle);
    gfx_.text(L"目标 " + formatNumber(target), makeRect(ix, bar.t + 35.0f, leftW + 6.0f, 16.0f), 11.0f,
              ui::withAlpha(kMuted, 0.95f), DWRITE_FONT_WEIGHT_BOLD, ui::Align::Left, ui::VAlign::Middle);

    const float rightX = ix + iw - rightW;
    gfx_.text(std::to_wstring(moves), makeRect(rightX, bar.t + 4.0f, rightW, 30.0f),
              std::clamp(bar.h() * 0.38f, 20.0f, 25.0f), moves <= 5 ? kCoralDark : kInk, DWRITE_FONT_WEIGHT_BOLD,
              ui::Align::Right, ui::VAlign::Middle);
    gfx_.text(L"剩余步数", makeRect(rightX, bar.t + 35.0f, rightW, 16.0f), 11.0f, ui::withAlpha(kMuted, 0.95f),
              DWRITE_FONT_WEIGHT_BOLD, ui::Align::Right, ui::VAlign::Middle);

    const float midX = ix + leftW + 12.0f;
    const float midW = std::max(80.0f, rightX - 12.0f - midX);
    const float scorePx = std::clamp(midW * 0.085f, 18.0f, 24.0f);
    gfx_.text(L"得分", makeRect(midX, bar.t + 7.0f, 34.0f, 24.0f), 11.0f, kMuted, DWRITE_FONT_WEIGHT_BOLD,
              ui::Align::Left, ui::VAlign::Middle);
    gfx_.text(formatNumber(score), makeRect(midX + 30.0f, bar.t + 5.0f, midW - 30.0f, 28.0f), scorePx, kInk,
              DWRITE_FONT_WEIGHT_BOLD, ui::Align::Left, ui::VAlign::Middle);

    const float barH = 8.0f;
    const float barCy = bar.t + 45.0f;
    const Rect pb{midX, barCy - barH * 0.5f, midX + midW, barCy + barH * 0.5f};
    gfx_.fillRound(pb, barH * 0.5f, ui::hex(0xDCE9E2));
    const float frac = clamp01(static_cast<float>(score) / static_cast<float>(star3));
    if (frac > 0.0f) {
        gfx_.fillRound(makeRect(pb.l, pb.t, std::max(barH, midW * frac), barH), barH * 0.5f,
                       score >= target ? kAccent : ui::hex(0x74C7A2));
    }
    const int thresholds[3] = {target, star2, star3};
    for (int k = 0; k < 3; ++k) {
        const float f = clamp01(static_cast<float>(thresholds[k]) / static_cast<float>(star3));
        gfx_.circle(pb.l + midW * f, barCy, 5.0f, ui::hex(0xFFFFFF));
        gfx_.circle(pb.l + midW * f, barCy, 3.3f, score >= thresholds[k] ? kGold : ui::hex(0xC9D8D0));
    }

    // ---- Bottom controls -------------------------------------------------
    const Rect bb = lay.bottomBar;
    const float gap = 6.0f;
    const float bw = (bb.w() - gap * 4.0f) / 5.0f;
    drawIconButton(HitGameHint, makeRect(bb.l, bb.t, bw, bb.h()), L"提示", 2, true, L"H");
    drawIconButton(HitGameShuffle, makeRect(bb.l + (bw + gap), bb.t, bw, bb.h()), L"重排", 4, true,
                   L"剩 " + std::to_wstring(engine_->shufflesLeft()) + L" 次");
    drawIconButton(HitGamePause, makeRect(bb.l + (bw + gap) * 2.0f, bb.t, bw, bb.h()), L"暂停", 3, true, L"Esc");
    drawIconButton(HitGameRestart, makeRect(bb.l + (bw + gap) * 3.0f, bb.t, bw, bb.h()), L"重开", 3, true, L"");
    drawIconButton(HitGameHome, makeRect(bb.l + (bw + gap) * 4.0f, bb.t, bw, bb.h()), L"首页", 3, true, L"");
}

// ===========================================================================
// Board
// ===========================================================================
void App::drawBoard(const Layout& lay, float time) {
    if (!engine_) return;
    float ox = 0.0f, oy = 0.0f;
    if (shakeTime_ > 0.0f && shakeDuration_ > 0.0f) {
        const float k = clamp01(shakeTime_ / shakeDuration_);
        ox = std::sin(now_ * 73.0f) * shakeMag_ * k;
        oy = std::cos(now_ * 59.0f) * shakeMag_ * 0.65f * k;
    }
    const Rect board = lay.board.offset(ox, oy);
    const float cell = lay.cell;

    // Drop shadow + base slab.
    gfx_.fillRound(board.offset(0.0f, cell * 0.18f), cell * 0.36f, ui::hex(0x143F34, 0.20f));
    gfx_.fillRound(board.offset(0.0f, cell * 0.07f), cell * 0.35f, ui::hex(0x143F34, 0.22f));
    gfx_.fillRoundGradient(board, cell * 0.30f, ui::hex(0x1E4658), ui::hex(0x183B4C), ui::hex(0x112B39), 0.5f);
    gfx_.strokeRound(board.inset(1.4f), cell * 0.29f, ui::hex(0xFFFFFF, 0.14f), 2.0f);

    // Static glossy slab per cell: the board's own grid background. It stays put
    // while tiles slide, fall and burst over it, like the reference games.
    // Slabs fill their cell edge-to-edge so the grid reads as one surface.
    const float ts = cell;
    const float tr = ts * 0.17f;
    auto slabRect = [&](int idx) {
        const float x = board.l + static_cast<float>(game::colOf(idx)) * cell;
        const float y = board.t + static_cast<float>(game::rowOf(idx)) * cell;
        return Rect{x, y, x + ts, y + ts};
    };
    for (int i = 0; i < game::kCells; ++i) {
        const Rect slab = slabRect(i);
        const bool alt = ((game::rowOf(i) + game::colOf(i)) & 1) != 0;
        // Raised navy tile with a soft checker shift and glossy top light.
        if (alt) {
            gfx_.fillRoundGradient(slab, tr, ui::hex(0x33648A), ui::hex(0x25506C), ui::hex(0x18374D), 0.5f);
        } else {
            gfx_.fillRoundGradient(slab, tr, ui::hex(0x2E5C80), ui::hex(0x214962), ui::hex(0x153144), 0.5f);
        }
        // Inner rim + shaded bottom edge give the tile bevel and thickness.
        gfx_.strokeRound(slab.inset(0.9f), tr - 0.9f, ui::hex(0xFFFFFF, 0.13f), 1.3f);
        const Rect bottomShade{slab.l + ts * 0.12f, slab.b - ts * 0.115f, slab.r - ts * 0.12f, slab.b - ts * 0.045f};
        gfx_.fillRound(bottomShade, bottomShade.h() * 0.5f, ui::hex(0x0A1F2E, 0.20f));
        // Top gloss pill + soft specular blob.
        const Rect gloss{slab.l + ts * 0.14f, slab.t + ts * 0.07f, slab.r - ts * 0.14f, slab.t + ts * 0.195f};
        gfx_.fillRound(gloss, gloss.h() * 0.5f, ui::hex(0xFFFFFF, 0.15f));
        gfx_.ellipse(slab.l + ts * 0.30f, slab.t + ts * 0.27f, ts * 0.15f, ts * 0.085f, ui::hex(0xFFFFFF, 0.06f));
    }
    // Soft vignette around the playing field.
    gfx_.strokeRound(board.inset(cell * 0.20f), cell * 0.24f, ui::hex(0x0D3127, 0.14f), cell * 0.10f);

    // Selection / hint frames hug the static slab of their cell.
    auto drawFrame = [&](int idx, bool sel, bool hinted) {
        if (idx < 0 || idx >= game::kCells) return;
        const Rect slab = slabRect(idx);
        if (hinted) {
            const float pulse = 0.5f + 0.5f * std::sin(time * 8.0f);
            gfx_.fillRound(slab, tr, ui::hex(0xFFE9A8, 0.10f + 0.06f * pulse));
            gfx_.strokeRound(slab.inset(-cell * 0.050f), tr + cell * 0.050f,
                             ui::hex(0xFFCF4D, 0.60f + 0.35f * pulse), std::max(2.0f, cell * 0.050f));
        }
        if (sel) {
            const float pulse = 0.5f + 0.5f * std::sin(time * 7.0f);
            gfx_.fillRound(slab, tr, ui::hex(0xFFFFFF, 0.10f));
            gfx_.strokeRound(slab.inset(-cell * 0.070f), tr + cell * 0.070f,
                             ui::hex(0xFFE27A, 0.22f + 0.16f * pulse), std::max(4.5f, cell * 0.13f));
            gfx_.strokeRound(slab.inset(-cell * 0.022f), tr + cell * 0.022f,
                             ui::hex(0xFFFFFF, 0.95f), std::max(2.2f, cell * 0.05f));
        }
    };
    if (hintTime_ > 0.0f) {
        drawFrame(hintA_, false, true);
        drawFrame(hintB_, false, true);
    }
    drawFrame(selected_, true, false);

    if (animating_ && activeStep_.type != game::StepType::None) {
        drawAnimatingBoard(board, cell, time);
    } else {
        // Live drag offset (the avatar follows the pointer) or spring-back
        // animation after an invalid / too-short drag.
        int lifted = -1;
        float liftX = 0.0f, liftY = 0.0f;
        if (pressedOnBoard_ && dragging_ && dragCell_ >= 0) {
            lifted = dragCell_;
            liftX = dragDX_;
            liftY = dragDY_;
        } else if (dragSnapT_ > 0.0f && dragSnapCell_ >= 0) {
            lifted = dragSnapCell_;
            const float k = easeOutCubic(clamp01(1.0f - dragSnapT_ / std::max(0.001f, dragSnapDur_)));
            liftX = dragSnapX_ * (1.0f - k);
            liftY = dragSnapY_ * (1.0f - k);
        }
        // While dragging, softly glow the cell the tile is heading towards.
        if (pressedOnBoard_ && dragging_ && dragCell_ >= 0) {
            const float thr = std::max(10.0f, cell * 0.30f);
            int dr = 0, dc = 0;
            if (std::fabs(dragDX_) >= std::fabs(dragDY_)) {
                if (std::fabs(dragDX_) >= thr) dc = dragDX_ > 0 ? 1 : -1;
            } else if (std::fabs(dragDY_) >= thr) {
                dr = dragDY_ > 0 ? 1 : -1;
            }
            if (dr != 0 || dc != 0) {
                const int hr = game::rowOf(dragCell_) + dr;
                const int hc = game::colOf(dragCell_) + dc;
                if (hr >= 0 && hr < game::kRows && hc >= 0 && hc < game::kCols) {
                    const Rect cellR = makeRect(board.l + static_cast<float>(hc) * cell + cell * 0.10f,
                                                board.t + static_cast<float>(hr) * cell + cell * 0.10f,
                                                cell * 0.80f, cell * 0.80f);
                    const float pulse = 0.5f + 0.5f * std::sin(time * 9.0f);
                    gfx_.fillRound(cellR, cell * 0.22f, ui::hex(0xFFE9A8, 0.10f + 0.05f * pulse));
                    gfx_.strokeRound(cellR.inset(1.0f), cell * 0.22f - 1.0f,
                                     ui::hex(0xFFE27A, 0.45f + 0.20f * pulse), 2.0f);
                }
            }
        }
        auto drawCell = [&](int i, bool isLifted) {
            const game::Tile& t = displayBoard_[static_cast<size_t>(i)];
            if (t.block == game::Block::None && t.kind < 0) return;
            float cx = board.l + (static_cast<float>(game::colOf(i)) + 0.5f) * cell;
            float cy = board.t + (static_cast<float>(game::rowOf(i)) + 0.5f) * cell;
            const bool hinted = (i == hintA_ || i == hintB_) && hintTime_ > 0.0f;
            const bool selected = (i == selected_);
            float scale = 1.0f;
            if (selected) scale = 1.06f + 0.025f * std::sin(time * 6.0f);
            if (hinted) scale = 1.0f + 0.045f * std::sin(time * 8.0f);
            if (isLifted) {
                cx += liftX;
                cy += liftY;
                scale = 1.10f;
            }
            drawTile(t.kind, t.special, t.block, cx, cy, cell, scale, 1.0f, time, selected, hinted);
        };
        for (int i = 0; i < game::kCells; ++i) {
            if (i != lifted) drawCell(i, false);
        }
        if (lifted >= 0 && lifted < game::kCells) drawCell(lifted, true);
    }
}

void App::drawAnimatingBoard(const ui::Rect& board, float cell, float time) {
    const game::Step& st = activeStep_;
    const float p = clamp01(stepTime_ / std::max(0.001f, stepDuration_));
    const float e = easeInOutCubic(p);

    auto centerOf = [&](int cellIndex) {
        return D2D1::Point2F(board.l + (static_cast<float>(game::colOf(cellIndex)) + 0.5f) * cell,
                             board.t + (static_cast<float>(game::rowOf(cellIndex)) + 0.5f) * cell);
    };
    auto drawAt = [&](const game::Tile& t, float cx, float cy, float scale, float alpha, bool selected = false,
                      bool hinted = false, float squash = 0.0f) {
        if (t.block == game::Block::None && t.kind < 0) return;
        drawTile(t.kind, t.special, t.block, cx, cy, cell, scale, alpha, time, selected, hinted, squash);
    };

    switch (st.type) {
    case game::StepType::Swap:
    case game::StepType::SwapBack: {
        for (int i = 0; i < game::kCells; ++i) {
            if (i == st.a || i == st.b) continue;
            const D2D1_POINT_2F c = centerOf(i);
            drawAt(stepBefore_[static_cast<size_t>(i)], c.x, c.y, 1.0f, 1.0f);
        }
        const D2D1_POINT_2F pa = centerOf(st.a), pb = centerOf(st.b);
        // When a drag releases into a swap, the picked-up avatar glides from the
        // pointer position instead of jumping back to its cell first.
        const bool fromDrag = (stepIndex_ == 0 && st.type == game::StepType::Swap && swapFromCell_ == st.a);
        const float ax = pa.x + (fromDrag ? swapFromDX_ : 0.0f);
        const float ay = pa.y + (fromDrag ? swapFromDY_ : 0.0f);
        // Swaps snap home with a slight overshoot; invalid swaps just glide back.
        const float es = st.type == game::StepType::Swap ? easeOutBack(p) : e;
        const D2D1_POINT_2F ta{ax + (pb.x - ax) * es, ay + (pb.y - ay) * es};
        const D2D1_POINT_2F tb{pb.x + (pa.x - pb.x) * es, pb.y + (pa.y - pb.y) * es};
        const float lift = std::sin(p * kPi) * 0.06f;
        // The tile that currently sits on cell a slides to b, and vice versa.
        // This holds for both Swap and SwapBack (their "after" boards differ only
        // in which tile ends up where). The dragged tile stays on top.
        if (fromDrag) {
            drawAt(stepBefore_[static_cast<size_t>(st.b)], tb.x, tb.y - cell * lift, 1.03f, 1.0f);
            drawAt(stepBefore_[static_cast<size_t>(st.a)], ta.x, ta.y - cell * lift, 1.10f - 0.07f * e, 1.0f, true);
        } else {
            drawAt(stepBefore_[static_cast<size_t>(st.b)], tb.x, tb.y - cell * lift, 1.03f, 1.0f);
            drawAt(stepBefore_[static_cast<size_t>(st.a)], ta.x, ta.y - cell * lift, 1.03f, 1.0f);
        }
        break;
    }
    case game::StepType::Clear: {
        const bool big = st.bigEffect;
        for (int i = 0; i < game::kCells; ++i) {
            const game::Tile& before = stepBefore_[static_cast<size_t>(i)];
            const D2D1_POINT_2F c = centerOf(i);
            if (st.pop[i] != 0) {
                // A super animal is being born here: the old tile flashes and the
                // new special pops in with a springy scale.
                const float spawn = clamp01((p - 0.22f) / 0.78f);
                const game::Tile& made = st.after[static_cast<size_t>(i)];
                if (spawn < 0.35f && (before.block == game::Block::None && before.kind >= 0)) {
                    const float a = 1.0f - spawn / 0.35f;
                    drawAt(before, c.x, c.y, 1.0f + 0.12f * (spawn / 0.35f), a * 0.9f, false, false);
                }
                if (spawn > 0.0f) {
                    const float sc = 0.55f + 0.45f * easeOutBack(spawn);
                    // Golden halo under the newly created special.
                    gfx_.circle(c.x, c.y, cell * 0.42f * sc, ui::hex(0xFFE27A, 0.30f * spawn));
                    drawAt(made, c.x, c.y, sc * 1.04f, clamp01(spawn * 2.0f));
                }
                continue;
            }
            if ((st.clearing[i] != 0 || st.crateBreaking[i] != 0) && before.block != game::Block::Stone &&
                (before.isAnimal() || before.isCrate())) {
                // Pop up first (anticipation), then burst: scale rises to ~1.2
                // before shrinking away, like the reference games.
                const float e2 = easeInQuad(p);
                const float bump = std::sin(clamp01(p / 0.32f) * kPi) * (big ? 0.15f : 0.22f);
                const float sc = std::max(0.05f, 1.0f + bump - 0.90f * e2);
                const float a = clamp01(1.0f - p * p);
                if (before.isCrate()) {
                    drawCrate(c.x, c.y, cell * 0.80f * sc, a, static_cast<float>(e2 * 28.0));
                } else {
                    // Flash towards white right before disappearing.
                    if (big) gfx_.circle(c.x, c.y, cell * 0.48f * (0.7f + 0.5f * e2), ui::hex(0xFFFFFF, 0.26f * (1.0f - e2)));
                    drawAt(before, c.x, c.y, sc, a);
                }
                continue;
            }
            drawAt(before, c.x, c.y, 1.0f, 1.0f);
        }
        // Light sweep for blasts (rocket row/column, bomb, lightning, rainbow).
        if (big) {
            const float pulse = std::sin(p * kPi);
            for (int i = 0; i < game::kCells; ++i) {
                if (st.clearing[i] == 0) continue;
                const D2D1_POINT_2F c = centerOf(i);
                ui::Color fc = ui::hex(0xFFFFFF);
                if (st.sound == game::StepSound::Rocket) fc = ui::hex(0xFFD08A);
                else if (st.sound == game::StepSound::Bomb) fc = ui::hex(0xE8B5FF);
                else if (st.sound == game::StepSound::Lightning) fc = ui::hex(0xAEEBFF);
                else if (st.sound == game::StepSound::Rainbow) fc = ui::hex(0xFFF0A8);
                gfx_.fillRound(makeRect(c.x - cell * 0.42f, c.y - cell * 0.42f, cell * 0.84f, cell * 0.84f), cell * 0.22f,
                               ui::withAlpha(fc, 0.18f * pulse));
            }
            // Brief board-wide flash sells the impact.
            gfx_.fillRound(board.inset(1.0f), cell * 0.20f, ui::hex(0xFFFFFF, 0.12f * pulse));
        }
        break;
    }
    case game::StepType::Fall: {
        // Gravity-style fall: accelerate downwards, land slightly past the cell,
        // then squash and rebound into place like the reference match-3 games.
        const float land = 0.80f;
        const float eFall = p < land ? easeInQuad(p / land) : 1.0f;
        const float bounce = p >= land ? std::sin((p - land) / (1.0f - land) * kPi) : 0.0f;
        gfx_.pushClip(board.inset(1.0f));
        for (int i = 0; i < game::kCells; ++i) {
            const game::Tile& t = st.after[static_cast<size_t>(i)];
            if (t.block == game::Block::None && t.kind < 0) continue;
            const float dist = static_cast<float>(st.fall[i]);
            float r = static_cast<float>(game::rowOf(i)) - dist * (1.0f - eFall);
            float squash = 0.0f;
            if (dist > 0.0f && p >= land) {
                // Overshoot past the landing cell, then settle back.
                r += bounce * std::min(0.16f, 0.02f + 0.026f * dist);
                squash = bounce * std::min(0.18f, 0.05f + 0.022f * dist);
            }
            const float cx = board.l + (static_cast<float>(game::colOf(i)) + 0.5f) * cell;
            const float cy = board.t + (r + 0.5f) * cell;
            drawAt(t, cx, cy, 1.0f, 1.0f, false, false, squash);
        }
        gfx_.popClip();
        break;
    }
    case game::StepType::Shuffle: {
        if (p < 0.5f) {
            const float q = p / 0.5f;
            const float sc = 1.0f - 0.32f * easeInQuad(q);
            const float a = 1.0f - 0.70f * q;
            for (int i = 0; i < game::kCells; ++i) {
                const game::Tile& t = stepBefore_[static_cast<size_t>(i)];
                if (t.block == game::Block::None && t.kind < 0) continue;
                const D2D1_POINT_2F c = centerOf(i);
                // Shrink towards the centre before the new layout springs in.
                const float dx = (c.x - board.cx()) * (1.0f - 0.12f * q) + board.cx();
                const float dy = (c.y - board.cy()) * (1.0f - 0.12f * q) + board.cy();
                drawAt(t, dx, dy, sc, a);
            }
        } else {
            const float q = (p - 0.5f) / 0.5f;
            const float sc = 0.58f + 0.42f * easeOutBack(q);
            for (int i = 0; i < game::kCells; ++i) {
                const game::Tile& t = st.after[static_cast<size_t>(i)];
                if (t.block == game::Block::None && t.kind < 0) continue;
                const D2D1_POINT_2F c = centerOf(i);
                drawAt(t, c.x, c.y, sc, clamp01(q * 1.6f));
            }
        }
        break;
    }
    default: {
        for (int i = 0; i < game::kCells; ++i) {
            const game::Tile& t = displayBoard_[static_cast<size_t>(i)];
            if (t.block == game::Block::None && t.kind < 0) continue;
            const D2D1_POINT_2F c = centerOf(i);
            drawAt(t, c.x, c.y, 1.0f, 1.0f);
        }
        break;
    }
    }
}

} // namespace app
