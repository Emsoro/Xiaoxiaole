// SPDX-License-Identifier: MIT
// AnimalPop application: borderless resizable Win32 window, Direct2D scenes,
// input, animation, persistence and audio hookup.
#pragma once

#include <windows.h>

#include <array>
#include <memory>
#include <string>
#include <vector>

#include "app/HitIds.h"
#include "app/Ui.h"
#include "audio/Audio.h"
#include "game/Engine.h"

namespace app {

struct LaunchOptions {
    int startLevel = -1;          // 1..100; -1 = normal home flow
    std::wstring screen;          // "home" | "levels" | "game" (optional)
    int width = 0, height = 0;    // initial outer size in pixels (0 = default)
    std::wstring profilePath;     // override for isolated test runs
    bool demo = false;            // auto-play random valid moves (QA)
};

class App {
public:
    App();
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    int run(HINSTANCE instance, const LaunchOptions& options);

    // Public forwarding wrapper so scene helpers can reuse the themed buttons.
    void drawButtonFromScene(int id, const ui::Rect& r, const std::wstring& label, int style, bool enabled,
                             const std::wstring& badge, float fontSize);

private:
    // ---- Win32 -----------------------------------------------------------
    static LRESULT CALLBACK WndProcStatic(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    bool createWindow(HINSTANCE instance, int width, int height);
    void onPaint();
    void onTimer();
    void tick(float dt);

    // ---- Profile ---------------------------------------------------------
    void loadProfile();
    void saveProfile();
    void updateProfileAfterResult(bool won, int stars, int score);

    // ---- Flow ------------------------------------------------------------
    void goHome();
    void openLevelSelect();
    void startLevel(int levelIndex, bool countAttempt = true);
    void restartLevel();
    void openHelp();
    void closeHelp();
    void openPause();
    void resumeFromPause();
    void finishMove();
    void openResult();
    void setLevelPage(int page);
    uint32_t nextSeed();

    // ---- Update ----------------------------------------------------------
    void updateEffects(float dt);
    void beginStep();
    void completeStep();
    float durationFor(const game::Step& step) const;
    void updateCursorShape();
    void updateHover(float x, float y);

    // ---- Input -----------------------------------------------------------
    void onMouseMove(float x, float y);
    void onMouseDown(float x, float y);
    void onMouseUp(float x, float y);
    void onMouseLeave();
    void onKeyDown(WPARAM key, LPARAM lp);
    void onWheel(int delta);
    void activateHit(int id);
    int hitAt(float x, float y) const;
    void addHit(int id, const ui::Rect& r, bool enabled = true);
    void boardPress(float x, float y);
    void boardRelease(float x, float y);
    void boardMove(float x, float y);
    void attemptSwap(int a, int b, float fromDX = 0.0f, float fromDY = 0.0f, bool fromDrag = false);
    void showHint();
    void doShuffle();
    void clearSelection();

    // ---- Audio / helpers -------------------------------------------------
    void playSfx(int resId);
    void toggleMusic();
    void toggleSfx();
    void toast(const std::wstring& text, float seconds = 1.6f);
    void addParticlesForCell(int cell, bool crate, int amount);

    // ---- Rendering -------------------------------------------------------
    struct Layout {
        float W = 0, H = 0;
        bool wide = false;
        ui::Rect content{};    // below title bar
        ui::Rect panel{};      // wide: left panel
        ui::Rect boardArea{};  // region the board is centered in
        ui::Rect board{};      // actual board square
        ui::Rect topBar{};     // compact: status bar
        ui::Rect bottomBar{};  // compact: controls
        float cell = 0;
        float pad = 16;
    };
    Layout computeLayout(float width, float height) const;
    ui::Rect titleButtonRect(int slot, float width) const; // 0 music .. 4 close

    void render(float dt);
    void drawBackground();
    void drawTitleBar(const Layout& lay);
    void drawTitleButton(int slot, const ui::Rect& r, bool hovered, bool pressed);
    void drawHome(const Layout& lay);
    void drawLevelSelect(const Layout& lay);
    void drawGame(const Layout& lay);
    void drawWidePanel(const Layout& lay, float time);
    void drawCompactBars(const Layout& lay);
    void drawBoard(const Layout& lay, float time);
    void drawAnimatingBoard(const ui::Rect& board, float cell, float time);
    void drawTile(int kind, game::Special special, game::Block block, float cx, float cy, float cell,
                  float scale, float alpha, float time, bool selected, bool hinted, float squash = 0.0f);
    void drawSpecialBadge(game::Special special, float cx, float cy, float half, float alpha, float time);
    void drawCrate(float cx, float cy, float size, float alpha, float rotation = 0.0f);
    void drawStone(float cx, float cy, float size, float alpha);
    void drawEffects(const ui::Rect& board, float cell);
    void drawBanner(const ui::Rect& board, float cell);
    void drawOverlays(const Layout& lay);
    void drawPauseOverlay(const Layout& lay);
    void drawHelpOverlay(const Layout& lay);
    void drawResultOverlay(const Layout& lay);
    void drawToast(const Layout& lay);
    void drawButtonsAndHits(const Layout& lay);

    // UI primitives shared by scenes.
    void drawButton(int id, const ui::Rect& r, const std::wstring& label, int style, bool enabled = true,
                    const std::wstring& badge = L"", float fontSize = 16.0f);
    void drawIconButton(int id, const ui::Rect& r, const std::wstring& label, int style, bool enabled = true,
                        const std::wstring& sub = L"");
    void drawStar(float cx, float cy, float radius, ui::Color fill, float rotationDeg = -90.0f);
    void drawStarIcon(float cx, float cy, float radius, int filled, bool dim = false);
    void drawLock(float cx, float cy, float size, ui::Color color);
    void drawMusicIcon(float cx, float cy, float size, ui::Color color);
    void drawSfxIcon(float cx, float cy, float size, ui::Color color);
    void drawPanel(const ui::Rect& r, float radius, float shadow = 1.0f);
    void drawPill(const ui::Rect& r, const std::wstring& text, float px, ui::Color bg, ui::Color fg,
                  DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_BOLD);
    std::wstring formatNumber(int value) const;
    int remainingCrates() const;

    // ---- Members ---------------------------------------------------------
    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    bool running_ = true;
    bool maximized_ = false;

    ui::Graphics gfx_;
    audio::Audio audio_;
    float dpi_ = 96.0f;

    enum class Screen { Home, Levels, Game };
    enum class Overlay { None, Pause, Help, Result };
    Screen screen_ = Screen::Home;
    Overlay overlay_ = Overlay::None;
    Overlay helpReturn_ = Overlay::None;
    int levelIndex_ = 0;
    std::unique_ptr<game::Engine> engine_;
    uint32_t seedCounter_ = 0;
    LaunchOptions options_;
    bool demo_ = false;
    float demoDelay_ = 0.8f;
    uint32_t demoRng_ = 0x51F0A11u;

    // Profile
    struct Profile {
        int unlocked = 1;
        bool music = true;
        bool sfx = true;
        std::array<int, game::kLevelCount> stars{};
        std::array<int, game::kLevelCount> best{};
    };
    Profile profile_;
    std::wstring profilePath_;
    bool profileDirty_ = false;

    // Level select page.
    int selectChapter_ = 0;
    int levelPage_ = 0;

    // Game / board state.
    game::Board displayBoard_{};
    std::vector<game::Step> pending_;
    size_t stepIndex_ = 0;
    bool animating_ = false;
    game::Step activeStep_{};
    game::Board stepBefore_{};
    float stepTime_ = 0.0f;
    float stepDuration_ = 0.2f;
    float settleDelay_ = 0.0f; // small gap after the final clear before result
    bool moveResolved_ = false;

    int selected_ = -1;
    int hintA_ = -1, hintB_ = -1;
    float hintTime_ = 0.0f;
    float idleTime_ = 0.0f; // seconds without a move; drives the idle hint nudge
    bool pressedOnBoard_ = false;
    bool dragging_ = false;
    int dragCell_ = -1;
    float pressX_ = 0.0f, pressY_ = 0.0f;
    float boardPressTime_ = 0.0f;
    // Avatar dragging: the picked-up tile follows the pointer in DIP, then either
    // hands its offset to the swap animation or springs back to its cell.
    float dragDX_ = 0.0f, dragDY_ = 0.0f;
    float dragSnapX_ = 0.0f, dragSnapY_ = 0.0f;
    float dragSnapT_ = 0.0f, dragSnapDur_ = 0.13f;
    int dragSnapCell_ = -1;
    float swapFromDX_ = 0.0f, swapFromDY_ = 0.0f;
    int swapFromCell_ = -1;
    bool pressTogglesOff_ = false; // pressing the already-selected tile deselects on release

    // Effects (board-space coordinates in cells; x/y are cell centers).
    struct Particle {
        float x = 0, y = 0, vx = 0, vy = 0;
        float life = 0, maxLife = 0;
        float size = 0.1f;
        float rot = 0, spin = 0;
        ui::Color color{};
        int shape = 0; // 0 circle, 1 rounded square, 2 star, 3 spark line
    };
    struct Ring {
        float x = 0, y = 0, life = 0, maxLife = 0;
        float maxRadius = 1.0f;
        float width = 0.1f;
        ui::Color color{};
    };
    // Per-cell clear burst: a white flash plus radiating spokes when a tile pops.
    struct Burst {
        float x = 0, y = 0;
        float life = 0, maxLife = 0.32f;
        float maxRadius = 0.6f;
        float rot = 0;
        int rays = 8;
        int kind = 0; // 0 = star flare, 1 = bomb fireball, 2 = big blast swirl
        ui::Color color{};
    };
    // Super-animal beam: expands outward from the board centre along a blasted
    // row (0), column (1), main diagonal (2) or anti-diagonal (3).
    struct Beam {
        int kind = 0;
        int index = 0;
        float life = 0, maxLife = 0.34f;
        ui::Color color{};
    };
    struct FloatText {
        std::wstring text;
        float x = 0, y = 0;
        float life = 0, maxLife = 0;
        float px = 20.0f;
        float rise = 1.2f;
        ui::Color color{};
        bool shadow = true;
    };
    std::vector<Particle> particles_;
    std::vector<Ring> rings_;
    std::vector<FloatText> floats_;
    std::vector<Burst> bursts_;
    std::vector<Beam> beams_;

    // Banner, toast, shake, overlay timing.
    std::wstring bannerText_;
    float bannerTime_ = 0.0f;
    float bannerDuration_ = 1.2f;
    ui::Color bannerColor_{};
    std::wstring toastText_;
    float toastTime_ = 0.0f;
    float toastDuration_ = 1.6f;
    float shakeTime_ = 0.0f;
    float shakeDuration_ = 0.25f;
    float shakeMag_ = 0.0f;
    float overlayTime_ = 0.0f;
    int resultStars_ = 0;
    int resultScore_ = 0;
    int resultBestBefore_ = 0;
    int resultPrevStars_ = 0;
    bool resultNewBest_ = false;
    bool resultWon_ = false;
    bool resultAllClear_ = false;
    int resultStarSfxPlayed_ = 0;
    float resultDelay_ = 0.0f;
    float now_ = 0.0f;

    struct Hit {
        int id = 0;
        ui::Rect rect{};
        bool enabled = true;
    };

    // Layout snapshot from the last render, used for hit testing and input.
    Layout layout_{};
    std::vector<Hit> hits_;
    int hoverHit_ = 0;
    int pressedHit_ = 0;
    bool mouseInside_ = false;
    float mouseX_ = -10000.0f, mouseY_ = -10000.0f;
    bool trackingMouse_ = false;
    RECT restoreRect_{};
    bool hasRestoreRect_ = false;
};

// Self-test entry: validates the 100-level table, embedded assets and rules
// without opening a window. Writes a log next to the executable.
int runSelfTest(const std::wstring& logPath);

} // namespace app
