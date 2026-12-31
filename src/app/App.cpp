// SPDX-License-Identifier: MIT
// AnimalPop application logic: window, input, flow, animation timing, profile.
#include "app/App.h"

#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "app/Theme.h"
#include "resource.h"

namespace app {

using namespace theme;

namespace {

constexpr const wchar_t* kWindowClass = L"AnimalPopMainWindow";
constexpr const wchar_t* kWindowTitle = L"动物消消乐 · AnimalPop";
constexpr UINT_PTR kFrameTimer = 1;

float easeOutCubicF(float t) { return easeOutCubic(t); }

void ensureDirectory(const std::wstring& dir) {
    if (dir.empty()) return;
    std::wstring current;
    for (size_t i = 0; i < dir.size(); ++i) {
        const wchar_t ch = dir[i];
        current.push_back(ch);
        if (ch == L'\\' || ch == L'/') {
            if (current.size() > 3) CreateDirectoryW(current.c_str(), nullptr);
        }
    }
    CreateDirectoryW(dir.c_str(), nullptr);
}

} // namespace

App::App() = default;
App::~App() = default;

int App::run(HINSTANCE instance, const LaunchOptions& options) {
    options_ = options;
    demo_ = options.demo;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    loadProfile();
    audio_.setMusicOn(profile_.music);
    audio_.setSfxOn(profile_.sfx);
    audio_.init();
    if (!createWindow(instance, options.width, options.height)) {
        audio_.shutdown();
        CoUninitialize();
        return 1;
    }
    gfx_.init(hwnd_, dpi_);
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    gfx_.resize(static_cast<UINT>(rc.right - rc.left), static_cast<UINT>(rc.bottom - rc.top));

    const bool wantGame = (options.startLevel >= 1 && options.startLevel <= game::kLevelCount) || options.screen == L"game";
    if (wantGame) {
        int li = (options.startLevel >= 1 && options.startLevel <= game::kLevelCount)
                     ? options.startLevel - 1
                     : std::clamp(profile_.unlocked - 1, 0, game::kLevelCount - 1);
        startLevel(li, false);
    } else if (options.screen == L"levels") {
        screen_ = Screen::Levels;
        overlay_ = Overlay::None;
        selectChapter_ = std::clamp((profile_.unlocked - 1) / game::kLevelsPerChapter, 0, game::kChapterCount - 1);
    } else {
        screen_ = Screen::Home;
        overlay_ = Overlay::None;
    }

    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);
    SetTimer(hwnd_, kFrameTimer, 16, nullptr);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    saveProfile();
    audio_.shutdown();
    gfx_.shutdown();
    CoUninitialize();
    return 0;
}

// ===========================================================================
// Win32 plumbing
// ===========================================================================
LRESULT CALLBACK App::WndProcStatic(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    App* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<App*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        if (self) self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->wndProc(hwnd, msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

ui::Rect App::titleButtonRect(int slot, float width) const {
    const float x = width - kTitleButtonW * static_cast<float>(kTitleButtonCount - slot);
    return ui::makeRect(x, 0.0f, kTitleButtonW, kTitleBarH);
}

LRESULT App::wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_NCCALCSIZE: {
        if (wp) {
            auto* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(lp);
            if (IsZoomed(hwnd)) {
                const UINT dpi = GetDpiForWindow(hwnd);
                const UINT fx = GetSystemMetricsForDpi(SM_CXFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
                const UINT fy = GetSystemMetricsForDpi(SM_CYFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
                params->rgrc[0].left += static_cast<LONG>(fx);
                params->rgrc[0].right -= static_cast<LONG>(fx);
                params->rgrc[0].top += static_cast<LONG>(fy);
                params->rgrc[0].bottom -= static_cast<LONG>(fy);
            }
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    case WM_NCHITTEST: {
        if (IsZoomed(hwnd)) return HTCLIENT;
        POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(hwnd, &p);
        // Hit-testing works in 96-DPI logical units; the client pixels are scaled by the DPI.
        const float hitScale = 96.0f / std::max(96.0f, dpi_);
        const float x = static_cast<float>(p.x) * hitScale;
        const float y = static_cast<float>(p.y) * hitScale;
        const D2D1_SIZE_F sz = gfx_.size();
        const float W = sz.width > 0 ? sz.width : layout_.W;
        const float H = sz.height > 0 ? sz.height : layout_.H;
        const float edge = 6.0f;
        const bool left = x >= 0 && x < edge;
        const bool right = x > W - edge && x <= W;
        const bool top = y >= 0 && y < edge;
        const bool bottom = y > H - edge && y <= H;
        if (top && left) return HTTOPLEFT;
        if (top && right) return HTTOPRIGHT;
        if (bottom && left) return HTBOTTOMLEFT;
        if (bottom && right) return HTBOTTOMRIGHT;
        if (left) return HTLEFT;
        if (right) return HTRIGHT;
        if (top) return HTTOP;
        if (bottom) return HTBOTTOM;
        if (y >= 0 && y < kTitleBarH) {
            for (int slot = 0; slot < kTitleButtonCount; ++slot) {
                if (titleButtonRect(slot, W).contains(x, y)) return HTCLIENT;
            }
            return HTCAPTION;
        }
        return HTCLIENT;
    }
    case WM_GETMINMAXINFO: {
        auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
        UINT dpi = GetDpiForWindow(hwnd);
        if (dpi == 0) dpi = 96;
        mmi->ptMinTrackSize.x = MulDiv(660, static_cast<int>(dpi), 96);
        mmi->ptMinTrackSize.y = MulDiv(560, static_cast<int>(dpi), 96);
        return 0;
    }
    case WM_SIZE: {
        gfx_.resize(LOWORD(lp), HIWORD(lp));
        maximized_ = IsZoomed(hwnd) != FALSE;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_DPICHANGED: {
        // Per-monitor DPI: keep the 800x600 logical layout and scale the window
        // (and every drawing primitive) by the new monitor DPI.
        dpi_ = static_cast<float>(HIWORD(wp));
        if (dpi_ <= 0.0f) dpi_ = 96.0f;
        const RECT* suggested = reinterpret_cast<const RECT*>(lp);
        if (suggested) {
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                         suggested->right - suggested->left, suggested->bottom - suggested->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        gfx_.setDpi(dpi_);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        gfx_.resize(static_cast<UINT>(rc.right - rc.left), static_cast<UINT>(rc.bottom - rc.top));
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        onPaint();
        return 0;
    case WM_TIMER:
        if (wp == kFrameTimer) onTimer();
        return 0;
    case WM_MOUSEMOVE: {
        const float ms = 96.0f / std::max(96.0f, dpi_);
        onMouseMove(static_cast<float>(GET_X_LPARAM(lp)) * ms, static_cast<float>(GET_Y_LPARAM(lp)) * ms);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        SetFocus(hwnd);
        const float ms = 96.0f / std::max(96.0f, dpi_);
        onMouseDown(static_cast<float>(GET_X_LPARAM(lp)) * ms, static_cast<float>(GET_Y_LPARAM(lp)) * ms);
        return 0;
    }
    case WM_LBUTTONUP: {
        const float ms = 96.0f / std::max(96.0f, dpi_);
        onMouseUp(static_cast<float>(GET_X_LPARAM(lp)) * ms, static_cast<float>(GET_Y_LPARAM(lp)) * ms);
        return 0;
    }
    case WM_RBUTTONDOWN: {
        if (screen_ == Screen::Game && overlay_ == Overlay::None) clearSelection();
        return 0;
    }
    case WM_MOUSELEAVE:
        onMouseLeave();
        return 0;
    case WM_MOUSEWHEEL:
        onWheel(GET_WHEEL_DELTA_WPARAM(wp));
        return 0;
    case WM_KEYDOWN:
        onKeyDown(wp, lp);
        return 0;
    case WM_CLOSE:
        saveProfile();
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, kFrameTimer);
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

bool App::createWindow(HINSTANCE instance, int width, int height) {
    instance_ = instance;
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &App::WndProcStatic;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP));
    wc.hIconSm = wc.hIcon;
    wc.lpszClassName = kWindowClass;
    RegisterClassExW(&wc); // ok if already registered

    // All window geometry is specified in 96-DPI logical units ("DIP"): the
    // default 800x600 client area is scaled by the system DPI, so at 100% the
    // window is 800x600 px and at 200% it is 1600x1200 px with the same layout.
    UINT sysDpi = GetDpiForSystem();
    if (sysDpi == 0) sysDpi = 96;
    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    const int waW = wa.right - wa.left;
    const int waH = wa.bottom - wa.top;
    const int waDipW = MulDiv(waW, 96, static_cast<int>(sysDpi));
    const int waDipH = MulDiv(waH, 96, static_cast<int>(sysDpi));
    const int margin = 20;
    const bool explicitSize = (width > 0 && height > 0);
    int wDip = width > 0 ? width : 800;
    int hDip = height > 0 ? height : 600;
    if (!explicitSize) {
        wDip = std::min(wDip, std::max(660, waDipW - margin * 2));
        hDip = std::min(hDip, std::max(560, waDipH - margin * 2));
    }
    wDip = std::max(wDip, 660);
    hDip = std::max(hDip, 560);
    const int wPx = MulDiv(wDip, static_cast<int>(sysDpi), 96);
    const int hPx = MulDiv(hDip, static_cast<int>(sysDpi), 96);
    const int x = wa.left + (waW - wPx) / 2;
    const int y = wa.top + (waH - hPx) / 2;

    hwnd_ = CreateWindowExW(WS_EX_APPWINDOW, kWindowClass, kWindowTitle,
                            WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU,
                            x, y, wPx, hPx, nullptr, nullptr, instance, this);
    if (!hwnd_) return false;
    dpi_ = static_cast<float>(GetDpiForWindow(hwnd_));
    if (dpi_ <= 0.0f) dpi_ = static_cast<float>(sysDpi);
    return true;
}

void App::onPaint() {
    PAINTSTRUCT ps{};
    BeginPaint(hwnd_, &ps);
    render(0.0f);
    EndPaint(hwnd_, &ps);
}

void App::onTimer() {
    static LARGE_INTEGER freq{};
    static LARGE_INTEGER last{};
    static bool started = false;
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    if (!started) {
        QueryPerformanceFrequency(&freq);
        last = now;
        started = true;
    }
    float dt = static_cast<float>(now.QuadPart - last.QuadPart) / static_cast<float>(freq.QuadPart);
    last = now;
    dt = std::clamp(dt, 0.0f, 0.05f);
    if (IsIconic(hwnd_)) return;
    tick(dt);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

// ===========================================================================
// Profile
// ===========================================================================
void App::loadProfile() {
    profile_ = Profile{};
    if (!options_.profilePath.empty()) {
        profilePath_ = options_.profilePath;
    } else {
        wchar_t buf[MAX_PATH]{};
        const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH);
        std::wstring base = (n > 0 && n < MAX_PATH) ? std::wstring(buf, n) : L".";
        profilePath_ = base + L"\\AnimalPop\\profile.ini";
    }
    const size_t slash = profilePath_.find_last_of(L"\\/");
    if (slash != std::wstring::npos) ensureDirectory(profilePath_.substr(0, slash));

    const wchar_t* sec = L"profile";
    profile_.unlocked = std::clamp(static_cast<int>(GetPrivateProfileIntW(sec, L"unlocked", 1, profilePath_.c_str())), 1, game::kLevelCount);
    // Sound is opt-in for now: fresh profiles start muted and the title-bar
    // music / SFX toggles turn it on (the choice is saved to the profile).
    profile_.music = GetPrivateProfileIntW(sec, L"music", 0, profilePath_.c_str()) != 0;
    profile_.sfx = GetPrivateProfileIntW(sec, L"sfx", 0, profilePath_.c_str()) != 0;
    for (int i = 0; i < game::kLevelCount; ++i) {
        const std::wstring idx = std::to_wstring(i + 1);
        const std::wstring ks = L"stars_" + idx;
        const std::wstring kb = L"best_" + idx;
        profile_.stars[static_cast<size_t>(i)] = std::clamp(static_cast<int>(GetPrivateProfileIntW(sec, ks.c_str(), 0, profilePath_.c_str())), 0, 3);
        profile_.best[static_cast<size_t>(i)] = std::max(0, static_cast<int>(GetPrivateProfileIntW(sec, kb.c_str(), 0, profilePath_.c_str())));
        if (profile_.stars[static_cast<size_t>(i)] > 0) {
            profile_.unlocked = std::max(profile_.unlocked, std::min(game::kLevelCount, i + 2));
        }
    }
}

void App::saveProfile() {
    if (profilePath_.empty()) return;
    const wchar_t* sec = L"profile";
    auto putInt = [&](const std::wstring& key, int value) {
        const std::wstring s = std::to_wstring(value);
        WritePrivateProfileStringW(sec, key.c_str(), s.c_str(), profilePath_.c_str());
    };
    putInt(L"unlocked", profile_.unlocked);
    putInt(L"music", profile_.music ? 1 : 0);
    putInt(L"sfx", profile_.sfx ? 1 : 0);
    for (int i = 0; i < game::kLevelCount; ++i) {
        const std::wstring idx = std::to_wstring(i + 1);
        putInt(L"stars_" + idx, profile_.stars[static_cast<size_t>(i)]);
        putInt(L"best_" + idx, profile_.best[static_cast<size_t>(i)]);
    }
    profileDirty_ = false;
}

void App::updateProfileAfterResult(bool won, int stars, int score) {
    const int li = std::clamp(levelIndex_, 0, game::kLevelCount - 1);
    const size_t idx = static_cast<size_t>(li);
    resultWon_ = won;
    resultStars_ = won ? std::clamp(stars, 0, 3) : 0;
    resultScore_ = score;
    resultBestBefore_ = profile_.best[idx];
    resultPrevStars_ = profile_.stars[idx];
    resultNewBest_ = score > resultBestBefore_;
    resultAllClear_ = won && li == game::kLevelCount - 1;
    resultStarSfxPlayed_ = 0;

    bool changed = false;
    if (score > profile_.best[idx]) { profile_.best[idx] = score; changed = true; }
    if (won) {
        const int ns = std::max(profile_.stars[idx], resultStars_);
        if (ns != profile_.stars[idx]) { profile_.stars[idx] = ns; changed = true; }
        const int newUnlocked = (li + 1 >= game::kLevelCount) ? game::kLevelCount : std::min(game::kLevelCount, li + 2);
        if (newUnlocked > profile_.unlocked) { profile_.unlocked = newUnlocked; changed = true; }
    }
    if (changed) saveProfile();
}

// ===========================================================================
// Flow
// ===========================================================================
uint32_t App::nextSeed() {
    LARGE_INTEGER li{};
    QueryPerformanceCounter(&li);
    ++seedCounter_;
    uint64_t x = static_cast<uint64_t>(li.QuadPart) ^ (static_cast<uint64_t>(seedCounter_) * 0x9E3779B97F4A7C15ull);
    x ^= x >> 33;
    x *= 0xff51afd7ed558ccdull;
    x ^= x >> 33;
    x *= 0xc4ceb9fe1a85ec53ull;
    x ^= x >> 33;
    uint32_t s = static_cast<uint32_t>(x ^ (x >> 32));
    return s ? s : 0xA11CE5u;
}

void App::clearSelection() {
    selected_ = -1;
    dragging_ = false;
    pressedOnBoard_ = false;
    dragCell_ = -1;
    dragDX_ = dragDY_ = 0.0f;
    pressTogglesOff_ = false;
}

void App::goHome() {
    screen_ = Screen::Home;
    overlay_ = Overlay::None;
    helpReturn_ = Overlay::None;
    pressedHit_ = 0;
    clearSelection();
}

void App::openLevelSelect() {
    playSfx(IDR_SFX_CLICK);
    screen_ = Screen::Levels;
    overlay_ = Overlay::None;
    helpReturn_ = Overlay::None;
    pressedHit_ = 0;
    selectChapter_ = std::clamp((profile_.unlocked - 1) / game::kLevelsPerChapter, 0, game::kChapterCount - 1);
    clearSelection();
}

void App::startLevel(int levelIndex, bool) {
    levelIndex_ = std::clamp(levelIndex, 0, game::kLevelCount - 1);
    engine_ = std::make_unique<game::Engine>(nextSeed(), levelIndex_);
    displayBoard_ = engine_->board();
    pending_.clear();
    stepIndex_ = 0;
    animating_ = false;
    activeStep_ = game::Step{};
    stepBefore_ = displayBoard_;
    stepTime_ = 0.0f;
    settleDelay_ = 0.0f;
    selected_ = -1;
    pressTogglesOff_ = false;
    hintA_ = hintB_ = -1;
    hintTime_ = 0.0f;
    particles_.clear();
    rings_.clear();
    floats_.clear();
    bursts_.clear();
    beams_.clear();
    bannerText_.clear();
    bannerTime_ = 0.0f;
    shakeTime_ = 0.0f;
    overlay_ = Overlay::None;
    helpReturn_ = Overlay::None;
    overlayTime_ = 0.0f;
    screen_ = Screen::Game;
    dragging_ = false;
    pressedOnBoard_ = false;
    pressedHit_ = 0;
    hoverHit_ = 0;
    demoDelay_ = 0.9f;
    dragCell_ = -1;
    dragDX_ = dragDY_ = 0.0f;
    dragSnapT_ = 0.0f;
    dragSnapCell_ = -1;
    swapFromCell_ = -1;
    swapFromDX_ = swapFromDY_ = 0.0f;
    maximized_ = IsZoomed(hwnd_) != FALSE;
}

void App::restartLevel() {
    playSfx(IDR_SFX_CLICK);
    startLevel(levelIndex_);
}

void App::openHelp() {
    if (overlay_ == Overlay::Help) return;
    playSfx(IDR_SFX_CLICK);
    helpReturn_ = (overlay_ == Overlay::Pause) ? Overlay::Pause : Overlay::None;
    overlay_ = Overlay::Help;
    overlayTime_ = 0.0f;
    pressedHit_ = 0;
    pressedOnBoard_ = false;
    dragging_ = false;
}

void App::closeHelp() {
    playSfx(IDR_SFX_CLICK);
    overlay_ = helpReturn_;
    helpReturn_ = Overlay::None;
    overlayTime_ = 0.0f;
    pressedHit_ = 0;
}

void App::openPause() {
    if (screen_ != Screen::Game || overlay_ != Overlay::None) return;
    playSfx(IDR_SFX_CLICK);
    overlay_ = Overlay::Pause;
    overlayTime_ = 0.0f;
    pressedHit_ = 0;
    pressedOnBoard_ = false;
    dragging_ = false;
}

void App::resumeFromPause() {
    if (overlay_ != Overlay::Pause) return;
    playSfx(IDR_SFX_CLICK);
    overlay_ = Overlay::None;
    overlayTime_ = 0.0f;
    pressedHit_ = 0;
}

void App::finishMove() {
    animating_ = false;
    selected_ = -1;
    activeStep_ = game::Step{};
    hintA_ = hintB_ = -1;
    hintTime_ = 0.0f;
    if (!engine_) return;
    if (engine_->state() != game::GameState::Playing) {
        settleDelay_ = 0.32f;
    } else {
        settleDelay_ = 0.0f;
    }
}

void App::openResult() {
    if (!engine_ || overlay_ == Overlay::Result) return;
    const game::GameState st = engine_->state();
    if (st == game::GameState::Playing) return;
    overlay_ = Overlay::Result;
    overlayTime_ = 0.0f;
    pressedHit_ = 0;
    clearSelection();
    const bool won = st == game::GameState::Won;
    const int score = engine_->score();
    const int stars = engine_->starsForScore(score);
    updateProfileAfterResult(won, stars, score);
    playSfx(won ? IDR_SFX_WIN : IDR_SFX_LOSE);
}

void App::setLevelPage(int page) {
    page = std::clamp(page, 0, game::kChapterCount - 1);
    if (page == selectChapter_) return;
    playSfx(IDR_SFX_CLICK);
    selectChapter_ = page;
}

// ===========================================================================
// Audio / toast
// ===========================================================================
void App::playSfx(int resId) {
    audio_.play(resId);
}

void App::toggleMusic() {
    profile_.music = !profile_.music;
    audio_.setMusicOn(profile_.music);
    saveProfile();
    toast(profile_.music ? L"音乐已开启" : L"音乐已关闭");
    playSfx(IDR_SFX_CLICK);
}

void App::toggleSfx() {
    profile_.sfx = !profile_.sfx;
    audio_.setSfxOn(profile_.sfx);
    saveProfile();
    if (profile_.sfx) playSfx(IDR_SFX_CLICK);
    toast(profile_.sfx ? L"音效已开启" : L"音效已关闭");
}

void App::toast(const std::wstring& text, float seconds) {
    toastText_ = text;
    toastDuration_ = std::max(0.5f, seconds);
    toastTime_ = toastDuration_;
}

// ===========================================================================
// Update
// ===========================================================================
float App::durationFor(const game::Step& step) const {
    switch (step.type) {
    case game::StepType::Swap:
        return 0.16f;
    case game::StepType::SwapBack:
        return 0.17f;
    case game::StepType::Clear:
        return step.bigEffect ? 0.36f : 0.26f;
    case game::StepType::Fall: {
        int maxFall = 0;
        for (int i = 0; i < game::kCells; ++i) maxFall = std::max(maxFall, static_cast<int>(step.fall[i]));
        return 0.17f + std::min(0.15f, 0.010f * static_cast<float>(maxFall));
    }
    case game::StepType::Shuffle:
        return 0.34f;
    default:
        return 0.1f;
    }
}

void App::addParticlesForCell(int cell, bool crate, int amount) {
    const float cx = static_cast<float>(game::colOf(cell)) + 0.5f;
    const float cy = static_cast<float>(game::rowOf(cell)) + 0.5f;
    uint32_t state = 0x1234567u + static_cast<uint32_t>(cell * 7919) + static_cast<uint32_t>(particles_.size() * 131u) + seedCounter_ * 17u;
    auto rnd = [&state]() -> float {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<float>(state & 0xFFFFFFu) / static_cast<float>(0x1000000u);
    };
    ui::Color base = crate ? ui::hex(0xC58A4E) : animal(stepBefore_[static_cast<size_t>(cell)].kind).accent;
    for (int i = 0; i < amount; ++i) {
        Particle p;
        p.x = cx + (rnd() - 0.5f) * 0.5f;
        p.y = cy + (rnd() - 0.5f) * 0.5f;
        const float ang = rnd() * 6.2831853f;
        const float speed = 1.1f + rnd() * 2.9f;
        p.vx = std::cos(ang) * speed;
        p.vy = std::sin(ang) * speed - 1.0f;
        p.maxLife = 0.34f + rnd() * 0.36f;
        p.life = p.maxLife;
        p.size = 0.060f + rnd() * 0.095f;
        p.rot = rnd() * 6.2831853f;
        p.spin = (rnd() - 0.5f) * 11.0f;
        const ui::Color palette[4] = {base, ui::hex(0xFFD35C), ui::hex(0xFFF4D6), ui::mix(base, ui::hex(0xFFFFFF), 0.55f)};
        p.color = palette[static_cast<int>(rnd() * 4.0f) % 4];
        p.shape = crate ? (static_cast<int>(rnd() * 2.0f)) : (static_cast<int>(rnd() * 6.0f));
        if (p.shape == 5) p.color = ui::hex(0xFFFFFF);
        if (particles_.size() < 700) particles_.push_back(p);
    }
}

void App::beginStep() {
    const game::Step& st = pending_[stepIndex_];
    activeStep_ = st;
    stepTime_ = 0.0f;
    stepDuration_ = durationFor(st);
    stepBefore_ = displayBoard_;

    switch (st.type) {
    case game::StepType::Swap:
        playSfx(IDR_SFX_SWAP);
        break;
    case game::StepType::SwapBack:
        playSfx(IDR_SFX_INVALID);
        break;
    case game::StepType::Clear: {
        int soundRes = IDR_SFX_MATCH1;
        switch (st.sound) {
        case game::StepSound::Match: soundRes = IDR_SFX_MATCH1 + std::clamp(st.soundTier - 1, 0, 3); break;
        case game::StepSound::Combo: soundRes = IDR_SFX_COMBO; break;
        case game::StepSound::Special: soundRes = IDR_SFX_SPECIAL; break;
        case game::StepSound::Rocket: soundRes = IDR_SFX_ROCKET; break;
        case game::StepSound::Bomb: soundRes = IDR_SFX_BOMB; break;
        case game::StepSound::Rainbow: soundRes = IDR_SFX_RAINBOW; break;
        case game::StepSound::Lightning: soundRes = IDR_SFX_LIGHTNING; break;
        default: break;
        }
        playSfx(soundRes);
        if (st.cratesBroken > 0) playSfx(IDR_SFX_CRATE);

        float sumX = 0.0f, sumY = 0.0f;
        int affectCount = 0;
        for (int i = 0; i < game::kCells; ++i) {
            const bool clearing = st.clearing[i] != 0;
            const bool crate = st.crateBreaking[i] != 0;
            if (!clearing && !crate) continue;
            const bool big = st.bigEffect;
            addParticlesForCell(i, crate && !clearing, big ? 14 : 9);
            // Explosion burst: white flash + radiating spokes on every popped tile.
            Burst b;
            b.x = static_cast<float>(game::colOf(i)) + 0.5f;
            b.y = static_cast<float>(game::rowOf(i)) + 0.5f;
            b.maxLife = big ? 0.40f : 0.30f;
            b.life = b.maxLife;
            b.maxRadius = big ? 0.95f : 0.62f;
            b.rot = static_cast<float>(i) * 2.39996f;
            b.rays = 7 + (i & 3);
            b.kind = (st.bigEffect && st.sound == game::StepSound::Bomb && clearing) ? 1 : 0;
            if (crate && !clearing) {
                b.color = ui::hex(0xC58A4E);
            } else {
                const int kind = stepBefore_[static_cast<size_t>(i)].kind;
                b.color = kind >= 0 ? animal(kind).accent : ui::hex(0xFFD35C);
            }
            if (bursts_.size() < 96) bursts_.push_back(b);
            // Small shockwave ring escaping each popped cell.
            Ring nr;
            nr.x = b.x;
            nr.y = b.y;
            nr.maxLife = big ? 0.40f : 0.26f;
            nr.life = nr.maxLife;
            nr.maxRadius = big ? 0.95f : 0.55f;
            nr.width = 0.085f;
            nr.color = b.color;
            if (rings_.size() < 40) rings_.push_back(nr);
            sumX += static_cast<float>(game::colOf(i)) + 0.5f;
            sumY += static_cast<float>(game::rowOf(i)) + 0.5f;
            ++affectCount;
        }
        if (st.bigEffect) {
            for (int i = 0; i < game::kCells; ++i) {
                if (st.pop[i] && stepBefore_[static_cast<size_t>(i)].kind < 0) addParticlesForCell(i, false, 3);
            }
            // Beam along every fully blasted row / column / diagonal.
            int rowCnt[game::kRows] = {};
            int colCnt[game::kCols] = {};
            int diagA = 0, diagB = 0;
            for (int i = 0; i < game::kCells; ++i) {
                if (!st.clearing[i]) continue;
                const int r = game::rowOf(i), c = game::colOf(i);
                if (r >= 0 && r < game::kRows) ++rowCnt[r];
                if (c >= 0 && c < game::kCols) ++colCnt[c];
                if (r == c) ++diagA;
                if (r + c == game::kCols - 1) ++diagB;
            }
            ui::Color bc = ui::hex(0xFFB36B);
            if (st.sound == game::StepSound::Bomb) bc = ui::hex(0xE6A0FF);
            else if (st.sound == game::StepSound::Lightning) bc = ui::hex(0x8FE3FF);
            else if (st.sound == game::StepSound::Rainbow) bc = ui::hex(0xFFE27A);
            auto addBeam = [&](int kind, int index) {
                if (beams_.size() >= 16) return;
                Beam bm;
                bm.kind = kind;
                bm.index = index;
                bm.maxLife = 0.36f;
                bm.life = bm.maxLife;
                bm.color = bc;
                beams_.push_back(bm);
            };
            for (int r = 0; r < game::kRows; ++r) if (rowCnt[r] >= 5) addBeam(0, r);
            for (int c = 0; c < game::kCols; ++c) if (colCnt[c] >= 5) addBeam(1, c);
            if (diagA >= 5) addBeam(2, 0);
            if (diagB >= 5) addBeam(3, 0);
        }
        if (affectCount > 0) {
            const float ax = sumX / static_cast<float>(affectCount);
            const float ay = sumY / static_cast<float>(affectCount);
            FloatText ft;
            ft.text = L"+" + formatNumber(st.scoreDelta);
            ft.x = ax;
            ft.y = ay - 0.1f;
            ft.maxLife = 0.95f;
            ft.life = ft.maxLife;
            ft.px = std::max(16.0f, (layout_.cell > 0 ? layout_.cell : 64.0f) * 0.38f);
            ft.rise = 1.35f;
            ft.color = (st.combo >= 2 || st.bigEffect) ? ui::hex(0xFFE27A) : ui::hex(0xFFFFFF);
            if (st.combo >= 2 || st.bigEffect) ft.px *= 1.18f;
            ft.shadow = true;
            if (floats_.size() < 40) floats_.push_back(ft);

            if (st.bigEffect) {
                ui::Color rc = ui::hex(0xFFE27A);
                if (st.sound == game::StepSound::Rocket) rc = ui::hex(0xFFB36B);
                else if (st.sound == game::StepSound::Bomb) rc = ui::hex(0xE6A0FF);
                else if (st.sound == game::StepSound::Lightning) rc = ui::hex(0x8FE3FF);
                else if (st.sound == game::StepSound::Rainbow) rc = ui::hex(0xFFE27A);
                Ring r;
                r.x = ax; r.y = ay; r.maxLife = 0.46f; r.life = r.maxLife;
                r.maxRadius = st.sound == game::StepSound::Rainbow ? 5.6f : 3.4f;
                r.width = 0.12f;
                r.color = rc;
                if (rings_.size() < 48) rings_.push_back(r);
                Ring r2 = r;
                r2.maxLife = 0.34f; r2.life = r2.maxLife; r2.maxRadius *= 0.62f; r2.width = 0.07f;
                r2.color = ui::hex(0xFFFFFF);
                if (rings_.size() < 48) rings_.push_back(r2);
                // Expanding swirl shockwave over the whole blast area.
                if (bursts_.size() < 96) {
                    Burst sw;
                    sw.x = ax;
                    sw.y = ay;
                    sw.kind = 2;
                    sw.maxLife = 0.46f;
                    sw.life = sw.maxLife;
                    sw.maxRadius = st.sound == game::StepSound::Rainbow ? 4.6f : 2.7f;
                    sw.color = rc;
                    bursts_.push_back(sw);
                }
            }
            if (st.bigEffect) {
                shakeDuration_ = 0.30f;
                shakeTime_ = shakeDuration_;
                shakeMag_ = std::clamp((layout_.cell > 0 ? layout_.cell : 64.0f) * 0.11f, 4.0f, 10.0f);
            }
        }

        if (!st.label.empty()) {
            bannerText_ = widenUtf8(st.label);
            bannerTime_ = 1.10f;
            bannerDuration_ = 1.10f;
            switch (st.sound) {
            case game::StepSound::Rocket: bannerColor_ = ui::hex(0xFFC27A); break;
            case game::StepSound::Bomb: bannerColor_ = ui::hex(0xE9B2FF); break;
            case game::StepSound::Lightning: bannerColor_ = ui::hex(0x9CE7FF); break;
            case game::StepSound::Rainbow: bannerColor_ = ui::hex(0xFFE27A); break;
            case game::StepSound::Special: bannerColor_ = ui::hex(0xA9F0C9); break;
            case game::StepSound::Combo: bannerColor_ = ui::hex(0xFFE27A); break;
            default: bannerColor_ = ui::hex(0xFFFFFF); break;
            }
        }
        // Bigger combos jolt the board even without a super animal.
        if (!st.bigEffect && st.combo >= 3) {
            shakeDuration_ = 0.20f;
            shakeTime_ = shakeDuration_;
            shakeMag_ = std::clamp((layout_.cell > 0 ? layout_.cell : 64.0f) * 0.05f, 2.5f, 5.0f);
        }
        break;
    }
    case game::StepType::Fall:
        break;
    case game::StepType::Shuffle:
        playSfx(IDR_SFX_SHUFFLE);
        break;
    default:
        break;
    }
}

void App::completeStep() {
    displayBoard_ = activeStep_.after;
    activeStep_.type = game::StepType::None;
    ++stepIndex_;
    swapFromCell_ = -1;
    swapFromDX_ = swapFromDY_ = 0.0f;
    if (stepIndex_ < pending_.size()) {
        beginStep();
    } else {
        pending_.clear();
        stepIndex_ = 0;
        finishMove();
    }
}

void App::updateEffects(float dt) {
    for (Particle& p : particles_) {
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.vy += 3.2f * dt;
        p.vx *= (1.0f - 0.8f * dt);
        p.rot += p.spin * dt;
        p.life -= dt;
    }
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(), [](const Particle& p) { return p.life <= 0.0f; }), particles_.end());
    for (Ring& r : rings_) r.life -= dt;
    rings_.erase(std::remove_if(rings_.begin(), rings_.end(), [](const Ring& r) { return r.life <= 0.0f; }), rings_.end());
    for (Burst& b : bursts_) b.life -= dt;
    bursts_.erase(std::remove_if(bursts_.begin(), bursts_.end(), [](const Burst& b) { return b.life <= 0.0f; }), bursts_.end());
    for (Beam& bm : beams_) bm.life -= dt;
    beams_.erase(std::remove_if(beams_.begin(), beams_.end(), [](const Beam& bm) { return bm.life <= 0.0f; }), beams_.end());
    for (FloatText& f : floats_) {
        f.y -= f.rise * dt;
        f.life -= dt;
    }
    floats_.erase(std::remove_if(floats_.begin(), floats_.end(), [](const FloatText& f) { return f.life <= 0.0f; }), floats_.end());
}

void App::tick(float dt) {
    now_ += dt;

    // Drag spring-back timer (runs even if an overlay opens mid-drag).
    if (dragSnapT_ > 0.0f) {
        dragSnapT_ = std::max(0.0f, dragSnapT_ - dt);
        if (dragSnapT_ <= 0.0f) dragSnapCell_ = -1;
    }

    // Overlay timer + result star chimes.
    if (overlay_ != Overlay::None) {
        overlayTime_ += dt;
        if (overlay_ == Overlay::Result && resultWon_) {
            for (int i = 0; i < resultStars_; ++i) {
                const float at = 0.42f + 0.30f * static_cast<float>(i);
                if (overlayTime_ >= at && resultStarSfxPlayed_ <= i) {
                    resultStarSfxPlayed_ = i + 1;
                    playSfx(IDR_SFX_STAR);
                }
            }
        }
    }

    if (toastTime_ > 0.0f) toastTime_ = std::max(0.0f, toastTime_ - dt);

    // Gameplay clock freezes under pause/help/result overlays.
    if (screen_ == Screen::Game && overlay_ == Overlay::None) {
        if (animating_) {
            stepTime_ += dt;
            int guard = 0;
            while (animating_ && stepTime_ >= stepDuration_ && guard++ < 4) {
                stepTime_ -= stepDuration_;
                completeStep();
            }
        }
        if (overlay_ == Overlay::None && settleDelay_ > 0.0f) {
            settleDelay_ -= dt;
            if (settleDelay_ <= 0.0f) {
                settleDelay_ = 0.0f;
                openResult();
            }
        }
        updateEffects(dt);
        if (bannerTime_ > 0.0f) bannerTime_ = std::max(0.0f, bannerTime_ - dt);
        if (shakeTime_ > 0.0f) shakeTime_ = std::max(0.0f, shakeTime_ - dt);
        if (hintTime_ > 0.0f) {
            hintTime_ = std::max(0.0f, hintTime_ - dt);
            if (hintTime_ <= 0.0f) { hintA_ = hintB_ = -1; }
        }

        // Idle nudge: after a few seconds without a move, show a hint pair,
        // like the reference match-3 games.
        if (!animating_ && settleDelay_ <= 0.0f && hintA_ < 0 && hintTime_ <= 0.0f && engine_ &&
            engine_->state() == game::GameState::Playing) {
            idleTime_ += dt;
            if (idleTime_ >= 8.0f) {
                int a = -1, b = -1;
                if (engine_->findHint(a, b)) {
                    hintA_ = a;
                    hintB_ = b;
                    hintTime_ = 4.0f;
                }
                idleTime_ = 0.0f;
            }
        } else {
            idleTime_ = 0.0f;
        }

        // Demo / QA autoplay: pick a random valid move, preferring super animals.
        if (demo_ && !animating_ && settleDelay_ <= 0.0f && engine_ && engine_->state() == game::GameState::Playing) {
            demoDelay_ -= dt;
            if (demoDelay_ <= 0.0f) {
                auto moves = engine_->allValidMoves();
                if (!moves.empty()) {
                    demoRng_ ^= demoRng_ << 13; demoRng_ ^= demoRng_ >> 17; demoRng_ ^= demoRng_ << 5;
                    std::pair<int, int> pick = moves[demoRng_ % moves.size()];
                    for (size_t t = 0; t < moves.size(); ++t) {
                        auto [a, b] = moves[t];
                        if (engine_->board()[a].special != game::Special::None || engine_->board()[b].special != game::Special::None) {
                            demoRng_ ^= demoRng_ << 13; demoRng_ ^= demoRng_ >> 17; demoRng_ ^= demoRng_ << 5;
                            if ((demoRng_ & 1u) != 0u) { pick = moves[t]; break; }
                        }
                    }
                    attemptSwap(pick.first, pick.second);
                }
                demoDelay_ = 0.72f;
            }
        }
    }

    if (mouseInside_) updateCursorShape();
}

// ===========================================================================
// Input
// ===========================================================================
int App::hitAt(float x, float y) const {
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
        if (it->enabled && it->rect.contains(x, y)) return it->id;
    }
    return HitNone;
}

void App::addHit(int id, const ui::Rect& r, bool enabled) {
    Hit h;
    h.id = id;
    h.rect = r;
    h.enabled = enabled;
    hits_.push_back(h);
}

void App::updateHover(float x, float y) {
    mouseX_ = x;
    mouseY_ = y;
    hoverHit_ = hitAt(x, y);
}

void App::updateCursorShape() {
    bool hand = false;
    if (mouseInside_) {
        if (hoverHit_ != HitNone) {
            hand = true;
        } else if (pressedOnBoard_ && dragging_) {
            hand = true;
        } else if (screen_ == Screen::Game && overlay_ == Overlay::None && !animating_ && settleDelay_ <= 0.0f &&
                   layout_.cell > 0.0f && engine_ && layout_.board.contains(mouseX_, mouseY_)) {
            const int c = static_cast<int>((mouseX_ - layout_.board.l) / layout_.cell);
            const int r = static_cast<int>((mouseY_ - layout_.board.t) / layout_.cell);
            if (r >= 0 && r < game::kRows && c >= 0 && c < game::kCols && engine_->board()[game::idx(r, c)].isAnimal()) hand = true;
        }
    }
    SetCursor(LoadCursorW(nullptr, hand ? IDC_HAND : IDC_ARROW));
}

void App::onMouseMove(float x, float y) {
    mouseInside_ = true;
    if (!trackingMouse_) {
        TRACKMOUSEEVENT tme{};
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = hwnd_;
        TrackMouseEvent(&tme);
        trackingMouse_ = true;
    }
    updateHover(x, y);
    updateCursorShape();
    if (pressedOnBoard_) boardMove(x, y);
}

void App::onMouseLeave() {
    mouseInside_ = false;
    trackingMouse_ = false;
    hoverHit_ = HitNone;
    SetCursor(LoadCursorW(nullptr, IDC_ARROW));
}

void App::onMouseDown(float x, float y) {
    mouseInside_ = true;
    updateHover(x, y);
    const int hit = hitAt(x, y);
    if (hit != HitNone) {
        pressedHit_ = hit;
        pressedOnBoard_ = false;
        SetCapture(hwnd_);
        return;
    }
    pressedHit_ = 0;
    if (screen_ == Screen::Game && overlay_ == Overlay::None) {
        boardPress(x, y);
        if (pressedOnBoard_) SetCapture(hwnd_);
    }
}

void App::onMouseUp(float x, float y) {
    updateHover(x, y);
    if (GetCapture() == hwnd_) ReleaseCapture();
    if (pressedHit_ != HitNone) {
        const int id = pressedHit_;
        pressedHit_ = HitNone;
        if (hitAt(x, y) == id) activateHit(id);
        updateHover(x, y);
        updateCursorShape();
        return;
    }
    if (pressedOnBoard_) boardRelease(x, y);
    updateHover(x, y);
    updateCursorShape();
}

void App::onWheel(int delta) {
    if (screen_ == Screen::Levels && overlay_ == Overlay::None) {
        if (delta < 0) setLevelPage(selectChapter_ + 1);
        else if (delta > 0) setLevelPage(selectChapter_ - 1);
    }
}

void App::onKeyDown(WPARAM key, LPARAM lp) {
    const bool isRepeat = (lp & (1 << 30)) != 0;

    if (key == VK_ESCAPE) {
        if (isRepeat) return;
        if (overlay_ == Overlay::Help) { closeHelp(); return; }
        if (overlay_ == Overlay::Pause) { resumeFromPause(); return; }
        if (overlay_ == Overlay::Result) {
            if (resultWon_) openLevelSelect();
            else { playSfx(IDR_SFX_CLICK); goHome(); }
            return;
        }
        if (screen_ == Screen::Game) { openPause(); return; }
        if (screen_ == Screen::Levels) { playSfx(IDR_SFX_CLICK); goHome(); return; }
        return;
    }

    if (key == VK_RETURN || key == VK_SPACE) {
        if (isRepeat) return;
        if (overlay_ == Overlay::Help) { closeHelp(); return; }
        if (overlay_ == Overlay::Pause) { resumeFromPause(); return; }
        if (overlay_ == Overlay::Result) { activateHit(HitResultPrimary); return; }
        if (screen_ == Screen::Home) { activateHit(HitHomePlay); return; }
        if (screen_ == Screen::Levels) {
            playSfx(IDR_SFX_CLICK);
            startLevel(std::clamp(profile_.unlocked - 1, 0, game::kLevelCount - 1));
            return;
        }
        return;
    }

    if (key == VK_F1) {
        if (isRepeat) return;
        if (overlay_ == Overlay::None || overlay_ == Overlay::Pause) openHelp();
        return;
    }

    if (key == VK_LEFT || key == VK_RIGHT) {
        if (screen_ == Screen::Levels && overlay_ == Overlay::None) {
            setLevelPage(selectChapter_ + (key == VK_RIGHT ? 1 : -1));
        }
        return;
    }

    if (key == 'H') {
        if (!isRepeat && screen_ == Screen::Game && overlay_ == Overlay::None) showHint();
        return;
    }
    if (key == 'R') {
        if (!isRepeat && screen_ == Screen::Game && overlay_ == Overlay::None) doShuffle();
        return;
    }
    if (key == 'M') {
        if (!isRepeat) toggleMusic();
        return;
    }
}

void App::boardPress(float x, float y) {
    if (screen_ != Screen::Game || overlay_ != Overlay::None || animating_ || settleDelay_ > 0.0f) return;
    if (!engine_ || engine_->state() != game::GameState::Playing || layout_.cell <= 0.0f) return;
    // A new press cancels any running spring-back.
    dragSnapT_ = 0.0f;
    dragSnapCell_ = -1;
    if (!layout_.board.contains(x, y)) {
        clearSelection();
        return;
    }
    const int c = static_cast<int>((x - layout_.board.l) / layout_.cell);
    const int r = static_cast<int>((y - layout_.board.t) / layout_.cell);
    if (r < 0 || r >= game::kRows || c < 0 || c >= game::kCols) return;
    const int i = game::idx(r, c);
    const game::Tile& tile = engine_->board()[i];
    if (!tile.isAnimal()) {
        // Stones and crates cannot be picked up.
        return;
    }
    if (selected_ >= 0 && i == selected_) {
        // Keep it picked up: a drag moves it, a plain click deselects on release.
        pressTogglesOff_ = true;
    } else {
        pressTogglesOff_ = false;
        if (selected_ >= 0 && game::adjacent(selected_, i)) {
            const int a = selected_;
            attemptSwap(a, i);
            return;
        }
        selected_ = i;
    }
    hintA_ = hintB_ = -1;
    hintTime_ = 0.0f;
    pressedOnBoard_ = true;
    dragging_ = false;
    dragCell_ = i;
    dragDX_ = dragDY_ = 0.0f;
    pressX_ = x;
    pressY_ = y;
    boardPressTime_ = now_;
    playSfx(IDR_SFX_SELECT);
}

void App::boardMove(float x, float y) {
    if (!pressedOnBoard_ || selected_ < 0 || animating_ || overlay_ != Overlay::None) return;
    const float dx = x - pressX_;
    const float dy = y - pressY_;
    const float startThreshold = std::max(5.0f, layout_.cell * 0.09f);
    if (!dragging_) {
        if (std::fabs(dx) < startThreshold && std::fabs(dy) < startThreshold) return;
        // The avatar is picked up and now follows the pointer.
        dragging_ = true;
        hintA_ = hintB_ = -1;
        hintTime_ = 0.0f;
    }
    const float limit = layout_.cell * 1.05f;
    dragDX_ = std::clamp(dx, -limit, limit);
    dragDY_ = std::clamp(dy, -limit, limit);
    idleTime_ = 0.0f;

    // Reference-style drag: the swap fires while still dragging, as soon as the
    // picked-up tile crosses most of the neighbouring cell (no release needed).
    const float trigger = layout_.cell * 0.58f;
    int dr = 0, dc = 0;
    if (std::fabs(dragDX_) >= std::fabs(dragDY_)) {
        if (std::fabs(dragDX_) >= trigger) dc = dragDX_ > 0 ? 1 : -1;
    } else if (std::fabs(dragDY_) >= trigger) {
        dr = dragDY_ > 0 ? 1 : -1;
    }
    if (dr == 0 && dc == 0) return;
    const int r = game::rowOf(dragCell_) + dr;
    const int c = game::colOf(dragCell_) + dc;
    if (r < 0 || r >= game::kRows || c < 0 || c >= game::kCols) return;
    const int j = game::idx(r, c);
    if (!engine_ || !engine_->board()[static_cast<size_t>(j)].isAnimal()) {
        // Blocked by a crate / stone: stop the tile from sliding fully into it.
        if (dc != 0) dragDX_ = static_cast<float>(dc) * trigger * 0.9f;
        if (dr != 0) dragDY_ = static_cast<float>(dr) * trigger * 0.9f;
        return;
    }
    attemptSwap(dragCell_, j, dragDX_, dragDY_, true);
}

void App::boardRelease(float, float) {
    if (!pressedOnBoard_) return;
    const bool wasDragging = dragging_;
    const float dx = dragDX_, dy = dragDY_;
    const int cellIndex = dragCell_;
    pressedOnBoard_ = false;
    dragging_ = false;
    dragDX_ = dragDY_ = 0.0f;
    if (!wasDragging || cellIndex < 0) {
        // A click keeps the tile selected; clicking the already-selected tile
        // deselects it. Adjacent click swaps are handled immediately in boardPress().
        if (pressTogglesOff_) clearSelection();
        else pressTogglesOff_ = false;
        return;
    }
    pressTogglesOff_ = false;

    const float threshold = std::max(10.0f, layout_.cell * 0.30f);
    auto springBack = [&]() {
        dragSnapCell_ = cellIndex;
        dragSnapX_ = dx;
        dragSnapY_ = dy;
        dragSnapDur_ = 0.14f;
        dragSnapT_ = dragSnapDur_;
    };

    if (std::fabs(dx) < threshold && std::fabs(dy) < threshold) {
        springBack(); // released too close to the start: slide back, stay selected
        return;
    }
    int dr = 0, dc = 0;
    if (std::fabs(dx) >= std::fabs(dy)) dc = dx > 0 ? 1 : -1;
    else dr = dy > 0 ? 1 : -1;
    const int r = game::rowOf(cellIndex) + dr;
    const int c = game::colOf(cellIndex) + dc;
    if (r < 0 || r >= game::kRows || c < 0 || c >= game::kCols) {
        springBack(); // swiped outside: keep the tile selected
        return;
    }
    // Hand the current drag offset to the swap animation so the picked-up
    // avatar glides into its neighbour exactly like a click-swap does.
    attemptSwap(cellIndex, game::idx(r, c), dx, dy, true);
    if (!animating_) springBack();
}

void App::attemptSwap(int a, int b, float fromDX, float fromDY, bool fromDrag) {
    swapFromCell_ = -1;
    swapFromDX_ = swapFromDY_ = 0.0f;
    if (!engine_ || animating_ || overlay_ != Overlay::None || settleDelay_ > 0.0f) return;
    if (screen_ != Screen::Game || engine_->state() != game::GameState::Playing) return;
    if (a < 0 || b < 0 || a >= game::kCells || b >= game::kCells || !game::adjacent(a, b)) return;
    if (!engine_->board()[static_cast<size_t>(a)].isAnimal() || !engine_->board()[static_cast<size_t>(b)].isAnimal()) {
        playSfx(IDR_SFX_INVALID);
        clearSelection();
        return;
    }

    std::vector<game::Step> steps = engine_->swapTiles(a, b);
    clearSelection();
    hintA_ = hintB_ = -1;
    hintTime_ = 0.0f;
    if (steps.empty()) {
        playSfx(IDR_SFX_INVALID);
        return;
    }
    if (fromDrag) {
        swapFromCell_ = a;
        swapFromDX_ = fromDX;
        swapFromDY_ = fromDY;
    }
    pending_ = std::move(steps);
    stepIndex_ = 0;
    animating_ = true;
    settleDelay_ = 0.0f;
    displayBoard_ = engine_->board();
    // displayBoard_ currently mirrors the post-swap board; undo to the visual
    // pre-swap state so the first Swap animation slides from the old layout.
    {
        const game::Step& first = pending_[0];
        if (first.type == game::StepType::Swap) {
            displayBoard_ = first.after;
            std::swap(displayBoard_[static_cast<size_t>(first.a)], displayBoard_[static_cast<size_t>(first.b)]);
        } else {
            displayBoard_ = first.after;
        }
    }
    beginStep();
}

void App::showHint() {
    if (screen_ != Screen::Game || overlay_ != Overlay::None || animating_ || settleDelay_ > 0.0f) return;
    if (!engine_ || engine_->state() != game::GameState::Playing) return;
    int a = -1, b = -1;
    if (engine_->findHint(a, b)) {
        hintA_ = a;
        hintB_ = b;
        hintTime_ = 4.5f;
        playSfx(IDR_SFX_CLICK);
    } else {
        playSfx(IDR_SFX_INVALID);
        toast(L"暂时没有可用的提示，试试重排吧");
    }
}

void App::doShuffle() {
    if (screen_ != Screen::Game || overlay_ != Overlay::None || animating_ || settleDelay_ > 0.0f) return;
    if (!engine_ || engine_->state() != game::GameState::Playing) return;
    const game::Board beforeShuffle = engine_->board();
    game::Step st;
    if (!engine_->useShuffle(st)) {
        playSfx(IDR_SFX_INVALID);
        toast(L"本关重排次数已用完");
        return;
    }
    clearSelection();
    hintA_ = hintB_ = -1;
    hintTime_ = 0.0f;
    pending_.clear();
    pending_.push_back(st);
    stepIndex_ = 0;
    animating_ = true;
    settleDelay_ = 0.0f;
    displayBoard_ = beforeShuffle;
    beginStep();
    toast(L"已重新洗牌，不消耗步数");
}

void App::activateHit(int id) {
    if (id == HitNone) return;

    // ---- Title bar -------------------------------------------------------
    if (id == HitTitleMusic) { toggleMusic(); return; }
    if (id == HitTitleSfx) { toggleSfx(); return; }
    if (id == HitTitleMin) { ShowWindow(hwnd_, SW_MINIMIZE); return; }
    if (id == HitTitleMax) {
        playSfx(IDR_SFX_CLICK);
        ShowWindow(hwnd_, IsZoomed(hwnd_) ? SW_RESTORE : SW_MAXIMIZE);
        return;
    }
    if (id == HitTitleClose) { playSfx(IDR_SFX_CLICK); PostMessageW(hwnd_, WM_CLOSE, 0, 0); return; }

    // ---- Home ------------------------------------------------------------
    if (id == HitHomePlay) {
        playSfx(IDR_SFX_CLICK);
        startLevel(std::clamp(profile_.unlocked - 1, 0, game::kLevelCount - 1));
        return;
    }
    if (id == HitHomeLevels) { openLevelSelect(); return; }
    if (id == HitHomeHelp) { openHelp(); return; }

    // ---- Level select ----------------------------------------------------
    if (id == HitSelectBack) { playSfx(IDR_SFX_CLICK); goHome(); return; }
    if (id == HitSelectPrev) { setLevelPage(selectChapter_ - 1); return; }
    if (id == HitSelectNext) { setLevelPage(selectChapter_ + 1); return; }
    if (id >= HitSelectChapterBase && id < HitSelectChapterBase + game::kChapterCount) {
        setLevelPage(id - HitSelectChapterBase);
        return;
    }
    if (id >= HitSelectLevelBase && id < HitSelectLevelBase + game::kLevelCount) {
        const int li = id - HitSelectLevelBase;
        if (li < profile_.unlocked) {
            playSfx(IDR_SFX_CLICK);
            startLevel(li);
        } else {
            playSfx(IDR_SFX_INVALID);
            toast(L"通过第 " + std::to_wstring(std::max(1, li)) + L" 关后解锁");
        }
        return;
    }

    // ---- Game controls ---------------------------------------------------
    if (id == HitGameHint) { showHint(); return; }
    if (id == HitGameShuffle) { doShuffle(); return; }
    if (id == HitGamePause) { openPause(); return; }
    if (id == HitGameRestart) { restartLevel(); return; }
    if (id == HitGameHome) { playSfx(IDR_SFX_CLICK); goHome(); return; }

    // ---- Overlays --------------------------------------------------------
    if (id == HitOverlayBackdrop) {
        if (overlay_ == Overlay::Pause) resumeFromPause();
        else if (overlay_ == Overlay::Help) closeHelp();
        return;
    }
    if (id == HitPauseResume) { resumeFromPause(); return; }
    if (id == HitPauseRestart) { overlay_ = Overlay::None; restartLevel(); return; }
    if (id == HitPauseHelp) { openHelp(); return; }
    if (id == HitPauseHome) { overlay_ = Overlay::None; playSfx(IDR_SFX_CLICK); goHome(); return; }
    if (id == HitHelpClose) { closeHelp(); return; }

    if (id == HitResultPrimary) {
        if (!resultWon_) { restartLevel(); return; }
        if (levelIndex_ + 1 < game::kLevelCount) {
            playSfx(IDR_SFX_CLICK);
            startLevel(levelIndex_ + 1);
        } else {
            openLevelSelect();
        }
        return;
    }
    if (id == HitResultSecondary) {
        if (!resultWon_) { openLevelSelect(); return; }
        restartLevel();
        return;
    }
    if (id == HitResultTertiary) {
        if (!resultWon_) { playSfx(IDR_SFX_CLICK); goHome(); return; }
        if (levelIndex_ + 1 >= game::kLevelCount) { playSfx(IDR_SFX_CLICK); goHome(); return; }
        openLevelSelect();
        return;
    }
}

} // namespace app
