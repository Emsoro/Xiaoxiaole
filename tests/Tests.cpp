// AnimalPop engine tests + random-play balance simulation.
#include "game/Engine.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>
#include <vector>

using namespace game;

static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failures; \
    std::cerr << "  FAIL " << __func__ << ":" << __LINE__ << "  " #cond "\n"; return false; } } while (0)

static Board filler(int kinds = 6) {
    Board b{};
    for (int r = 0; r < kRows; ++r)
        for (int c = 0; c < kCols; ++c)
            b[idx(r, c)] = Tile{static_cast<int8_t>((r * 2 + c) % kinds), Special::None};
    return b;
}

static void put(Board& b, int r, int c, int kind, Special sp = Special::None) {
    b[idx(r, c)] = Tile{static_cast<int8_t>(kind), sp};
}

static bool fullBoard(const Board& b) {
    for (const Tile& t : b) {
        if (t.isStone() || t.isCrate()) {
            if (t.kind >= 0) return false;
        } else if (t.kind < 0) {
            return false;
        }
    }
    return true;
}

static int countBlock(const Board& b, Block block) {
    int n = 0;
    for (const Tile& t : b) if (t.block == block) ++n;
    return n;
}

static bool hasSquare(const Board& b) {
    for (int r = 0; r + 1 < kRows; ++r)
        for (int c = 0; c + 1 < kCols; ++c) {
            int k = b[idx(r, c)].kind;
            if (k >= 0 && b[idx(r, c + 1)].kind == k && b[idx(r + 1, c)].kind == k && b[idx(r + 1, c + 1)].kind == k)
                return true;
        }
    return false;
}

static bool hasRun(const Board& b) {
    for (int r = 0; r < kRows; ++r)
        for (int c = 0; c + 2 < kCols; ++c) {
            int k = b[idx(r, c)].kind;
            if (k >= 0 && b[idx(r, c + 1)].kind == k && b[idx(r, c + 2)].kind == k) return true;
        }
    for (int c = 0; c < kCols; ++c)
        for (int r = 0; r + 2 < kRows; ++r) {
            int k = b[idx(r, c)].kind;
            if (k >= 0 && b[idx(r + 1, c)].kind == k && b[idx(r + 2, c)].kind == k) return true;
        }
    return false;
}

static int countKind(const Board& b, int kind) {
    int n = 0;
    for (const Tile& t : b) if (t.kind == kind) ++n;
    return n;
}

static bool testInitialBoards() {
    CHECK(static_cast<int>(levels().size()) == kLevelCount);
    for (int level = 0; level < kLevelCount; ++level) {
        const LevelDef& def = levels()[static_cast<size_t>(level)];
        CHECK(def.number == level + 1);
        CHECK(def.chapter == level / kLevelsPerChapter);
        CHECK(def.kinds >= 6 && def.kinds <= 8);
        CHECK(def.crates >= 0 && def.crates <= 12);
        CHECK(def.stones >= 0 && def.stones <= 8);
        if (level > 0) {
            CHECK(def.target >= levels()[static_cast<size_t>(level - 1)].target);
            CHECK(def.kinds >= levels()[static_cast<size_t>(level - 1)].kinds);
        }
        CHECK(def.star2 > def.target && def.star3 > def.star2);
        for (uint32_t seed = 1; seed <= 12; ++seed) {
            Engine e(seed * 7919u + static_cast<uint32_t>(level) * 131u, level);
            CHECK(fullBoard(e.board()));
            CHECK(!hasRun(e.board()));
            CHECK(!hasSquare(e.board()));
            CHECK(!e.allValidMoves().empty());
            CHECK(e.movesLeft() == def.moves);
            CHECK(e.kinds() == def.kinds);
            CHECK(countBlock(e.board(), Block::Crate) == def.crates);
            CHECK(countBlock(e.board(), Block::Stone) == def.stones);
            CHECK(e.state() == GameState::Playing);
            CHECK(e.score() == 0);
            CHECK(e.shufflesLeft() == kMaxManualShuffles);
        }
    }
    return true;
}

static bool testBasicHorizontalMatch() {
    Board b = filler();
    put(b, 3, 1, 2); put(b, 3, 2, 1); put(b, 3, 3, 2); put(b, 2, 2, 2);
    CHECK(!hasRun(b));
    Engine e(1, 0);
    e.loadForTest(b, 9, 1600, 6);
    auto steps = e.swapTiles(idx(2, 2), idx(3, 2));
    CHECK(e.lastSwapValid());
    CHECK(steps.size() >= 3);
    CHECK(steps[0].type == StepType::Swap);
    CHECK(steps[1].type == StepType::Clear);
    CHECK(steps[1].clearedCount == 3);
    CHECK(steps[1].scoreDelta == 150);
    CHECK(steps[1].combo == 1);
    CHECK(steps[1].sound == StepSound::Match && steps[1].soundTier == 1);
    for (int c = 1; c <= 3; ++c) CHECK(steps[1].clearing[idx(3, c)]);
    CHECK(steps[2].type == StepType::Fall);
    CHECK(steps[2].fall[idx(3, 1)] == 1);
    CHECK(e.movesLeft() == 8);
    CHECK(e.score() >= 150);
    CHECK(e.state() == GameState::Playing);
    CHECK(fullBoard(e.board()));
    CHECK(!hasRun(e.board()));
    CHECK(steps.back().after == e.board());
    int sum = 0; for (auto& s : steps) sum += s.scoreDelta;
    CHECK(sum == e.score());
    return true;
}

static bool testBasicVerticalMatch() {
    Board b = filler();
    put(b, 2, 4, 3); put(b, 3, 4, 1); put(b, 4, 4, 3); put(b, 5, 4, 3);
    CHECK(!hasRun(b));
    Engine e(2, 0);
    e.loadForTest(b, 9, 1600, 6);
    auto steps = e.swapTiles(idx(2, 4), idx(3, 4));
    CHECK(e.lastSwapValid());
    CHECK(steps.size() >= 3 && steps[1].type == StepType::Clear);
    CHECK(steps[1].clearedCount == 3);
    CHECK(steps[1].scoreDelta == 150);
    for (int r = 3; r <= 5; ++r) CHECK(steps[1].clearing[idx(r, 4)]);
    CHECK(fullBoard(e.board()));
    CHECK(!hasRun(e.board()));
    return true;
}

static bool testInvalidSwap() {
    Engine e(3, 0);
    e.loadForTest(filler(), 9, 1600, 6);
    Board before = e.board();
    auto steps = e.swapTiles(idx(0, 0), idx(0, 1));
    CHECK(!e.lastSwapValid());
    CHECK(steps.size() == 2);
    CHECK(steps[0].type == StepType::Swap);
    CHECK(steps[1].type == StepType::SwapBack);
    CHECK(steps[1].after == before);
    CHECK(e.board() == before);
    CHECK(e.movesLeft() == 9);
    CHECK(e.score() == 0);
    CHECK(e.state() == GameState::Playing);
    // non-adjacent / out-of-range are rejected without any step
    CHECK(e.swapTiles(idx(0, 0), idx(2, 0)).empty());
    CHECK(e.swapTiles(-1, 0).empty());
    CHECK(!e.lastSwapValid());
    return true;
}

static bool testMatch4Rocket() {
    Board b = filler();
    put(b, 3, 1, 2); put(b, 3, 2, 1); put(b, 3, 3, 2); put(b, 3, 4, 2); put(b, 2, 2, 2);
    CHECK(!hasRun(b));
    Engine e(4, 0);
    e.loadForTest(b, 10, 1600, 6);
    auto steps = e.swapTiles(idx(2, 2), idx(3, 2));
    CHECK(e.lastSwapValid());
    const Step& clear = steps[1];
    CHECK(clear.type == StepType::Clear);
    CHECK(clear.clearedCount == 3);
    CHECK(clear.pop[idx(3, 2)] == 1);
    CHECK(clear.after[idx(3, 2)].kind == 2);
    CHECK(clear.after[idx(3, 2)].special == Special::RowRocket);
    CHECK(!clear.clearing[idx(3, 2)]);
    CHECK(clear.clearing[idx(3, 1)] && clear.clearing[idx(3, 3)] && clear.clearing[idx(3, 4)]);
    CHECK(clear.scoreDelta == 50 * 3 + 60);
    CHECK(clear.sound == StepSound::Special);
    CHECK(fullBoard(e.board()) && !hasRun(e.board()));
    return true;
}

static bool testMatch5Rainbow() {
    Board b = filler();
    put(b, 3, 1, 2); put(b, 3, 2, 2); put(b, 3, 3, 1); put(b, 3, 4, 2); put(b, 3, 5, 2); put(b, 2, 3, 2);
    CHECK(!hasRun(b));
    Engine e(5, 0);
    e.loadForTest(b, 10, 1600, 6);
    auto steps = e.swapTiles(idx(2, 3), idx(3, 3));
    CHECK(e.lastSwapValid());
    const Step& clear = steps[1];
    CHECK(clear.type == StepType::Clear);
    CHECK(clear.pop[idx(3, 3)] == 1);
    CHECK(clear.after[idx(3, 3)].special == Special::Rainbow);
    CHECK(clear.after[idx(3, 3)].kind == 2);
    CHECK(clear.clearedCount == 4);
    CHECK(clear.scoreDelta == 50 * 4 + 160);
    CHECK(clear.sound == StepSound::Special);
    CHECK(fullBoard(e.board()) && !hasRun(e.board()));
    return true;
}

static bool testBombShape() {
    Board b = filler();
    put(b, 3, 2, 2); put(b, 3, 3, 1); put(b, 3, 4, 2);
    put(b, 2, 3, 2); put(b, 4, 3, 2); put(b, 5, 3, 2);
    CHECK(!hasRun(b));
    Engine e(6, 0);
    e.loadForTest(b, 10, 1600, 6);
    auto steps = e.swapTiles(idx(2, 3), idx(3, 3));
    CHECK(e.lastSwapValid());
    const Step& clear = steps[1];
    CHECK(clear.type == StepType::Clear);
    CHECK(clear.pop[idx(3, 3)] == 1);
    CHECK(clear.after[idx(3, 3)].special == Special::Bomb);
    CHECK(clear.after[idx(3, 3)].kind == 2);
    CHECK(clear.clearedCount == 4);
    CHECK(clear.scoreDelta == 50 * 4 + 100);
    CHECK(clear.sound == StepSound::Special);
    CHECK(fullBoard(e.board()) && !hasRun(e.board()));
    return true;
}

static bool testDirectRocket() {
    Board b = filler();
    put(b, 4, 2, 2, Special::RowRocket);
    put(b, 4, 3, 2);
    CHECK(!hasRun(b));
    Engine e(7, 0);
    e.loadForTest(b, 10, 1600, 6);
    auto steps = e.swapTiles(idx(4, 2), idx(4, 3));
    CHECK(e.lastSwapValid());
    const Step& clear = steps[1];
    CHECK(clear.type == StepType::Clear);
    CHECK(clear.clearedCount == 8);
    for (int c = 0; c < kCols; ++c) CHECK(clear.clearing[idx(4, c)]);
    CHECK(clear.bigEffect);
    CHECK(clear.sound == StepSound::Rocket);
    CHECK(clear.scoreDelta == 50 * 8 + 80);
    CHECK(fullBoard(e.board()) && !hasRun(e.board()));
    return true;
}

static bool testDoubleSpecialCombo() {
    Board b = filler();
    put(b, 4, 1, 2, Special::RowRocket);
    put(b, 4, 2, 3, Special::Bomb);
    CHECK(!hasRun(b));
    Engine e(8, 0);
    e.loadForTest(b, 10, 1600, 6);
    auto steps = e.swapTiles(idx(4, 1), idx(4, 2));
    CHECK(e.lastSwapValid());
    const Step& clear = steps[1];
    CHECK(clear.clearedCount == 14);
    for (int c = 0; c < kCols; ++c) CHECK(clear.clearing[idx(4, c)]);
    for (int r : {3, 5}) for (int c = 0; c <= 2; ++c) CHECK(clear.clearing[idx(r, c)]);
    CHECK(clear.scoreDelta == 50 * 14 + 80 + 120);
    CHECK(clear.bigEffect);
    CHECK(clear.sound == StepSound::Bomb);
    CHECK(fullBoard(e.board()) && !hasRun(e.board()));
    return true;
}

static bool testRainbowCombos() {
    {   // rainbow + normal species
        Board b = filler();
        put(b, 4, 1, 0, Special::Rainbow);
        put(b, 4, 2, 3);
        CHECK(!hasRun(b));
        Engine e(9, 0);
        e.loadForTest(b, 10, 1600, 6);
        auto steps = e.swapTiles(idx(4, 1), idx(4, 2));
        CHECK(e.lastSwapValid());
        const Step& clear = steps[1];
        int expected = countKind(steps[0].after, 3) + 1;
        CHECK(clear.clearedCount == expected);
        for (int i = 0; i < kCells; ++i) {
            const Tile& t = steps[0].after[i];
            if (t.kind == 3) CHECK(clear.clearing[i]);
        }
        CHECK(clear.clearing[idx(4, 2)]); // rainbow cell after the swap
        CHECK(clear.scoreDelta == 50 * expected + 150);
        CHECK(clear.bigEffect && clear.sound == StepSound::Rainbow);
        CHECK(fullBoard(e.board()) && !hasRun(e.board()));
    }
    {   // rainbow + rainbow clears the whole board
        Board b = filler();
        put(b, 4, 1, 0, Special::Rainbow);
        put(b, 4, 2, 1, Special::Rainbow);
        CHECK(!hasRun(b));
        Engine e(10, 0);
        e.loadForTest(b, 10, 1600, 6);
        auto steps = e.swapTiles(idx(4, 1), idx(4, 2));
        CHECK(e.lastSwapValid());
        const Step& clear = steps[1];
        CHECK(clear.clearedCount == 64);
        CHECK(clear.scoreDelta == 50 * 64 + 150 * 2);
        CHECK(clear.bigEffect && clear.sound == StepSound::Rainbow);
        CHECK(fullBoard(e.board()) && !hasRun(e.board()));
    }
    {   // rainbow + rocket: all tiles of the rocket species become rockets and fire
        Board b = filler();
        put(b, 4, 1, 0, Special::Rainbow);
        put(b, 4, 2, 3, Special::RowRocket);
        CHECK(!hasRun(b));
        Engine e(11, 0);
        e.loadForTest(b, 10, 1600, 6);
        auto steps = e.swapTiles(idx(4, 1), idx(4, 2));
        CHECK(e.lastSwapValid());
        const Step& clear = steps[1];
        int targetCount = countKind(steps[0].after, 3);
        CHECK(targetCount >= 8);
        CHECK(clear.clearedCount >= targetCount + 1);
        for (int i = 0; i < kCells; ++i) {
            if (steps[0].after[i].kind == 3) CHECK(clear.clearing[i]);
        }
        CHECK(clear.clearing[idx(4, 2)]); // rainbow
        CHECK(clear.bigEffect && clear.sound == StepSound::Rainbow);
        CHECK(clear.clearedCount >= 25);
        CHECK(fullBoard(e.board()) && !hasRun(e.board()));
    }
    return true;
}

static bool testLightningSquare() {
    {   // 2x2 same-kind square -> super lightning
        Board b = filler();
        put(b, 4, 3, 2); put(b, 5, 3, 1); put(b, 5, 4, 2); put(b, 6, 3, 2); put(b, 6, 4, 2); put(b, 6, 2, 5);
        CHECK(!hasRun(b));
        Engine e(20, 0);
        e.loadForTest(b, 10, 1600, 6);
        auto steps = e.swapTiles(idx(4, 3), idx(5, 3));
        CHECK(e.lastSwapValid());
        const Step& clear = steps[1];
        CHECK(clear.type == StepType::Clear);
        CHECK(clear.pop[idx(5, 3)] == 1);
        CHECK(clear.after[idx(5, 3)].kind == 2);
        CHECK(clear.after[idx(5, 3)].special == Special::Lightning);
        CHECK(clear.clearedCount == 3);
        CHECK(clear.clearing[idx(5, 4)] && clear.clearing[idx(6, 3)] && clear.clearing[idx(6, 4)]);
        CHECK(clear.scoreDelta == 50 * 3 + 120);
        CHECK(clear.sound == StepSound::Special);
        CHECK(fullBoard(e.board()) && !hasRun(e.board()) && !hasSquare(e.board()));
    }
    {   // direct lightning detonation clears both diagonals (14 cells)
        Board b = filler();
        put(b, 4, 3, 2, Special::Lightning);
        Engine e(21, 0);
        e.loadForTest(b, 10, 1600, 6);
        auto steps = e.swapTiles(idx(4, 3), idx(4, 4));
        CHECK(e.lastSwapValid());
        const Step& clear = steps[1];
        // 14 diagonal cells plus the swapped normal tile beside the lightning.
        CHECK(clear.clearedCount == 15);
        CHECK(clear.scoreDelta == 50 * 15 + 110);
        CHECK(clear.sound == StepSound::Lightning);
        CHECK(clear.bigEffect);
        CHECK(fullBoard(e.board()) && !hasRun(e.board()) && !hasSquare(e.board()));
    }
    return true;
}

static bool testCratesAndStones() {
    {   // crate breaks when touched by a normal match; stone is untouched; neither can swap
        Board b = filler();
        put(b, 3, 1, 2); put(b, 3, 2, 1); put(b, 3, 3, 2); put(b, 2, 2, 2);
        b[idx(2, 1)] = Tile{-1, Special::None, Block::Crate};
        b[idx(4, 2)] = Tile{-1, Special::None, Block::Stone};
        CHECK(!hasRun(b));
        Engine e(30, 0);
        e.loadForTest(b, 10, 1600, 6);
        CHECK(e.swapTiles(idx(2, 1), idx(2, 2)).empty()); // crate cannot be swapped
        CHECK(e.swapTiles(idx(4, 2), idx(4, 3)).empty()); // stone cannot be swapped
        CHECK(e.movesLeft() == 10);
        auto steps = e.swapTiles(idx(2, 2), idx(3, 2));
        CHECK(e.lastSwapValid());
        const Step& clear = steps[1];
        CHECK(clear.clearedCount == 3);
        CHECK(clear.cratesBroken == 1);
        CHECK(clear.crateBreaking[idx(2, 1)] == 1);
        CHECK(clear.clearing[idx(4, 2)] == 0);
        CHECK(clear.after[idx(2, 1)].block == Block::None && clear.after[idx(2, 1)].kind < 0);
        CHECK(clear.after[idx(4, 2)].block == Block::Stone);
        CHECK(clear.scoreDelta == 50 * 3 + 40);
        CHECK(steps[2].type == StepType::Fall);
        CHECK(fullBoard(e.board()) && !hasRun(e.board()) && !hasSquare(e.board()));
        CHECK(countBlock(e.board(), Block::Stone) == 1);
        CHECK(countBlock(e.board(), Block::Crate) == 0);
        CHECK(e.board()[idx(4, 2)].block == Block::Stone);
    }
    {   // row rocket breaks a crate in its row but cannot destroy a stone
        Board c = filler();
        put(c, 4, 2, 2, Special::RowRocket);
        put(c, 4, 3, 2);
        c[idx(4, 5)] = Tile{-1, Special::None, Block::Crate};
        c[idx(4, 6)] = Tile{-1, Special::None, Block::Stone};
        CHECK(!hasRun(c));
        Engine e(31, 0);
        e.loadForTest(c, 10, 1600, 6);
        auto steps = e.swapTiles(idx(4, 2), idx(4, 3));
        CHECK(e.lastSwapValid());
        const Step& clear = steps[1];
        CHECK(clear.clearedCount == 6); // 8 row cells minus 1 crate and 1 stone
        CHECK(clear.cratesBroken == 1);
        CHECK(clear.crateBreaking[idx(4, 5)] == 1);
        CHECK(!clear.clearing[idx(4, 6)] && !clear.crateBreaking[idx(4, 6)]);
        CHECK(clear.after[idx(4, 6)].block == Block::Stone);
        CHECK(clear.scoreDelta == 50 * 6 + 40 + 80);
        CHECK(clear.sound == StepSound::Rocket && clear.bigEffect);
        CHECK(fullBoard(e.board()) && !hasRun(e.board()) && !hasSquare(e.board()));
        CHECK(countBlock(e.board(), Block::Stone) == 1);
        CHECK(countBlock(e.board(), Block::Crate) == 0);
    }
    return true;
}

static bool testWinLoseAndLock() {
    Board b = filler();
    put(b, 3, 1, 2); put(b, 3, 2, 1); put(b, 3, 3, 2); put(b, 2, 2, 2);
    {
        Engine e(12, 0);
        e.loadForTest(b, 1, 100, 6);
        auto steps = e.swapTiles(idx(2, 2), idx(3, 2));
        CHECK(e.lastSwapValid());
        CHECK(e.movesLeft() == 0);
        CHECK(e.state() == GameState::Won);
        CHECK(steps.back().after == e.board());
        CHECK(e.swapTiles(idx(0, 0), idx(0, 1)).empty());
    }
    {
        Engine e(13, 0);
        e.loadForTest(b, 1, 100000, 6);
        auto steps = e.swapTiles(idx(2, 2), idx(3, 2));
        CHECK(e.lastSwapValid());
        CHECK(e.movesLeft() == 0);
        CHECK(e.state() == GameState::Lost);
    }
    {
        Engine e(14, 0);
        e.loadForTest(filler(), 1, 100, 6);
        auto steps = e.swapTiles(idx(0, 0), idx(0, 1));
        CHECK(!e.lastSwapValid());
        CHECK(e.movesLeft() == 1);
        CHECK(e.state() == GameState::Playing);
    }
    return true;
}

static bool testHintsAndShuffle() {
    for (int level : {0, 3, 8, 20, 30, 50, 75, 99}) {
        Engine e(100 + static_cast<uint32_t>(level), level);
        int a = -1, bcell = -1;
        CHECK(e.findHint(a, bcell));
        CHECK(adjacent(a, bcell));
        CHECK(e.board()[a].isAnimal() && e.board()[bcell].isAnimal());
        auto moves = e.allValidMoves();
        CHECK(!moves.empty());
        CHECK(std::find(moves.begin(), moves.end(), std::make_pair(a, bcell)) != moves.end());
        auto steps = e.swapTiles(a, bcell);
        CHECK(e.lastSwapValid());
        CHECK(e.movesLeft() == levels()[static_cast<size_t>(level)].moves - 1);
    }
    // Manual shuffle keeps stones/crates in place and keeps the animal count.
    for (int level : {0, 35, 80}) {
        Engine e(55 + static_cast<uint32_t>(level), level);
        int score0 = e.score();
        int moves0 = e.movesLeft();
        int stones0 = countBlock(e.board(), Block::Stone);
        int crates0 = countBlock(e.board(), Block::Crate);
        Step st;
        CHECK(e.useShuffle(st));
        CHECK(st.type == StepType::Shuffle);
        CHECK(st.after == e.board());
        CHECK(fullBoard(e.board()) && !hasRun(e.board()) && !hasSquare(e.board()) && !e.allValidMoves().empty());
        CHECK(e.shufflesLeft() == kMaxManualShuffles - 1);
        CHECK(e.score() == score0 && e.movesLeft() == moves0);
        CHECK(countBlock(e.board(), Block::Stone) == stones0);
        CHECK(countBlock(e.board(), Block::Crate) == crates0);
        CHECK(e.useShuffle(st));
        CHECK(!e.useShuffle(st));
        CHECK(e.shufflesLeft() == 0);
    }
    return true;
}

static bool testStars() {
    for (int level : {0, 25, 60, 99}) {
        Engine e(1, level);
        const int t1 = e.target(), t2 = e.star2(), t3 = e.star3();
        CHECK(e.starsForScore(0) == 0);
        CHECK(e.starsForScore(t1 - 1) == 0);
        CHECK(e.starsForScore(t1) == 1);
        CHECK(e.starsForScore(t2 - 1) == 1);
        CHECK(e.starsForScore(t2) == 2);
        CHECK(e.starsForScore(t3 - 1) == 2);
        CHECK(e.starsForScore(t3) == 3);
        CHECK(e.starsForScore(999999) == 3);
    }
    return true;
}

struct SimStats {
    int games = 0, wins = 0, stars[4]{}, minScore = 0x7fffffff, maxScore = 0;
    long long totalScore = 0, totalTarget = 0;
    int cratesBroken = 0, specialsFired = 0, autoShuffles = 0;
};

static bool testSimulation() {
    // Random-valid-move simulation across all 100 levels. Checks invariants on
    // hundreds of thousands of moves and prints the difficulty curve used to
    // tune target scores. Set ANIMALPOP_SIM_GAMES to raise the per-level sample.
    int perLevel = 60;
    if (const char* env = std::getenv("ANIMALPOP_SIM_GAMES")) {
        perLevel = std::max(10, std::atoi(env));
    }
    std::mt19937 rng(0xA11CEu);
    for (int chapter = 0; chapter < kChapterCount; ++chapter) {
        SimStats s;
        int minWin = 101, maxWin = -1;
        double sumAvg = 0, sumTarget = 0;
        for (int li = chapter * kLevelsPerChapter; li < (chapter + 1) * kLevelsPerChapter; ++li) {
            const LevelDef& def = levels()[static_cast<size_t>(li)];
            int levelWins = 0;
            for (int g = 0; g < perLevel; ++g) {
                Engine e(static_cast<uint32_t>(g * 2654435761u + li * 97u + 5), li);
                int guard = 0;
                while (e.state() == GameState::Playing && guard++ < 200) {
                    auto moves = e.allValidMoves();
                    if (moves.empty()) {
                        std::cerr << "  no valid move available while playing (level " << li + 1 << " game " << g << ")\n";
                        ++g_failures; return false;
                    }
                    int stonesBefore = countBlock(e.board(), Block::Stone);
                    int cratesBefore = countBlock(e.board(), Block::Crate);
                    // Half the time prefer a move involving a super animal to exercise combos.
                    int pick = static_cast<int>(rng() % moves.size());
                    for (size_t t = 0; t < moves.size(); ++t) {
                        auto [a, b] = moves[t];
                        if ((e.board()[a].special != Special::None || e.board()[b].special != Special::None) && rng() % 2 == 0) {
                            pick = static_cast<int>(t); break;
                        }
                    }
                    auto [a, b] = moves[pick];
                    int beforeScore = e.score();
                    int beforeMoves = e.movesLeft();
                    auto steps = e.swapTiles(a, b);
                    if (!e.lastSwapValid() || steps.size() < 3 || steps[0].type != StepType::Swap) {
                        std::cerr << "  chosen valid move was rejected\n"; ++g_failures; return false;
                    }
                    if (e.movesLeft() != beforeMoves - 1 || e.score() <= beforeScore) {
                        std::cerr << "  move accounting error\n"; ++g_failures; return false;
                    }
                    if (!fullBoard(e.board()) || hasRun(e.board()) || hasSquare(e.board()) || steps.back().after != e.board()) {
                        std::cerr << "  unstable board after resolution (level " << li + 1 << ")\n"; ++g_failures; return false;
                    }
                    if (countBlock(e.board(), Block::Stone) != stonesBefore) {
                        std::cerr << "  stone count changed\n"; ++g_failures; return false;
                    }
                    if (countBlock(e.board(), Block::Crate) > cratesBefore) {
                        std::cerr << "  crate count increased\n"; ++g_failures; return false;
                    }
                    int sum = 0;
                    for (const Step& st : steps) {
                        sum += st.scoreDelta;
                        if (st.type == StepType::Clear) {
                            if (st.bigEffect) ++s.specialsFired;
                        }
                        if (st.type == StepType::Shuffle) ++s.autoShuffles;
                    }
                    if (sum != e.score() - beforeScore) {
                        std::cerr << "  step score sum mismatch\n"; ++g_failures; return false;
                    }
                    if (e.state() == GameState::Playing && e.allValidMoves().empty()) {
                        std::cerr << "  playing state without valid moves (auto shuffle missing)\n"; ++g_failures; return false;
                    }
                }
                if (guard >= 200) { std::cerr << "  move loop guard exceeded\n"; ++g_failures; return false; }
                ++s.games;
                if (e.state() == GameState::Won) { ++s.wins; ++levelWins; }
                s.stars[e.starsForScore(e.score())]++;
                s.totalScore += e.score();
                s.totalTarget += def.target;
                s.cratesBroken += def.crates - countBlock(e.board(), Block::Crate);
                s.minScore = std::min(s.minScore, e.score());
                s.maxScore = std::max(s.maxScore, e.score());
                if (!fullBoard(e.board()) || hasRun(e.board()) || hasSquare(e.board())) {
                    std::cerr << "  final board invalid\n"; ++g_failures; return false;
                }
                if (countBlock(e.board(), Block::Stone) != def.stones) {
                    std::cerr << "  final stone count mismatch\n"; ++g_failures; return false;
                }
            }
            const int lw = static_cast<int>(std::lround(100.0 * levelWins / perLevel));
            minWin = std::min(minWin, lw);
            maxWin = std::max(maxWin, lw);
            sumAvg += static_cast<double>(s.totalScore) / (perLevel * (li - chapter * kLevelsPerChapter + 1));
            sumTarget += def.target;
        }
        std::printf("  L%03d-%03d ch%02d random-play: win %5.1f%% (per-level %3d..%3d%%)  avgScore %5.0f  avgTarget %5.0f  stars[0/1/2/3]=%d/%d/%d/%d  superFires/game %.1f  crates/game %.1f  autoShuffles %d\n",
                    chapter * kLevelsPerChapter + 1, (chapter + 1) * kLevelsPerChapter, chapter + 1,
                    100.0 * s.wins / s.games, minWin, maxWin,
                    static_cast<double>(s.totalScore) / s.games, static_cast<double>(s.totalTarget) / s.games,
                    s.stars[0], s.stars[1], s.stars[2], s.stars[3],
                    static_cast<double>(s.specialsFired) / s.games, static_cast<double>(s.cratesBroken) / s.games, s.autoShuffles);
    }
    return true;
}

// Developer tool: score distribution per (kinds, moves) to calibrate the
// 100-level difficulty curve. Run: engine_tests.exe --calib
static void runCalibration() {
    for (int kinds : {6, 7, 8}) {
        const int templateLevel = kinds == 6 ? 0 : kinds == 7 ? 20 : 50;
        for (int moves : {18, 20, 22, 24, 26}) {
            std::vector<int> scores;
            std::mt19937 rng(12345u + kinds * 100u + moves);
            const int N = 1000;
            for (int g = 0; g < N; ++g) {
                Engine seedEngine(static_cast<uint32_t>(g * 2654435761u + kinds * 31u + moves), templateLevel);
                Engine e(0, templateLevel);
                e.loadForTest(seedEngine.board(), moves, 100000000, kinds);
                while (e.state() == GameState::Playing) {
                    auto vm = e.allValidMoves();
                    if (vm.empty()) break;
                    int pick = static_cast<int>(rng() % vm.size());
                    for (size_t t = 0; t < vm.size(); ++t) {
                        auto [a, b] = vm[t];
                        if ((e.board()[a].special != Special::None || e.board()[b].special != Special::None) && rng() % 2 == 0) {
                            pick = static_cast<int>(t); break;
                        }
                    }
                    e.swapTiles(vm[pick].first, vm[pick].second);
                }
                scores.push_back(e.score());
            }
            std::sort(scores.begin(), scores.end());
            auto q = [&](double p) { return scores[static_cast<size_t>(p * (scores.size() - 1))]; };
            long long sum = 0; for (int x : scores) sum += x;
            std::printf("kinds=%d moves=%2d avg=%5.0f  p05=%5d p15=%5d p25=%5d p50=%5d p75=%5d p90=%5d\n",
                        kinds, moves, static_cast<double>(sum) / N, q(0.05), q(0.15), q(0.25), q(0.50), q(0.75), q(0.90));
            std::fflush(stdout);
        }
    }
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--calib") { runCalibration(); return 0; }
    struct Test { const char* name; bool (*fn)(); };
    const Test tests[] = {
        {"initial-boards", testInitialBoards},
        {"horizontal-match", testBasicHorizontalMatch},
        {"vertical-match", testBasicVerticalMatch},
        {"invalid-swap", testInvalidSwap},
        {"match4-rocket", testMatch4Rocket},
        {"match5-rainbow", testMatch5Rainbow},
        {"bomb-shape", testBombShape},
        {"direct-rocket", testDirectRocket},
        {"double-special", testDoubleSpecialCombo},
        {"rainbow-combos", testRainbowCombos},
        {"lightning-square", testLightningSquare},
        {"crates-stones", testCratesAndStones},
        {"win-lose-lock", testWinLoseAndLock},
        {"hints-shuffle", testHintsAndShuffle},
        {"stars", testStars},
        {"simulation", testSimulation},
    };
    for (const Test& t : tests) {
        int before = g_failures;
        std::printf("[%s]\n", t.name);
        bool ok = t.fn();
        std::printf("  -> %s\n", (ok && g_failures == before) ? "ok" : "FAILED");
    }
    std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
    std::printf("%s\n", g_failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED");
    return g_failures == 0 ? 0 : 1;
}
