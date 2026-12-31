// SPDX-License-Identifier: MIT
// AnimalPop entry point: command-line parsing and the --selftest diagnostic.
#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "app/App.h"
#include "game/Engine.h"
#include "resource.h"

namespace app {

namespace {

struct Log {
    std::ofstream out;
    int checks = 0;
    int failures = 0;
    void line(const std::string& s) {
        if (out) out << s << "\n";
    }
    void check(bool ok, const std::string& what) {
        ++checks;
        if (!ok) {
            ++failures;
            line("  [FAIL] " + what);
        } else {
            line("  [ ok ] " + what);
        }
    }
};

bool fetchResource(int id, const void*& data, DWORD& size) {
    HMODULE mod = GetModuleHandleW(nullptr);
    HRSRC res = FindResourceW(mod, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!res) return false;
    size = SizeofResource(mod, res);
    HGLOBAL handle = LoadResource(mod, res);
    if (!handle || size == 0) return false;
    data = LockResource(handle);
    return data != nullptr;
}

bool validWav(int id, DWORD* outSize = nullptr) {
    const void* data = nullptr;
    DWORD size = 0;
    if (!fetchResource(id, data, size) || size < 44) return false;
    const auto* p = static_cast<const uint8_t*>(data);
    if (std::memcmp(p, "RIFF", 4) != 0 || std::memcmp(p + 8, "WAVE", 4) != 0) return false;
    bool fmt = false, samples = false;
    size_t pos = 12;
    while (pos + 8 <= size) {
        const uint8_t* c = p + pos;
        const uint32_t chunk = static_cast<uint32_t>(c[4]) | (static_cast<uint32_t>(c[5]) << 8) |
                               (static_cast<uint32_t>(c[6]) << 16) | (static_cast<uint32_t>(c[7]) << 24);
        const size_t body = pos + 8;
        if (body + chunk > size) return false;
        if (std::memcmp(c, "fmt ", 4) == 0 && chunk >= 16) fmt = true;
        if (std::memcmp(c, "data", 4) == 0 && chunk > 0) samples = true;
        pos = body + chunk + (chunk & 1u);
    }
    if (outSize) *outSize = size;
    return fmt && samples;
}

bool validPng(int id) {
    const void* data = nullptr;
    DWORD size = 0;
    if (!fetchResource(id, data, size) || size < 512) return false;
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    return std::memcmp(data, sig, 8) == 0;
}

} // namespace

int runSelfTest(const std::wstring& logPath) {
    Log log;
    log.out.open(logPath, std::ios::binary | std::ios::trunc);
    log.line("AnimalPop selftest");
    log.line("-------------------");

    // ---- Embedded resources ---------------------------------------------
    log.line("[resources]");
    static const int avatars[game::kNumKinds] = {IDR_AVATAR_PANDA, IDR_AVATAR_PUP, IDR_AVATAR_CAT, IDR_AVATAR_RABBIT,
                                                 IDR_AVATAR_PIG, IDR_AVATAR_BEAR, IDR_AVATAR_CUB, IDR_AVATAR_TIGER};
    bool allPng = true;
    for (int id : avatars) allPng = allPng && validPng(id);
    log.check(allPng, "8 animal avatar PNGs embedded (RCDATA)");

    static const int audio[] = {
        IDR_BGM, IDR_SFX_CLICK, IDR_SFX_SELECT, IDR_SFX_SWAP, IDR_SFX_INVALID,
        IDR_SFX_MATCH1, IDR_SFX_MATCH2, IDR_SFX_MATCH3, IDR_SFX_MATCH4,
        IDR_SFX_SPECIAL, IDR_SFX_ROCKET, IDR_SFX_BOMB, IDR_SFX_RAINBOW,
        IDR_SFX_LIGHTNING, IDR_SFX_CRATE, IDR_SFX_COMBO, IDR_SFX_SHUFFLE,
        IDR_SFX_STAR, IDR_SFX_WIN, IDR_SFX_LOSE};
    int wavOk = 0;
    DWORD audioBytes = 0;
    for (int id : audio) {
        DWORD sz = 0;
        if (validWav(id, &sz)) {
            ++wavOk;
            audioBytes += sz;
        }
    }
    log.check(wavOk == static_cast<int>(sizeof(audio) / sizeof(audio[0])), "20 audio WAV files embedded (19 SFX + BGM)");
    log.line("         audio payload: " + std::to_string(audioBytes / 1024) + " KiB");
    HICON icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APP));
    log.check(icon != nullptr, "application icon embedded");
    if (icon) DestroyIcon(icon);

    // ---- Level table -----------------------------------------------------
    log.line("[levels]");
    const auto& levels = game::levels();
    bool targetsOk = true, starsOk = true, movesOk = true, kindsOk = true;
    for (int i = 0; i < game::kLevelCount; ++i) {
        const game::LevelDef& d = levels[static_cast<size_t>(i)];
        if (d.number != i + 1 || d.chapter != i / game::kLevelsPerChapter) targetsOk = false;
        if (i > 0) {
            const game::LevelDef& prev = levels[static_cast<size_t>(i - 1)];
            if (d.target < prev.target) targetsOk = false;
            if (d.moves > prev.moves && d.chapter == prev.chapter) movesOk = false;
            if (d.kinds < prev.kinds) kindsOk = false;
        }
        if (!(0 < d.target && d.target < d.star2 && d.star2 < d.star3)) starsOk = false;
        if (d.moves < 10 || d.moves > 40) movesOk = false;
        if (d.kinds < 6 || d.kinds > 8) kindsOk = false;
        if (d.crates < 0 || d.crates > 64 || d.stones < 0 || d.stones > 64) targetsOk = false;
    }
    log.check(targetsOk, "100 levels present, numbered 1..100 across 10 chapters; targets non-decreasing");
    log.check(starsOk, "every level has 0 < target < star2 < star3");
    log.check(movesOk, "move limits are valid and shrink inside each chapter");
    log.check(kindsOk, "species count progresses 6 -> 7 -> 8");
    log.line("         level 1: target " + std::to_string(levels[0].target) + ", moves " + std::to_string(levels[0].moves) +
             "; level 100: target " + std::to_string(levels[99].target) + ", moves " + std::to_string(levels[99].moves));

    // ---- Generated boards ------------------------------------------------
    log.line("[boards]");
    bool boardOk = true, hintOk = true, obstacleOk = true;
    int boards = 0;
    for (int li = 0; li < game::kLevelCount; ++li) {
        const game::LevelDef& def = levels[static_cast<size_t>(li)];
        for (uint32_t s = 0; s < 3; ++s) {
            game::Engine eng(0x9E3779B9u * (static_cast<uint32_t>(li) + 1u) + s * 7919u + 12345u, li);
            const game::Board& b = eng.board();
            int crates = 0, stones = 0, animals = 0;
            for (const game::Tile& t : b) {
                if (t.isCrate()) ++crates;
                else if (t.isStone()) ++stones;
                else if (t.isAnimal()) {
                    ++animals;
                    if (t.kind < 0 || t.kind >= def.kinds) boardOk = false;
                } else {
                    boardOk = false;
                }
            }
            if (animals + crates + stones != game::kCells) boardOk = false;
            if (crates != def.crates || stones != def.stones) obstacleOk = false;
            if (eng.movesLeft() != def.moves || eng.target() != def.target || eng.state() != game::GameState::Playing) {
                boardOk = false;
            }
            int a = -1, c = -1;
            if (!eng.findHint(a, c)) hintOk = false;
            if (eng.allValidMoves().empty()) hintOk = false;
            ++boards;
        }
    }
    log.check(boardOk, "generated boards are well-formed and respect species / moves / targets");
    log.check(obstacleOk, "crate and stone counts match each level definition");
    log.check(hintOk, "every generated board has at least one valid move");
    log.line("         boards checked: " + std::to_string(boards));

    // ---- Rules smoke tests ----------------------------------------------
    log.line("[rules]");
    {
        bool ok = true;
        for (int li : {0, 9, 19, 20, 49, 50, 74, 99}) {
            game::Engine eng(4242u + static_cast<uint32_t>(li), li);
            int guard = 0;
            while (eng.state() == game::GameState::Playing && guard++ < 100) {
                auto moves = eng.allValidMoves();
                if (moves.empty()) {
                    ok = false;
                    log.line("         no valid moves at level " + std::to_string(li + 1) + " guard " + std::to_string(guard));
                    break;
                }
                auto st = eng.swapTiles(moves[0].first, moves[0].second);
                if (st.empty()) {
                    ok = false;
                    log.line("         rejected valid move at level " + std::to_string(li + 1) + " guard " + std::to_string(guard));
                    break;
                }
                // Every step's "after" board must stay well-formed.
                bool bad = false;
                for (const game::Step& step : st) {
                    for (const game::Tile& t : step.after) {
                        // A Clear step intentionally leaves emptied cells behind until the Fall step refills them.
                        const bool mayBeEmpty = step.type == game::StepType::Clear;
                        const bool empty = t.block == game::Block::None && t.kind < 0;
                        if (!t.isAnimal() && !t.isCrate() && !t.isStone() && !(mayBeEmpty && empty)) { bad = true; break; }
                    }
                    if (bad) {
                        log.line("         malformed step " + std::to_string(static_cast<int>(step.type)) + " at level " +
                                 std::to_string(li + 1) + " guard " + std::to_string(guard));
                        break;
                    }
                }
                if (bad) { ok = false; break; }
            }
            if (eng.state() == game::GameState::Playing) {
                ok = false;
                log.line("         level " + std::to_string(li + 1) + " still playing after " + std::to_string(guard) + " moves" +
                         " (score " + std::to_string(eng.score()) + " target " + std::to_string(eng.target()) + " moves left " +
                         std::to_string(eng.movesLeft()) + ")");
            }
        }
        log.check(ok, "scripted playouts across chapters reach a win/loss result with well-formed boards");
    }

    // ---- Summary ---------------------------------------------------------
    log.line("-------------------");
    const bool pass = log.failures == 0;
    log.line(std::string("RESULT: ") + (pass ? "PASS" : "FAIL") + " (" + std::to_string(log.checks) + " checks, " +
             std::to_string(log.failures) + " failures)");
    return pass ? 0 : 1;
}

} // namespace app

namespace {

std::wstring lower(std::wstring s) {
    for (wchar_t& c : s) c = static_cast<wchar_t>(towlower(c));
    return s;
}

std::wstring exeDirectory() {
    wchar_t buf[MAX_PATH * 2]{};
    const DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    std::wstring path(buf, n);
    const size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"." : path.substr(0, slash);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    app::LaunchOptions options;
    bool selfTest = false;
    std::wstring logPath;

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) {
        for (int i = 1; i < argc; ++i) {
            const std::wstring arg = argv[i];
            auto next = [&](std::wstring& out) -> bool {
                if (i + 1 >= argc) return false;
                out = argv[++i];
                return true;
            };
            if (arg == L"--selftest") selfTest = true;
            else if (arg == L"--demo") options.demo = true;
            else if (arg == L"--level") {
                std::wstring v;
                if (next(v)) options.startLevel = _wtoi(v.c_str());
            } else if (arg == L"--screen") {
                std::wstring v;
                if (next(v)) options.screen = lower(v);
            } else if (arg == L"--size") {
                std::wstring v;
                if (next(v)) {
                    int w = 0, h = 0;
                    if (swscanf_s(v.c_str(), L"%dx%d", &w, &h) == 2 || swscanf_s(v.c_str(), L"%d,%d", &w, &h) == 2) {
                        options.width = w;
                        options.height = h;
                    }
                }
            } else if (arg == L"--profile") {
                std::wstring v;
                if (next(v)) options.profilePath = v;
            } else if (arg == L"--log") {
                next(logPath);
            }
        }
        LocalFree(argv);
    }

    if (selfTest) {
        if (logPath.empty()) logPath = exeDirectory() + L"\\selftest.log";
        return app::runSelfTest(logPath);
    }

    app::App application;
    return application.run(instance, options);
}
