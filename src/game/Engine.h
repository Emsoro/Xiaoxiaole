// SPDX-License-Identifier: MIT
// AnimalPop pure game rules: 8x8 match-3 board, special tiles, cascades,
// hints, shuffles and level state. No UI / audio / IO dependencies.
#pragma once

#include <array>
#include <cstdint>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace game {

constexpr int kRows = 8;
constexpr int kCols = 8;
constexpr int kCells = kRows * kCols;
constexpr int kNumKinds = 8;
constexpr int kLevelCount = 100;
constexpr int kChapterCount = 10;
constexpr int kLevelsPerChapter = 10;
constexpr int kMaxManualShuffles = 2;

enum class Special : uint8_t {
    None = 0,
    RowRocket,   // formed by a horizontal run of 4, clears its row
    ColRocket,   // formed by a vertical run of 4, clears its column
    Bomb,        // formed by an L/T intersection, clears 3x3
    Rainbow,     // formed by a straight run of 5+, wildcard
    Lightning,   // formed by a 2x2 square, clears both diagonals
};

enum class Block : uint8_t {
    None = 0,
    Crate,  // destructible obstacle: broken by adjacent clears or any blast
    Stone,  // indestructible obstacle: blocks swapping and matches, cannot be cleared
};

struct Tile {
    int8_t kind = -1;          // -1 = empty / blocker, otherwise 0..kNumKinds-1
    Special special = Special::None;
    Block block = Block::None;

    bool operator==(const Tile&) const = default;
    bool isAnimal() const { return block == Block::None && kind >= 0; }
    bool isCrate() const { return block == Block::Crate; }
    bool isStone() const { return block == Block::Stone; }
    bool isFree() const { return block == Block::None; }
};

using Board = std::array<Tile, kCells>;

inline int idx(int r, int c) { return r * kCols + c; }
inline int rowOf(int i) { return i / kCols; }
inline int colOf(int i) { return i % kCols; }
inline bool adjacent(int a, int b) {
    const int dr = rowOf(a) - rowOf(b);
    const int dc = colOf(a) - colOf(b);
    return (dr * dr + dc * dc) == 1;
}

enum class StepType : uint8_t {
    None = 0,
    Swap,       // animate swap of a/b; "after" is the swapped board
    SwapBack,   // animate swap of a/b back; invalid move
    Clear,      // shrink tiles in "clearing"; spawn "pop" cells; "after" has them removed/spawned
    Fall,       // tiles in "after" drop by "fall"[i] rows (0 = stayed)
    Shuffle,    // whole board shuffled; "after" is the new board
};

enum class StepSound : uint8_t {
    None = 0,
    Match,      // tier 1..4 selects pitch
    Combo,      // cascade >= 3
    Special,    // special tile created
    Rocket,
    Bomb,
    Rainbow,
    Lightning,
};

struct Step {
    StepType type = StepType::None;
    Board after{};
    int a = -1;
    int b = -1;
    std::array<int8_t, kCells> fall{};     // Fall: distance in rows
    std::array<uint8_t, kCells> clearing{};      // Clear: removed animals (in "before")
    std::array<uint8_t, kCells> crateBreaking{}; // Clear: crates destroyed this wave
    std::array<uint8_t, kCells> pop{};           // Clear: cells holding a newly created special
    int clearedCount = 0;
    int cratesBroken = 0;
    int scoreDelta = 0;
    int combo = 0;
    StepSound sound = StepSound::None;
    int soundTier = 1;
    std::string label;     // optional banner label (UTF-8)
    bool bigEffect = false; // rocket / bomb / rainbow fired
};

struct LevelDef {
    int number = 1;       // 1..100
    int chapter = 0;      // 0..9
    const wchar_t* chapterName = L"";
    const wchar_t* tagline = L"";
    int kinds = 6;        // number of animal species in play
    int crates = 0;       // destructible wooden crates on the initial board
    int stones = 0;       // indestructible stones on the initial board
    int moves = 0;
    int target = 0;       // 1 star
    int star2 = 0;
    int star3 = 0;
};

// 100 generated levels with a smooth difficulty curve:
//   1-20   6 species, chapters 1-2
//   21-50  7 species, chapters 3-5
//   51-100 8 species, chapters 6-10
// Target grows overall, moves shrink inside each chapter, and the target score
// moves from the 2nd percentile of random play (very forgiving) to roughly the
// 80th percentile at level 100 (requires deliberate special combos / cascades).
const std::array<LevelDef, kLevelCount>& levels();
const std::array<const wchar_t*, kChapterCount>& chapterNames();

enum class GameState : uint8_t { Playing, Won, Lost };

class Engine {
public:
    Engine(uint32_t seed, int levelIndex);

    // ---- state -----------------------------------------------------------
    const Board& board() const { return board_; }
    int levelIndex() const { return level_; }
    const LevelDef& level() const { return levels()[level_]; }
    int kinds() const { return kinds_; }
    int score() const { return score_; }
    int movesLeft() const { return movesLeft_; }
    int shufflesLeft() const { return shufflesLeft_; }
    int target() const { return target_; }
    int star2() const { return star2_; }
    int star3() const { return star3_; }
    GameState state() const { return state_; }
    bool lastSwapValid() const { return lastValid_; }

    // Stars earned for an arbitrary score in this level (0..3).
    int starsForScore(int score) const;

    // Attempt a swap. Returns the full animation recipe (Swap + SwapBack for
    // an invalid attempt, or Swap + clears/falls/shuffles for a valid one).
    std::vector<Step> swapTiles(int a, int b);

    // A valid move (including special-tile swaps) or false when none exists.
    bool findHint(int& a, int& b) const;
    std::vector<std::pair<int, int>> allValidMoves() const;

    // Manual shuffle (limited per level, does not consume a move).
    // Returns true and appends one Shuffle step, or false when none left.
    bool useShuffle(Step& out);

    // Restart this level with a freshly generated board.
    void restart();

    // Deterministic helper for unit tests / UI self-tests.
    void loadForTest(const Board& b, int movesLeft, int target, int kinds,
                     int score = 0, int star2 = -1, int star3 = -1);
    void setScoreForTest(int score) { score_ = score; }

private:
    struct Run {
        bool horizontal = false;
        bool lightning = false; // 2x2 square pseudo-run -> super lightning
        int length = 0;
        int cells[8]{};
        int kind = -1;
    };
    struct ClearPlan {
        std::array<uint8_t, kCells> toClear{};      // animals cleared by matches/effects
        std::array<uint8_t, kCells> crateDestroy{}; // crates broken by adjacency/effects
        std::array<uint8_t, kCells> triggered{};    // effect-carrying cells
        std::array<uint8_t, kCells> protect{};      // creation cells, never cleared
        std::array<Tile, kCells> creation{};        // kind=-1 when none
        int rocketTrig = 0;
        int bombTrig = 0;
        int rainbowTrig = 0;
        int lightningTrig = 0;
        int createdRockets = 0;
        int createdBombs = 0;
        int createdRainbows = 0;
        int createdLightnings = 0;
        bool manualRainbow = false; // rainbow fired as part of a direct combo
    };

    std::mt19937 rng_;
    Board board_{};
    int level_ = 0;
    int kinds_ = 6;
    int score_ = 0;
    int movesLeft_ = 0;
    int shufflesLeft_ = kMaxManualShuffles;
    int target_ = 0;
    int star2_ = 0;
    int star3_ = 0;
    GameState state_ = GameState::Playing;
    bool lastValid_ = false;

    int randomKind();
    bool makesRunAt(const Board& b, int r, int c, int kind) const;
    bool makesSquareAt(const Board& b, int r, int c, int kind) const;
    bool isPureSquare(const Board& b, int r, int c) const;
    bool squareAt(const Board& b, int r, int c) const;
    bool wouldMatch(const Board& b, int r, int c, int kind) const;
    bool anySquareOnBoard(const Board& b, const std::vector<Run>* runs) const;
    Board obstacleLayout() const;
    bool fillAnimals(Board& b);
    Board generateBoard();
    bool hasValidMove(const Board& b) const;
    bool isBasicSwapValid(const Board& b, int a, int bcell) const;
    bool matchAt(const Board& b, int r, int c) const;
    void shuffleBoard(bool preserveTiles);

    void findRuns(const Board& b, std::vector<Run>& runs) const;
    void findSquares(const Board& b, const std::vector<Run>& runs, std::vector<Run>& squares) const;
    ClearPlan planFromRuns(const Board& b, const std::vector<Run>& runs, int preferred) const;
    void expandEffects(const Board& b, ClearPlan& plan) const;
    void applyWave(const Board& b, const ClearPlan& plan, int combo, std::vector<Step>& steps);
    void applyGravityAndRefill(std::vector<Step>& steps);
    void normalCascadeLoop(int preferred, std::vector<Step>& steps, int& combo);
    ClearPlan planSpecialSwap(const Board& afterSwap, int a, int b) const;
};

} // namespace game
