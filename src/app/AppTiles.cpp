// SPDX-License-Identifier: MIT
// AnimalPop board pieces: animal cards, super-animal badges, crates, stones,
// particles, floating score text and combo banners.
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

void starPoly(ui::Graphics& g, float cx, float cy, float radius, int points, float innerRatio, ui::Color fill,
              float rotationDeg = -90.0f, float alpha = 1.0f) {
    if (points < 3 || points > 12) return;
    D2D1_POINT_2F pts[24];
    const float step = 360.0f / static_cast<float>(points);
    for (int i = 0; i < points * 2; ++i) {
        const float a = (rotationDeg + step * 0.5f * static_cast<float>(i)) * kPi / 180.0f;
        const float rr = (i % 2 == 0) ? radius : radius * innerRatio;
        pts[i] = pt(cx + std::cos(a) * rr, cy + std::sin(a) * rr);
    }
    g.polygon(pts, points * 2, ui::withAlpha(fill, fill.a * alpha), true);
}

void doubleArrowHorizontal(ui::Graphics& g, float cx, float cy, float r, ui::Color c, float alpha) {
    const ui::Color col = ui::withAlpha(c, alpha);
    const float w = std::max(1.6f, r * 0.24f);
    g.line(cx - r * 0.48f, cy, cx + r * 0.48f, cy, col, w);
    const D2D1_POINT_2F left[3] = {pt(cx - r * 0.68f, cy), pt(cx - r * 0.36f, cy - r * 0.31f), pt(cx - r * 0.36f, cy + r * 0.31f)};
    const D2D1_POINT_2F right[3] = {pt(cx + r * 0.68f, cy), pt(cx + r * 0.36f, cy - r * 0.31f), pt(cx + r * 0.36f, cy + r * 0.31f)};
    g.polygon(left, 3, col, true);
    g.polygon(right, 3, col, true);
}

void doubleArrowVertical(ui::Graphics& g, float cx, float cy, float r, ui::Color c, float alpha) {
    const ui::Color col = ui::withAlpha(c, alpha);
    const float w = std::max(1.6f, r * 0.24f);
    g.line(cx, cy - r * 0.48f, cx, cy + r * 0.48f, col, w);
    const D2D1_POINT_2F up[3] = {pt(cx, cy - r * 0.70f), pt(cx - r * 0.31f, cy - r * 0.36f), pt(cx + r * 0.31f, cy - r * 0.36f)};
    const D2D1_POINT_2F down[3] = {pt(cx, cy + r * 0.70f), pt(cx - r * 0.31f, cy + r * 0.36f), pt(cx + r * 0.31f, cy + r * 0.36f)};
    g.polygon(up, 3, col, true);
    g.polygon(down, 3, col, true);
}

} // namespace

// ===========================================================================
// Tiles
// ===========================================================================
void App::drawTile(int kind, game::Special special, game::Block block, float cx, float cy, float cell, float scale,
                   float alpha, float time, bool selected, bool hinted, float squash) {
    (void)selected; // selection / hint frames are drawn by the board's static slab layer
    (void)hinted;
    if (alpha <= 0.005f || scale <= 0.01f || cell <= 0.0f) return;
    if (block == game::Block::Crate) {
        drawCrate(cx, cy, cell * 0.84f * scale, alpha);
        return;
    }
    if (block == game::Block::Stone) {
        drawStone(cx, cy, cell * 0.88f * scale, alpha);
        return;
    }
    if (kind < 0 || kind >= game::kNumKinds) return;

    const AnimalStyle& st = animal(kind);
    // Animal tiles are drawn as the raw avatar (no card / frame around it).
    // squash > 0 flattens the avatar horizontally-wide / vertically-short for the
    // landing squash-and-rebound of the fall animation.
    const float img = cell * 0.98f * scale;
    const float imgW = img * (1.0f + 0.55f * squash);
    const float imgH = img * (1.0f - 0.85f * squash);
    const float half = img * 0.5f;

    gfx_.image(st.avatarResource, makeRect(cx - imgW * 0.5f, cy - imgH * 0.5f - cell * 0.010f * scale, imgW, imgH), alpha);

    if (special != game::Special::None) drawSpecialBadge(special, cx, cy, half * 0.92f, alpha, time);
}

void App::drawSpecialBadge(game::Special special, float cx, float cy, float half, float alpha, float time) {
    if (special == game::Special::None || half <= 1.0f || alpha <= 0.01f) return;
    const float pi = 3.14159265358979323846f;

    // Rainbow wildcard: a slowly shimmering ring of six arcs around the tile.
    if (special == game::Special::Rainbow) {
        const ui::Color cols[6] = {ui::hex(0xEF6F6C), ui::hex(0xF6A23C), ui::hex(0xF4CE45),
                                   ui::hex(0x5BC07C), ui::hex(0x4596DC), ui::hex(0x9A72E0)};
        const float R = half * 0.90f;
        const float w = std::max(1.8f, half * 0.12f);
        const float wobble = std::sin(time * 1.8f) * 9.0f;
        for (int i = 0; i < 6; ++i) {
            gfx_.arc(cx, cy, R, -90.0f + static_cast<float>(i) * 60.0f + wobble, 50.0f,
                     ui::withAlpha(cols[i], 0.96f * alpha), w);
            gfx_.circle(cx + std::cos((-90.0f + static_cast<float>(i) * 60.0f + wobble + 50.0f) * pi / 180.0f) * R,
                        cy + std::sin((-90.0f + static_cast<float>(i) * 60.0f + wobble + 50.0f) * pi / 180.0f) * R,
                        w * 0.52f, ui::withAlpha(ui::hex(0xFFFFFF), 0.88f * alpha));
        }
    }

    const float br = half * 0.40f;
    const float bx = cx + half * 0.62f;
    const float by = cy + half * 0.62f;
    const float bim = half * 0.06f;

    // Badge drop shadow + white rim.
    gfx_.circle(bx, by + bim * 0.8f, br + bim, ui::hex(0x0E3228, 0.22f * alpha));
    gfx_.circle(bx, by, br + bim, ui::hex(0xFFFFFF, 0.96f * alpha));

    switch (special) {
    case game::Special::RowRocket:
        gfx_.circle(bx, by, br, ui::withAlpha(ui::hex(0xF28A3B), alpha));
        doubleArrowHorizontal(gfx_, bx, by, br * 0.96f, ui::hex(0xFFFFFF), alpha);
        break;
    case game::Special::ColRocket:
        gfx_.circle(bx, by, br, ui::withAlpha(ui::hex(0xE8673F), alpha));
        doubleArrowVertical(gfx_, bx, by, br * 0.96f, ui::hex(0xFFFFFF), alpha);
        break;
    case game::Special::Bomb:
        gfx_.circle(bx, by, br, ui::withAlpha(ui::hex(0x8456D6), alpha));
        starPoly(gfx_, bx, by, br * 0.68f, 8, 0.40f, ui::hex(0xFFE27A), -90.0f, alpha);
        gfx_.circle(bx, by, br * 0.16f, ui::hex(0xFFFFFF, alpha));
        break;
    case game::Special::Rainbow:
        gfx_.circle(bx, by, br, ui::withAlpha(ui::hex(0xF6B53C), alpha));
        starPoly(gfx_, bx, by, br * 0.66f, 5, 0.46f, ui::hex(0xFFFFFF), -90.0f, alpha);
        gfx_.circle(bx, by, br * 0.13f, ui::withAlpha(ui::hex(0xFFF2C0), alpha));
        break;
    case game::Special::Lightning: {
        gfx_.circle(bx, by, br, ui::withAlpha(ui::hex(0x2E8ED8), alpha));
        const float s = br * 0.78f;
        const D2D1_POINT_2F bolt[7] = {
            pt(bx + s * 0.16f, by - s * 0.82f), pt(bx - s * 0.50f, by + s * 0.06f),
            pt(bx - s * 0.06f, by + s * 0.06f), pt(bx - s * 0.20f, by + s * 0.82f),
            pt(bx + s * 0.52f, by - s * 0.12f), pt(bx + s * 0.08f, by - s * 0.12f),
            pt(bx + s * 0.30f, by - s * 0.82f)};
        gfx_.polygon(bolt, 7, ui::hex(0xFFFFFF, alpha), true);
        break;
    }
    default:
        break;
    }
}

void App::drawCrate(float cx, float cy, float size, float alpha, float rotation) {
    if (alpha <= 0.005f || size <= 2.0f) return;
    ID2D1HwndRenderTarget* rt = gfx_.target();
    D2D1_MATRIX_3X2_F saved{};
    bool transformed = false;
    if (rt && std::fabs(rotation) > 0.01f) {
        rt->GetTransform(&saved);
        rt->SetTransform(D2D1::Matrix3x2F::Rotation(rotation, D2D1::Point2F(cx, cy)) * saved);
        transformed = true;
    }

    const float s = size;
    const float h = s * 0.5f;
    const Rect body{cx - h, cy - h, cx + h, cy + h};
    const float radius = s * 0.22f;

    gfx_.fillRound(body.offset(0.0f, s * 0.075f), radius, ui::hex(0x0E2B22, 0.24f * alpha));
    gfx_.fillRound(body, radius, ui::withAlpha(ui::hex(0x7F4C20), alpha));
    gfx_.fillRound(body.inset(s * 0.062f), radius * 0.74f, ui::withAlpha(ui::hex(0xB9773D), alpha));

    const Rect inner = body.inset(s * 0.155f);
    gfx_.fillRound(inner, s * 0.095f, ui::withAlpha(ui::hex(0xE0AC70), 0.96f * alpha));
    gfx_.strokeRound(inner.inset(s * 0.012f), s * 0.085f, ui::withAlpha(ui::hex(0x7F4C20), 0.50f * alpha), std::max(1.0f, s * 0.022f));

    // Plank seams.
    gfx_.line(cx, body.t + s * 0.085f, cx, body.b - s * 0.085f, ui::withAlpha(ui::hex(0x7F4C20), 0.66f * alpha), std::max(1.2f, s * 0.028f));
    gfx_.line(body.l + s * 0.10f, cy, body.r - s * 0.10f, cy, ui::withAlpha(ui::hex(0x7F4C20), 0.50f * alpha), std::max(1.0f, s * 0.022f));

    // Diagonal braces forming an X.
    const float m = s * 0.135f;
    const float braceW = std::max(1.8f, s * 0.055f);
    gfx_.line(body.l + m, body.t + m, body.r - m, body.b - m, ui::withAlpha(ui::hex(0xA8642E), alpha), braceW);
    gfx_.line(body.r - m, body.t + m, body.l + m, body.b - m, ui::withAlpha(ui::hex(0xA8642E), alpha), braceW);
    gfx_.line(body.l + m, body.t + m + braceW * 0.55f, body.r - m - braceW * 0.55f, body.b - m, ui::withAlpha(ui::hex(0xE0AC70), 0.55f * alpha), std::max(1.0f, s * 0.018f));
    gfx_.line(body.r - m, body.t + m + braceW * 0.55f, body.l + m + braceW * 0.55f, body.b - m, ui::withAlpha(ui::hex(0xE0AC70), 0.55f * alpha), std::max(1.0f, s * 0.018f));

    // Frame highlight and corner nails.
    gfx_.strokeRound(body.inset(s * 0.030f), radius * 0.88f, ui::hex(0xFFE2B8, 0.20f * alpha), std::max(1.0f, s * 0.02f));
    const float nail = std::max(1.4f, s * 0.034f);
    const float off = s * 0.092f;
    const D2D1_POINT_2F nails[4] = {pt(body.l + off, body.t + off), pt(body.r - off, body.t + off),
                                    pt(body.l + off, body.b - off), pt(body.r - off, body.b - off)};
    for (const D2D1_POINT_2F& n : nails) {
        gfx_.circle(n.x, n.y, nail, ui::withAlpha(ui::hex(0x5A3818), alpha));
        gfx_.circle(n.x - nail * 0.28f, n.y - nail * 0.28f, nail * 0.34f, ui::hex(0xE8C79C, 0.62f * alpha));
    }

    if (transformed && rt) rt->SetTransform(saved);
}

void App::drawStone(float cx, float cy, float size, float alpha) {
    if (alpha <= 0.005f || size <= 2.0f) return;
    const float s = size;
    const float h = s * 0.5f;

    gfx_.ellipse(cx, cy + h * 0.86f, h * 0.80f, h * 0.22f, ui::hex(0x0E2B22, 0.26f * alpha));

    const D2D1_POINT_2F body[9] = {
        pt(cx - s * 0.40f, cy + s * 0.30f), pt(cx - s * 0.46f, cy + s * 0.02f),
        pt(cx - s * 0.31f, cy - s * 0.31f), pt(cx - s * 0.07f, cy - s * 0.45f),
        pt(cx + s * 0.22f, cy - s * 0.42f), pt(cx + s * 0.44f, cy - s * 0.13f),
        pt(cx + s * 0.42f, cy + s * 0.23f), pt(cx + s * 0.20f, cy + s * 0.42f),
        pt(cx - s * 0.14f, cy + s * 0.44f)};
    gfx_.polygon(body, 9, ui::withAlpha(ui::hex(0x929DA6), alpha), true);

    // Shaded lower-right plane and lit upper-left plane.
    const D2D1_POINT_2F shade[6] = {
        pt(cx - s * 0.02f, cy + s * 0.02f), pt(cx + s * 0.40f, cy - s * 0.10f), pt(cx + s * 0.40f, cy + s * 0.23f),
        pt(cx + s * 0.20f, cy + s * 0.40f), pt(cx - s * 0.14f, cy + s * 0.42f), pt(cx - s * 0.30f, cy + s * 0.26f)};
    gfx_.polygon(shade, 6, ui::withAlpha(ui::hex(0x5E6B75), 0.46f * alpha), true);
    const D2D1_POINT_2F lit[6] = {
        pt(cx - s * 0.38f, cy + s * 0.01f), pt(cx - s * 0.29f, cy - s * 0.29f), pt(cx - s * 0.06f, cy - s * 0.42f),
        pt(cx + s * 0.16f, cy - s * 0.39f), pt(cx - s * 0.02f, cy - s * 0.15f), pt(cx - s * 0.22f, cy - s * 0.04f)};
    gfx_.polygon(lit, 6, ui::withAlpha(ui::hex(0xC8D1D8), 0.62f * alpha), true);

    // Outline and cracks make it read as an indestructible boulder.
    gfx_.polyline(body, 9, ui::withAlpha(ui::hex(0x5E6B75), 0.90f * alpha), std::max(1.6f, s * 0.045f), true);
    const float crackW = std::max(1.0f, s * 0.026f);
    const D2D1_POINT_2F crack[3] = {pt(cx - s * 0.02f, cy - s * 0.02f), pt(cx - s * 0.14f, cy + s * 0.13f),
                                    pt(cx - s * 0.08f, cy + s * 0.27f)};
    gfx_.polyline(crack, 3, ui::withAlpha(ui::hex(0x5E6B75), 0.72f * alpha), crackW, false);
    gfx_.line(cx - s * 0.14f, cy + s * 0.13f, cx - s * 0.04f, cy + s * 0.18f, ui::withAlpha(ui::hex(0x5E6B75), 0.62f * alpha), crackW * 0.8f);
    gfx_.line(cx + s * 0.10f, cy - s * 0.36f, cx + s * 0.20f, cy - s * 0.22f, ui::withAlpha(ui::hex(0xFFFFFF), 0.46f * alpha), std::max(1.0f, s * 0.026f));
    gfx_.line(cx - s * 0.28f, cy - s * 0.16f, cx - s * 0.10f, cy - s * 0.30f, ui::withAlpha(ui::hex(0xFFFFFF), 0.55f * alpha), std::max(1.0f, s * 0.032f));
    // A few small chips around the base.
    gfx_.circle(cx - s * 0.43f, cy + s * 0.40f, s * 0.055f, ui::withAlpha(ui::hex(0x929DA6), 0.85f * alpha));
    gfx_.circle(cx + s * 0.43f, cy + s * 0.36f, s * 0.042f, ui::withAlpha(ui::hex(0x5E6B75), 0.70f * alpha));
}

// ===========================================================================
// Particles, rings, floating numbers and banners
// ===========================================================================
void App::drawEffects(const ui::Rect& board, float cell) {
    // Super-animal beams: expand from the board centre outward along the blast.
    for (const Beam& bm : beams_) {
        const float k = clamp01(1.0f - bm.life / std::max(0.001f, bm.maxLife));
        const float grow = easeOutCubic(clamp01(k * 1.9f));
        const float a = clamp01(1.0f - k);
        if (a <= 0.01f) continue;
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        if (bm.kind == 0) {
            const float y = board.t + (static_cast<float>(bm.index) + 0.5f) * cell;
            x0 = board.l + cell * 0.5f; x1 = board.r - cell * 0.5f; y0 = y1 = y;
        } else if (bm.kind == 1) {
            const float x = board.l + (static_cast<float>(bm.index) + 0.5f) * cell;
            y0 = board.t + cell * 0.5f; y1 = board.b - cell * 0.5f; x0 = x1 = x;
        } else if (bm.kind == 2) {
            x0 = board.l + cell * 0.5f; y0 = board.t + cell * 0.5f;
            x1 = board.r - cell * 0.5f; y1 = board.b - cell * 0.5f;
        } else {
            x0 = board.r - cell * 0.5f; y0 = board.t + cell * 0.5f;
            x1 = board.l + cell * 0.5f; y1 = board.b - cell * 0.5f;
        }
        const float mx = (x0 + x1) * 0.5f, my = (y0 + y1) * 0.5f;
        const float hx0 = mx + (x0 - mx) * grow, hy0 = my + (y0 - my) * grow;
        const float hx1 = mx + (x1 - mx) * grow, hy1 = my + (y1 - my) * grow;
        gfx_.line(hx0, hy0, hx1, hy1, ui::withAlpha(bm.color, 0.30f * a), cell * 0.62f);
        gfx_.line(hx0, hy0, hx1, hy1, ui::withAlpha(ui::mix(bm.color, ui::hex(0xFFFFFF), 0.5f), 0.55f * a), cell * 0.30f);
        gfx_.line(hx0, hy0, hx1, hy1, ui::withAlpha(ui::hex(0xFFFFFF), 0.95f * a), cell * 0.11f);
        // Kenney star-flare sprite at the beam hub.
        const float fs = cell * (1.5f + 2.6f * grow);
        gfx_.image(IDR_FX_FLARE, makeRect(mx - fs * 0.5f, my - fs * 0.5f, fs, fs), 0.92f * a);
    }

    for (const Burst& b : bursts_) {
        const float k = clamp01(1.0f - b.life / std::max(0.001f, b.maxLife));
        const float e = easeOutCubic(k);
        const float a = clamp01(1.0f - k * k);
        if (a <= 0.01f) continue;
        const float bx = board.l + b.x * cell;
        const float by = board.t + b.y * cell;
        const float R = b.maxRadius * cell;
        if (b.kind == 2) {
            // Big blast swirl (Kenney twirl mask) expanding from the centre.
            const float s = R * (0.70f + 1.20f * e);
            gfx_.image(IDR_FX_SWIRL, makeRect(bx - s * 0.5f, by - s * 0.5f, s, s), 0.85f * a);
            continue;
        }
        // Coloured halo + hot white core.
        gfx_.circle(bx, by, R * (0.55f + 0.55f * e), ui::withAlpha(b.color, 0.30f * a));
        gfx_.circle(bx, by, R * (0.28f + 0.42f * e), ui::withAlpha(ui::hex(0xFFFFFF), 0.80f * a));
        // Sprite layer: bomb fireball or star-flare flash.
        if (b.kind == 1) {
            const float fs = R * (1.8f + 1.5f * e);
            gfx_.image(IDR_FX_BOOM, makeRect(bx - fs * 0.5f, by - fs * 0.5f, fs, fs), a);
        } else {
            const float fs = R * (1.3f + 2.1f * e);
            gfx_.image(IDR_FX_FLARE, makeRect(bx - fs * 0.5f, by - fs * 0.5f, fs, fs), 0.90f * a);
        }
        // Main spokes (colour + white hot inner half) and short counter-rotated accents.
        const float r0 = R * (0.16f + 0.30f * e);
        const float r1 = R * (0.62f + 0.55f * e);
        const float w = std::max(1.6f, cell * 0.075f * (1.0f - 0.55f * k));
        for (int i = 0; i < b.rays; ++i) {
            const float ang = b.rot + 6.2831853f * static_cast<float>(i) / static_cast<float>(b.rays);
            const float dxs = std::cos(ang);
            const float dys = std::sin(ang);
            gfx_.line(bx + dxs * r0, by + dys * r0, bx + dxs * r1, by + dys * r1, ui::withAlpha(b.color, 0.85f * a), w);
            gfx_.line(bx + dxs * r0, by + dys * r0, bx + dxs * (r0 + (r1 - r0) * 0.55f), by + dys * (r0 + (r1 - r0) * 0.55f),
                      ui::withAlpha(ui::hex(0xFFFFFF), 0.65f * a), w * 0.45f);
            const float ang2 = ang + 6.2831853f / static_cast<float>(b.rays * 2);
            const float r2 = R * (0.30f + 0.45f * e), r3 = R * (0.45f + 0.45f * e);
            gfx_.line(bx + std::cos(ang2) * r2, by + std::sin(ang2) * r2, bx + std::cos(ang2) * r3, by + std::sin(ang2) * r3,
                      ui::withAlpha(ui::hex(0xFFFFFF), 0.50f * a), w * 0.5f);
        }
    }

    for (const Ring& r : rings_) {
        const float k = clamp01(1.0f - r.life / std::max(0.001f, r.maxLife));
        const float rad = r.maxRadius * cell * easeOutCubic(k);
        const float a = clamp01(1.0f - k);
        gfx_.ring(board.l + r.x * cell, board.t + r.y * cell, std::max(1.0f, rad), ui::withAlpha(r.color, r.color.a * a),
                  std::max(1.2f, r.width * cell * (1.0f - 0.4f * k)));
    }

    for (const Particle& p : particles_) {
        const float k = clamp01(p.life / std::max(0.001f, p.maxLife));
        const float x = board.l + p.x * cell;
        const float y = board.t + p.y * cell;
        const float sz = p.size * cell * (0.55f + 0.45f * k);
        const ui::Color c = ui::withAlpha(p.color, p.color.a * clamp01(k * 1.4f));
        switch (p.shape) {
        case 0:
            gfx_.circle(x, y, sz * 0.5f, c);
            break;
        case 1: {
            ID2D1HwndRenderTarget* rt = gfx_.target();
            D2D1_MATRIX_3X2_F saved{};
            if (rt) {
                rt->GetTransform(&saved);
                rt->SetTransform(D2D1::Matrix3x2F::Rotation(p.rot * 57.2958f, D2D1::Point2F(x, y)) * saved);
            }
            gfx_.fillRound(makeRect(x - sz * 0.5f, y - sz * 0.5f, sz, sz), sz * 0.24f, c);
            if (rt) rt->SetTransform(saved);
            break;
        }
        case 2:
            starPoly(gfx_, x, y, sz * 0.62f, 5, 0.46f, c, p.rot * 57.2958f, c.a);
            break;
        case 3: {
            const float dx = std::cos(p.rot) * sz * 0.95f, dy = std::sin(p.rot) * sz * 0.95f;
            gfx_.line(x - dx, y - dy, x + dx, y + dy, c, std::max(1.4f, sz * 0.26f));
            break;
        }
        case 4:
            // Four-point twinkle star.
            starPoly(gfx_, x, y, sz * 0.78f, 4, 0.32f, c, p.rot * 57.2958f, c.a);
            break;
        case 5: {
            // Kenney sparkle mask sprite.
            const float ds = sz * 2.6f;
            gfx_.image(IDR_FX_SPARKLE, makeRect(x - ds * 0.5f, y - ds * 0.5f, ds, ds), c.a);
            break;
        }
        default: {
            const float dx = std::cos(p.rot) * sz * 0.95f, dy = std::sin(p.rot) * sz * 0.95f;
            gfx_.line(x - dx, y - dy, x + dx, y + dy, c, std::max(1.4f, sz * 0.26f));
            break;
        }
        }
    }

    for (const FloatText& f : floats_) {
        const float k = clamp01(f.life / std::max(0.001f, f.maxLife));
        const float age = 1.0f - k;
        const float pop = 1.0f + 0.22f * std::sin(clamp01(age / 0.22f) * kPi);
        const float a = std::min(clamp01(age / 0.08f), clamp01(f.life / 0.32f));
        if (a <= 0.01f) continue;
        const float x = board.l + f.x * cell;
        const float y = board.t + f.y * cell;
        const float px = f.px * pop;
        const float tw = gfx_.textWidth(f.text, px, DWRITE_FONT_WEIGHT_BOLD) + px * 0.7f;
        const float th = px * 1.55f;
        const Rect r{x - tw * 0.5f, y - th * 0.5f, x + tw * 0.5f, y + th * 0.5f};
        if (f.shadow) {
            gfx_.text(f.text, r.offset(0.0f, std::max(1.5f, px * 0.09f)), px, ui::hex(0x0D2E25, 0.60f * a),
                      DWRITE_FONT_WEIGHT_BOLD, ui::Align::Center, ui::VAlign::Middle);
        }
        gfx_.text(f.text, r, px, ui::withAlpha(f.color, f.color.a * a), DWRITE_FONT_WEIGHT_BOLD,
                  ui::Align::Center, ui::VAlign::Middle);
    }
}

void App::drawBanner(const ui::Rect& board, float cell) {
    if (bannerTime_ <= 0.0f || bannerText_.empty()) return;
    const float t = clamp01(1.0f - bannerTime_ / std::max(0.01f, bannerDuration_));
    const float enter = easeOutBack(clamp01(t / 0.22f));
    const float alpha = std::min(clamp01(t / 0.08f), clamp01(bannerTime_ / 0.28f));
    if (alpha <= 0.01f) return;

    const float px = std::clamp(cell * 0.52f, 19.0f, 34.0f);
    const float tw = gfx_.textWidth(bannerText_, px, DWRITE_FONT_WEIGHT_BOLD);
    const float w = std::min(board.w() - cell * 0.4f, tw + px * 1.8f);
    const float h = px * 1.78f;
    const float cx = board.cx();
    const float cy = board.t + board.h() * 0.30f + (1.0f - enter) * (-cell * 0.55f);
    const Rect r{cx - w * 0.5f, cy - h * 0.5f, cx + w * 0.5f, cy + h * 0.5f};

    gfx_.fillRound(r.offset(0.0f, 3.0f), h * 0.5f, ui::hex(0x0A2921, 0.26f * alpha));
    gfx_.fillRound(r, h * 0.5f, ui::hex(0x173F35, 0.86f * alpha));
    gfx_.strokeRound(r.inset(1.0f), h * 0.5f - 1.0f, ui::withAlpha(bannerColor_, 0.72f * alpha), 1.8f);
    // Small decorative sparkles on both ends.
    const ui::Color sc = ui::withAlpha(bannerColor_, 0.9f * alpha);
    starPoly(gfx_, r.l + h * 0.48f, cy, h * 0.20f, 4, 0.38f, sc, -90.0f, alpha);
    starPoly(gfx_, r.r - h * 0.48f, cy, h * 0.20f, 4, 0.38f, sc, -90.0f, alpha);

    gfx_.text(bannerText_, r, px, ui::hex(0x0D2E25, 0.55f * alpha), DWRITE_FONT_WEIGHT_BOLD,
              ui::Align::Center, ui::VAlign::Middle);
    gfx_.text(bannerText_, r.offset(0.0f, -std::max(1.0f, px * 0.055f)), px,
              ui::withAlpha(bannerColor_, alpha), DWRITE_FONT_WEIGHT_BOLD, ui::Align::Center, ui::VAlign::Middle);
}

} // namespace app
