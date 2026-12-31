// SPDX-License-Identifier: MIT
// Shared AnimalPop visual theme: colours, animal metadata, easing helpers.
#pragma once

#include <algorithm>
#include <cmath>
#include <string>

#include "app/Ui.h"
#include "game/Engine.h"
#include "resource.h"

namespace app::theme {

struct AnimalStyle {
    const wchar_t* name;
    int avatarResource;
    ui::Color tile;
    ui::Color edge;
    ui::Color accent;
};

inline const AnimalStyle kAnimals[game::kNumKinds] = {
    {L"熊猫", IDR_AVATAR_PANDA,  ui::hex(0xD5EFE1), ui::hex(0x8FD3B4), ui::hex(0x2F8F6B)},
    {L"金毛", IDR_AVATAR_PUP,    ui::hex(0xFFE9B5), ui::hex(0xF2C05C), ui::hex(0xB77A18)},
    {L"灰猫", IDR_AVATAR_CAT,    ui::hex(0xDCE5F5), ui::hex(0xA7B8DF), ui::hex(0x536A9E)},
    {L"白兔", IDR_AVATAR_RABBIT, ui::hex(0xFBDDE7), ui::hex(0xEFA6C0), ui::hex(0xB8557D)},
    {L"圆猪", IDR_AVATAR_PIG,    ui::hex(0xFCDAD3), ui::hex(0xF0A293), ui::hex(0xC25F4F)},
    {L"小熊", IDR_AVATAR_BEAR,   ui::hex(0xEBDAC4), ui::hex(0xCDA77E), ui::hex(0x8E6339)},
    {L"小虎", IDR_AVATAR_CUB,    ui::hex(0xFFE1BD), ui::hex(0xF3AE5F), ui::hex(0xB96A16)},
    {L"猛虎", IDR_AVATAR_TIGER,  ui::hex(0xFAD3A0), ui::hex(0xE8923F), ui::hex(0x9E4E11)},
};

inline const AnimalStyle& animal(int kind) {
    return kAnimals[std::clamp(kind, 0, game::kNumKinds - 1)];
}

// Core palette.
inline constexpr ui::Color kInk = ui::hex(0x263A33);
inline constexpr ui::Color kMuted = ui::hex(0x62786F);
inline constexpr ui::Color kFaint = ui::hex(0x8FA39A);
inline constexpr ui::Color kCream = ui::hex(0xFFFDF6);
inline constexpr ui::Color kCreamDark = ui::hex(0xF4EFE1);
inline constexpr ui::Color kAccent = ui::hex(0x36A877);
inline constexpr ui::Color kAccentDark = ui::hex(0x257F59);
inline constexpr ui::Color kAccentLight = ui::hex(0xDFF3E7);
inline constexpr ui::Color kGold = ui::hex(0xF6B53C);
inline constexpr ui::Color kGoldDeep = ui::hex(0xD98D16);
inline constexpr ui::Color kCoral = ui::hex(0xEF7A5C);
inline constexpr ui::Color kCoralDark = ui::hex(0xC8563A);
inline constexpr ui::Color kBlue = ui::hex(0x3F9FE0);
inline constexpr ui::Color kPurple = ui::hex(0x6D5BD0);
inline constexpr ui::Color kBoardBase = ui::hex(0x16323F);
inline constexpr ui::Color kWood = ui::hex(0xB9773D);
inline constexpr ui::Color kWoodDark = ui::hex(0x7F4C20);
inline constexpr ui::Color kWoodLight = ui::hex(0xE0AC70);
inline constexpr ui::Color kStone = ui::hex(0x929DA6);
inline constexpr ui::Color kStoneDark = ui::hex(0x5E6B75);
inline constexpr ui::Color kStoneLight = ui::hex(0xC8D1D8);

inline float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
inline float easeOutCubic(float t) { t = clamp01(t); const float u = 1.0f - t; return 1.0f - u * u * u; }
inline float easeInOutCubic(float t) {
    t = clamp01(t);
    return t < 0.5f ? 4.0f * t * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) * 0.5f;
}
inline float easeOutBack(float t) {
    t = clamp01(t);
    constexpr float c1 = 1.70158f;
    constexpr float c3 = c1 + 1.0f;
    const float u = t - 1.0f;
    return 1.0f + c3 * u * u * u + c1 * u * u;
}
inline float easeInQuad(float t) { t = clamp01(t); return t * t; }

inline std::wstring widenUtf8(const std::string& s) {
    if (s.empty()) return L"";
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return L"";
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

inline int totalStars(const std::array<int, game::kLevelCount>& stars, int from, int toExclusive) {
    int sum = 0;
    for (int i = std::max(0, from); i < std::min(game::kLevelCount, toExclusive); ++i) sum += stars[static_cast<size_t>(i)];
    return sum;
}

} // namespace app::theme
