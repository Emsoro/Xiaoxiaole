// SPDX-License-Identifier: MIT
// Clickable region ids shared by App.cpp (input) and AppRender.cpp (rendering).
#pragma once

namespace app {

enum HitId : int {
    HitNone = 0,
    // Title bar
    HitTitleMusic = 1,
    HitTitleSfx,
    HitTitleMin,
    HitTitleMax,
    HitTitleClose,
    // Home
    HitHomePlay = 20,
    HitHomeLevels,
    HitHomeHelp,
    // Level select
    HitSelectBack = 30,
    HitSelectPrev,
    HitSelectNext,
    HitSelectChapterBase = 100, // + chapter 0..9
    HitSelectLevelBase = 200,   // + level index 0..99
    // In-game controls
    HitGameHint = 10,
    HitGameShuffle,
    HitGamePause,
    HitGameRestart,
    HitGameHome,
    // Overlays
    HitOverlayBackdrop = 40,
    HitPauseResume,
    HitPauseRestart,
    HitPauseHelp,
    HitPauseHome,
    HitHelpClose,
    HitResultPrimary,
    HitResultSecondary,
    HitResultTertiary,
};

constexpr float kTitleBarH = 46.0f;
constexpr float kTitleButtonW = 44.0f;
constexpr int kTitleButtonCount = 5; // music, sfx, minimize, maximize, close

} // namespace app
