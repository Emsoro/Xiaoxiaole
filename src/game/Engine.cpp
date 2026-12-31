// SPDX-License-Identifier: MIT
#include "game/Engine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

namespace game {

namespace {

bool anyRunOnBoard(const Board& b) {
    for (int r = 0; r < kRows; ++r) {
        for (int c = 0; c + 2 < kCols; ++c) {
            const int k = b[idx(r, c)].kind;
            if (k >= 0 && b[idx(r, c + 1)].kind == k && b[idx(r, c + 2)].kind == k) return true;
        }
    }
    for (int c = 0; c < kCols; ++c) {
        for (int r = 0; r + 2 < kRows; ++r) {
            const int k = b[idx(r, c)].kind;
            if (k >= 0 && b[idx(r + 1, c)].kind == k && b[idx(r + 2, c)].kind == k) return true;
        }
    }
    return false;
}

bool anySquareOnBoard(const Board& b) {
    for (int r = 0; r + 1 < kRows; ++r) {
        for (int c = 0; c + 1 < kCols; ++c) {
            const int k = b[idx(r, c)].kind;
            if (k < 0) continue;
            if (b[idx(r, c + 1)].kind == k && b[idx(r + 1, c)].kind == k && b[idx(r + 1, c + 1)].kind == k)
                return true;
        }
    }
    return false;
}

} // namespace

namespace {

struct ChapterInfo {
    const wchar_t* name;
    const wchar_t* tagline;
};

constexpr std::array<ChapterInfo, kChapterCount> kChapters = {{
    {L"林间初遇", L"清晨草地，小动物们第一次见面"},
    {L"蘑菇小径", L"露珠闪闪的林间小路，木箱开始出现"},
    {L"草原派对", L"小虎加入，一起搬开挡路的木箱"},
    {L"溪谷探险", L"跨过溪石，寻找隐藏的星星"},
    {L"花海追逐", L"花香里来一场连击比赛"},
    {L"竹林秘境", L"全员集结，八种动物各显神通"},
    {L"星光营地", L"篝火旁，向更高的分数出发"},
    {L"云端瀑布", L"水声叮咚，连击不要停"},
    {L"金色山巅", L"一步一步登上山顶"},
    {L"百兽庆典", L"最后十关，成为消消乐大师"},
}};

// Random-play mean score at 20 moves and slope per extra move. Used as the
// starting point for the 100-level target curve; obstacle-bearing levels are
// re-checked by Tests.cpp's simulation.
struct ScoreModel {
    int kinds;
    double base20;
    double perMove;
    double obstacleScale; // average obstacle drag on score potential
};
constexpr std::array<ScoreModel, 3> kScoreModels = {{
    {6, 7959.0, 404.0, 1.00},
    {7, 6644.0, 291.0, 0.98},
    {8, 5666.0, 259.0, 0.96},
}};

int roundTo10(double x) { return static_cast<int>(std::lround(x / 10.0) * 10.0); }

int cratesForLevel(int number) {
    if (number <= 3) return 0; // levels 1-3: clean tutorial boards
    return std::min(12, 2 + (number - 4) / 8);
}

int stonesForLevel(int number) {
    if (number <= 8) return 0; // stones enter at level 9
    return std::min(8, 1 + (number - 9) / 13);
}

std::array<LevelDef, kLevelCount> buildLevels() {
    std::array<LevelDef, kLevelCount> out{};
    int previousTarget = 0;
    for (int i = 0; i < kLevelCount; ++i) {
        const int number = i + 1;
        const double t = static_cast<double>(i) / static_cast<double>(kLevelCount - 1);
        LevelDef def;
        def.number = number;
        def.chapter = i / kLevelsPerChapter;
        def.chapterName = kChapters[def.chapter].name;
        def.tagline = kChapters[def.chapter].tagline;
        def.crates = cratesForLevel(number);
        def.stones = stonesForLevel(number);

        // Species unlock at chapter boundaries (levels 21 and 51).
        if (number <= 20) {
            def.kinds = 6;
            def.moves = 26 - static_cast<int>(std::lround(3.0 * (number - 1) / 19.0));
        } else if (number <= 50) {
            def.kinds = 7;
            def.moves = 26 - static_cast<int>(std::lround(3.0 * (number - 21) / 29.0));
        } else {
            def.kinds = 8;
            def.moves = 26 - static_cast<int>(std::lround(4.0 * (number - 51) / 49.0));
        }

        const ScoreModel& model = kScoreModels[static_cast<size_t>(def.kinds - 6)];
        const double mean = (model.base20 + model.perMove * (def.moves - 20)) * model.obstacleScale;
        // Smooth difficulty factor: very forgiving at level 1, rising to a
        // challenge that needs special-animal combos by level 100.
        const double factor = 0.50 + 0.55 * std::pow(t, 1.25);
        const int raw = roundTo10(mean * factor);
        def.target = std::max(previousTarget, raw);
        previousTarget = def.target;
        def.star2 = roundTo10(def.target * 1.28);
        def.star3 = roundTo10(def.target * 1.60);
        out[static_cast<size_t>(i)] = def;
    }
    return out;
}
} // namespace

const std::array<LevelDef, kLevelCount>& levels() {
    static const std::array<LevelDef, kLevelCount> kLevels = buildLevels();
    return kLevels;
}

const std::array<const wchar_t*, kChapterCount>& chapterNames() {
    static const std::array<const wchar_t*, kChapterCount> names = [] {
        std::array<const wchar_t*, kChapterCount> n{};
        for (int i = 0; i < kChapterCount; ++i) n[static_cast<size_t>(i)] = kChapters[static_cast<size_t>(i)].name;
        return n;
    }();
    return names;
}

Engine::Engine(uint32_t seed, int levelIndex)
    : rng_(seed), level_(std::clamp(levelIndex, 0, kLevelCount - 1)) {
    restart();
}

int Engine::starsForScore(int score) const {
    if (score >= star3_) return 3;
    if (score >= star2_) return 2;
    if (score >= target_) return 1;
    return 0;
}

void Engine::restart() {
    const LevelDef& def = levels()[static_cast<size_t>(level_)];
    kinds_ = def.kinds;
    movesLeft_ = def.moves;
    target_ = def.target;
    star2_ = def.star2;
    star3_ = def.star3;
    score_ = 0;
    shufflesLeft_ = kMaxManualShuffles;
    state_ = GameState::Playing;
    lastValid_ = false;
    board_ = generateBoard();
}

int Engine::randomKind() {
    std::uniform_int_distribution<int> dist(0, kinds_ - 1);
    return dist(rng_);
}

bool Engine::makesRunAt(const Board& b, int r, int c, int kind) const {
    if (c >= 2 && b[idx(r, c - 1)].kind == kind && b[idx(r, c - 2)].kind == kind) return true;
    if (r >= 2 && b[idx(r - 1, c)].kind == kind && b[idx(r - 2, c)].kind == kind) return true;
    return false;
}

bool Engine::makesSquareAt(const Board& b, int r, int c, int kind) const {
    if (r < 1 || c < 1) return false;
    return b[idx(r - 1, c - 1)].kind == kind && b[idx(r - 1, c)].kind == kind && b[idx(r, c - 1)].kind == kind;
}

bool Engine::wouldMatch(const Board& b, int r, int c, int kind) const {
    return makesRunAt(b, r, c, kind) || makesSquareAt(b, r, c, kind);
}

// 2x2 same-kind block whose four cells are not part of any straight run.
bool Engine::isPureSquare(const Board& b, int r, int c) const {
    if (r < 0 || c < 0 || r + 1 >= kRows || c + 1 >= kCols) return false;
    const int k = b[idx(r, c)].kind;
    if (k < 0) return false;
    const std::array<std::pair<int, int>, 4> p = {{{r, c}, {r, c + 1}, {r + 1, c}, {r + 1, c + 1}}};
    for (const auto& [rr, cc] : p) if (b[idx(rr, cc)].kind != k) return false;
    for (const auto& [rr, cc] : p) if (matchAt(b, rr, cc)) return false;
    return true;
}

bool Engine::squareAt(const Board& b, int r, int c) const {
    for (int rr = r - 1; rr <= r; ++rr)
        for (int cc = c - 1; cc <= c; ++cc)
            if (isPureSquare(b, rr, cc)) return true;
    return false;
}

bool Engine::anySquareOnBoard(const Board& b, const std::vector<Run>* runs) const {
    std::array<uint8_t, kCells> inRun{};
    if (runs) {
        for (const Run& run : *runs) {
            if (run.lightning) continue;
            for (int j = 0; j < run.length; ++j) inRun[run.cells[j]] = 1;
        }
    }
    for (int r = 0; r + 1 < kRows; ++r) {
        for (int c = 0; c + 1 < kCols; ++c) {
            const int k = b[idx(r, c)].kind;
            if (k < 0) continue;
            const int a = idx(r, c), bb = idx(r, c + 1), cc = idx(r + 1, c), d = idx(r + 1, c + 1);
            if (b[bb].kind != k || b[cc].kind != k || b[d].kind != k) continue;
            if (!runs) return true;
            if (!inRun[a] && !inRun[bb] && !inRun[cc] && !inRun[d]) return true;
        }
    }
    return false;
}

// Deterministic obstacle layout per level: rotated/mirrored anchor subsets so
// patterns stay varied while counts grow smoothly. Stone and crate anchor
// pools are disjoint, so they never collide.
Board Engine::obstacleLayout() const {
    const LevelDef& def = levels()[static_cast<size_t>(level_)];
    Board b{};
    if (def.stones <= 0 && def.crates <= 0) return b;

    // Stone anchors ordered from inner spots to edge centers to corners.
    static constexpr std::pair<int, int> kStoneAnchors[16] = {
        {2, 2}, {5, 5}, {2, 5}, {5, 2},
        {0, 3}, {7, 4}, {3, 7}, {4, 0},
        {0, 0}, {7, 7}, {0, 7}, {7, 0},
        {6, 2}, {1, 5}, {5, 1}, {2, 6},
    };
    // Crate anchors (no overlap with the stone pool).
    static constexpr std::pair<int, int> kCrateAnchors[20] = {
        {1, 1}, {1, 6}, {6, 1}, {6, 6},
        {0, 1}, {0, 6}, {7, 1}, {7, 6},
        {1, 0}, {6, 0}, {1, 7}, {6, 7},
        {3, 3}, {4, 4}, {3, 4}, {4, 3},
        {2, 0}, {0, 2}, {5, 7}, {7, 5},
    };

    const int sym = (((level_ + 1) / 3) + def.chapter) % 8;
    auto transform = [sym](int r, int c) -> std::pair<int, int> {
        switch (sym) {
        case 0: return {r, c};
        case 1: return {c, kRows - 1 - r};
        case 2: return {kRows - 1 - r, kCols - 1 - c};
        case 3: return {kCols - 1 - c, r};
        case 4: return {r, kCols - 1 - c};
        case 5: return {kRows - 1 - r, c};
        case 6: return {c, r};
        default: return {kCols - 1 - c, kRows - 1 - r};
        }
    };
    const int ns = std::min(def.stones, 16);
    for (int i = 0; i < ns; ++i) {
        auto [r, c] = transform(kStoneAnchors[i].first, kStoneAnchors[i].second);
        b[idx(r, c)] = Tile{-1, Special::None, Block::Stone};
    }
    const int nc = std::min(def.crates, 20);
    for (int i = 0; i < nc; ++i) {
        auto [r, c] = transform(kCrateAnchors[i].first, kCrateAnchors[i].second);
        if (b[idx(r, c)].block == Block::Stone) continue;
        b[idx(r, c)] = Tile{-1, Special::None, Block::Crate};
    }
    return b;
}

bool Engine::fillAnimals(Board& b) {
    const std::array<Block, kCells> layout = [&] {
        std::array<Block, kCells> l{};
        for (int i = 0; i < kCells; ++i) l[i] = b[i].block;
        return l;
    }();
    for (int attempt = 0; attempt < 4000; ++attempt) {
        Board t = b;
        bool ok = true;
        for (int r = 0; r < kRows && ok; ++r) {
            for (int c = 0; c < kCols; ++c) {
                if (layout[idx(r, c)] != Block::None) continue;
                int kind = -1;
                for (int tries = 0; tries < 64; ++tries) {
                    const int candidate = randomKind();
                    if (!makesRunAt(t, r, c, candidate) && !makesSquareAt(t, r, c, candidate)) {
                        kind = candidate;
                        break;
                    }
                }
                if (kind < 0) { ok = false; break; }
                t[idx(r, c)] = Tile{static_cast<int8_t>(kind), Special::None, Block::None};
            }
        }
        if (ok && hasValidMove(t) && !anyRunOnBoard(t) && !anySquareOnBoard(t, nullptr)) {
            b = t;
            return true;
        }
    }
    return false;
}

Board Engine::generateBoard() {
    for (int outer = 0; outer < 50; ++outer) {
        Board b = obstacleLayout();
        if (fillAnimals(b)) return b;
    }
    // Practically unreachable fallback: deterministic no-run layout.
    Board b = obstacleLayout();
    for (int r = 0; r < kRows; ++r) {
        for (int c = 0; c < kCols; ++c) {
            if (b[idx(r, c)].block != Block::None) continue;
            int kind = 0;
            for (; kind < kinds_; ++kind) {
                if (!makesRunAt(b, r, c, kind) && !makesSquareAt(b, r, c, kind)) break;
            }
            b[idx(r, c)] = Tile{static_cast<int8_t>(kind % kinds_), Special::None, Block::None};
        }
    }
    return b;
}

bool Engine::matchAt(const Board& b, int r, int c) const {
    const int k = b[idx(r, c)].kind;
    if (k < 0) return false;
    int h = 1;
    for (int cc = c - 1; cc >= 0 && b[idx(r, cc)].kind == k; --cc) ++h;
    for (int cc = c + 1; cc < kCols && b[idx(r, cc)].kind == k; ++cc) ++h;
    if (h >= 3) return true;
    int v = 1;
    for (int rr = r - 1; rr >= 0 && b[idx(rr, c)].kind == k; --rr) ++v;
    for (int rr = r + 1; rr < kRows && b[idx(rr, c)].kind == k; ++rr) ++v;
    return v >= 3;
}

bool Engine::isBasicSwapValid(const Board& b, int a, int bcell) const {
    if (!b[a].isAnimal() || !b[bcell].isAnimal()) return false;
    if (b[a].special != Special::None || b[bcell].special != Special::None) return true;
    Board t = b;
    std::swap(t[a], t[bcell]);
    const int ra = rowOf(a), ca = colOf(a), rb = rowOf(bcell), cb = colOf(bcell);
    return matchAt(t, ra, ca) || matchAt(t, rb, cb) || squareAt(t, ra, ca) || squareAt(t, rb, cb);
}

bool Engine::hasValidMove(const Board& b) const {
    for (int r = 0; r < kRows; ++r) {
        for (int c = 0; c < kCols; ++c) {
            const int i = idx(r, c);
            if (c + 1 < kCols && isBasicSwapValid(b, i, idx(r, c + 1))) return true;
            if (r + 1 < kRows && isBasicSwapValid(b, i, idx(r + 1, c))) return true;
        }
    }
    return false;
}

bool Engine::findHint(int& a, int& b) const {
    for (int r = 0; r < kRows; ++r) {
        for (int c = 0; c < kCols; ++c) {
            const int i = idx(r, c);
            if (c + 1 < kCols && isBasicSwapValid(board_, i, idx(r, c + 1))) { a = i; b = idx(r, c + 1); return true; }
            if (r + 1 < kRows && isBasicSwapValid(board_, i, idx(r + 1, c))) { a = i; b = idx(r + 1, c); return true; }
        }
    }
    return false;
}

std::vector<std::pair<int, int>> Engine::allValidMoves() const {
    std::vector<std::pair<int, int>> out;
    for (int r = 0; r < kRows; ++r) {
        for (int c = 0; c < kCols; ++c) {
            const int i = idx(r, c);
            if (c + 1 < kCols && isBasicSwapValid(board_, i, idx(r, c + 1))) out.emplace_back(i, idx(r, c + 1));
            if (r + 1 < kRows && isBasicSwapValid(board_, i, idx(r + 1, c))) out.emplace_back(i, idx(r + 1, c));
        }
    }
    return out;
}

void Engine::shuffleBoard(bool preserveTiles) {
    if (!preserveTiles) { board_ = generateBoard(); return; }

    // Fixed blockers stay where they are; animals (with their specials) are
    // permuted among the remaining cells.
    Board fixed{};
    std::vector<int> freeCells;
    for (int i = 0; i < kCells; ++i) {
        if (board_[i].block != Block::None) fixed[i] = board_[i];
        else freeCells.push_back(i);
    }
    std::vector<Tile> pool;
    pool.reserve(freeCells.size());
    for (int cell : freeCells) if (board_[cell].isAnimal()) pool.push_back(board_[cell]);
    if (pool.size() != freeCells.size()) { board_ = generateBoard(); return; }

    for (int attempt = 0; attempt < 800; ++attempt) {
        std::shuffle(pool.begin(), pool.end(), rng_);
        Board b = fixed;
        for (size_t i = 0; i < freeCells.size(); ++i) b[static_cast<size_t>(freeCells[i])] = pool[i];
        if (!anyRunOnBoard(b) && !anySquareOnBoard(b, nullptr) && hasValidMove(b)) { board_ = b; return; }
    }
    Board retry = fixed;
    if (fillAnimals(retry)) { board_ = retry; return; }
    board_ = generateBoard();
}

void Engine::findRuns(const Board& b, std::vector<Run>& runs) const {
    runs.clear();
    for (int r = 0; r < kRows; ++r) {
        int c = 0;
        while (c < kCols) {
            const int k = b[idx(r, c)].kind;
            if (k < 0) { ++c; continue; }
            int e = c + 1;
            while (e < kCols && b[idx(r, e)].kind == k) ++e;
            const int len = e - c;
            if (len >= 3) {
                Run run;
                run.horizontal = true;
                run.length = len;
                run.kind = k;
                for (int i = 0; i < len; ++i) run.cells[i] = idx(r, c + i);
                runs.push_back(run);
            }
            c = e;
        }
    }
    for (int c = 0; c < kCols; ++c) {
        int r = 0;
        while (r < kRows) {
            const int k = b[idx(r, c)].kind;
            if (k < 0) { ++r; continue; }
            int e = r + 1;
            while (e < kRows && b[idx(e, c)].kind == k) ++e;
            const int len = e - r;
            if (len >= 3) {
                Run run;
                run.horizontal = false;
                run.length = len;
                run.kind = k;
                for (int i = 0; i < len; ++i) run.cells[i] = idx(r + i, c);
                runs.push_back(run);
            }
            r = e;
        }
    }
}

void Engine::findSquares(const Board& b, const std::vector<Run>& runs, std::vector<Run>& squares) const {
    squares.clear();
    std::array<uint8_t, kCells> inRun{};
    for (const Run& run : runs)
        for (int j = 0; j < run.length; ++j) inRun[run.cells[j]] = 1;
    for (int r = 0; r + 1 < kRows; ++r) {
        for (int c = 0; c + 1 < kCols; ++c) {
            const int k = b[idx(r, c)].kind;
            if (k < 0) continue;
            const int c0 = idx(r, c), c1 = idx(r, c + 1), c2 = idx(r + 1, c), c3 = idx(r + 1, c + 1);
            if (b[c1].kind != k || b[c2].kind != k || b[c3].kind != k) continue;
            if (inRun[c0] || inRun[c1] || inRun[c2] || inRun[c3]) continue;
            Run sq;
            sq.horizontal = false;
            sq.lightning = true;
            sq.length = 4;
            sq.kind = k;
            sq.cells[0] = c0; sq.cells[1] = c1; sq.cells[2] = c2; sq.cells[3] = c3;
            squares.push_back(sq);
        }
    }
}

Engine::ClearPlan Engine::planFromRuns(const Board& b, const std::vector<Run>& runs, int preferred) const {
    ClearPlan plan;
    std::array<int, kCells> hIdx, vIdx;
    hIdx.fill(-1);
    vIdx.fill(-1);
    std::vector<uint8_t> served(runs.size(), 0);
    std::array<uint8_t, kCells> claimed{};

    for (int ri = 0; ri < static_cast<int>(runs.size()); ++ri) {
        const Run& run = runs[ri];
        for (int j = 0; j < run.length; ++j) {
            const int cell = run.cells[j];
            plan.toClear[cell] = 1; // squares are temporarily "to clear" until one cell is protected
            if (run.lightning) continue;
            if (run.horizontal) hIdx[cell] = ri; else vIdx[cell] = ri;
        }
    }

    auto create = [&](int cell, Special sp) {
        plan.creation[cell] = Tile{b[cell].kind, sp, Block::None};
        claimed[cell] = 1;
        plan.protect[cell] = 1;
        plan.toClear[cell] = 0;
        if (sp == Special::Rainbow) ++plan.createdRainbows;
        else if (sp == Special::Bomb) ++plan.createdBombs;
        else if (sp == Special::Lightning) ++plan.createdLightnings;
        else ++plan.createdRockets;
    };

    // 1) L/T intersections become bombs (or a rainbow when an arm is 5+).
    std::vector<int> intersections;
    for (int i = 0; i < kCells; ++i) {
        if (hIdx[i] >= 0 && vIdx[i] >= 0) intersections.push_back(i);
    }
    if (preferred >= 0) {
        auto it = std::find(intersections.begin(), intersections.end(), preferred);
        if (it != intersections.end()) std::rotate(intersections.begin(), it, it + 1);
    }
    for (int cell : intersections) {
        const int h = hIdx[cell], v = vIdx[cell];
        if (served[h] || served[v] || claimed[cell]) continue;
        const bool rainbow = runs[h].length >= 5 || runs[v].length >= 5;
        create(cell, rainbow ? Special::Rainbow : Special::Bomb);
        served[h] = served[v] = 1;
    }

    // 2) The player's destination tile gets first pick of a run special when
    // it belongs to an unserved run of 4 or 5.
    if (preferred >= 0 && !claimed[preferred]) {
        int bestRun = -1;
        for (int ri : {hIdx[preferred], vIdx[preferred]}) {
            if (ri < 0 || served[ri] || runs[ri].length < 4) continue;
            if (bestRun < 0 || runs[ri].length > runs[bestRun].length) bestRun = ri;
        }
        if (bestRun >= 0) {
            const Special sp = runs[bestRun].length >= 5
                ? Special::Rainbow
                : (runs[bestRun].horizontal ? Special::RowRocket : Special::ColRocket);
            for (int ri : {hIdx[preferred], vIdx[preferred]}) {
                if (ri >= 0 && !served[ri] && runs[ri].length >= 3) served[ri] = 1;
            }
            create(preferred, sp);
        }
    }

    // 3) 2x2 squares become super lightning.
    for (int ri = 0; ri < static_cast<int>(runs.size()); ++ri) {
        if (!runs[ri].lightning || served[ri]) continue;
        const Run& sq = runs[ri];
        int chosen = -1;
        if (preferred >= 0) {
            for (int j = 0; j < 4; ++j) if (sq.cells[j] == preferred && !claimed[preferred]) chosen = preferred;
        }
        if (chosen < 0) {
            for (int j = 0; j < 4 && chosen < 0; ++j) if (!claimed[sq.cells[j]]) chosen = sq.cells[j];
        }
        if (chosen >= 0) create(chosen, Special::Lightning);
        served[ri] = 1;
    }

    // 4) Remaining straight runs: 5+ -> rainbow, 4 -> rocket, longest first.
    std::vector<int> order(runs.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int x, int y) {
        return runs[x].length > runs[y].length;
    });
    for (int ri : order) {
        if (served[ri]) continue;
        const Run& run = runs[ri];
        if (run.lightning || run.length < 4) continue;
        const int center = run.length / 2;
        int chosen = -1;
        for (int d = 0; d < run.length && chosen < 0; ++d) {
            for (int sign : {1, -1}) {
                const int pos = center + sign * d;
                if (pos < 0 || pos >= run.length) continue;
                const int cell = run.cells[pos];
                if (!claimed[cell]) { chosen = cell; break; }
            }
        }
        if (chosen < 0) { served[ri] = 1; continue; }
        const Special sp = run.length >= 5
            ? Special::Rainbow
            : (run.horizontal ? Special::RowRocket : Special::ColRocket);
        create(chosen, sp);
        served[ri] = 1;
    }

    // Existing specials swept into this match fire their effects.
    for (int i = 0; i < kCells; ++i) {
        if (plan.toClear[i] && b[i].special != Special::None) plan.triggered[i] = 1;
    }
    expandEffects(b, plan);
    return plan;
}

void Engine::expandEffects(const Board& b, ClearPlan& plan) const {
    std::vector<int> queue;
    for (int i = 0; i < kCells; ++i) if (plan.triggered[i]) queue.push_back(i);

    auto addAffected = [&](int cell) {
        if (cell < 0 || cell >= kCells) return;
        if (plan.protect[cell]) return;
        const Tile& t = b[cell];
        if (t.isStone()) return; // stones are indestructible
        if (t.isCrate()) { plan.crateDestroy[cell] = 1; return; }
        if (t.kind < 0) return;
        if (plan.toClear[cell]) return;
        plan.toClear[cell] = 1;
        if (t.special != Special::None && !plan.triggered[cell]) {
            plan.triggered[cell] = 1;
            queue.push_back(cell);
        }
    };

    for (size_t head = 0; head < queue.size(); ++head) {
        const int cell = queue[head];
        const Tile& t = b[cell];
        switch (t.special) {
        case Special::None:
            break;
        case Special::RowRocket: {
            ++plan.rocketTrig;
            const int r = rowOf(cell);
            for (int c = 0; c < kCols; ++c) addAffected(idx(r, c));
            break;
        }
        case Special::ColRocket: {
            ++plan.rocketTrig;
            const int c = colOf(cell);
            for (int r = 0; r < kRows; ++r) addAffected(idx(r, c));
            break;
        }
        case Special::Bomb: {
            ++plan.bombTrig;
            const int r = rowOf(cell), c = colOf(cell);
            for (int rr = std::max(0, r - 1); rr <= std::min(kRows - 1, r + 1); ++rr)
                for (int cc = std::max(0, c - 1); cc <= std::min(kCols - 1, c + 1); ++cc)
                    addAffected(idx(rr, cc));
            break;
        }
        case Special::Rainbow: {
            ++plan.rainbowTrig;
            for (int i = 0; i < kCells; ++i)
                if (b[i].kind == t.kind && b[i].isAnimal()) addAffected(i);
            break;
        }
        case Special::Lightning: {
            ++plan.lightningTrig;
            const int r = rowOf(cell), c = colOf(cell);
            for (int d = -7; d <= 7; ++d) {
                const int r1 = r + d, c1 = c + d;
                if (r1 >= 0 && r1 < kRows && c1 >= 0 && c1 < kCols) addAffected(idx(r1, c1));
                const int r2 = r + d, c2 = c - d;
                if (r2 >= 0 && r2 < kRows && c2 >= 0 && c2 < kCols) addAffected(idx(r2, c2));
            }
            break;
        }
        }
    }

    // Crates orthogonally touching any cleared animal break open too.
    for (int i = 0; i < kCells; ++i) {
        if (!plan.toClear[i]) continue;
        const int r = rowOf(i), c = colOf(i);
        const int nr[4] = {r - 1, r + 1, r, r};
        const int nc[4] = {c, c, c - 1, c + 1};
        for (int d = 0; d < 4; ++d) {
            if (nr[d] < 0 || nr[d] >= kRows || nc[d] < 0 || nc[d] >= kCols) continue;
            const int n = idx(nr[d], nc[d]);
            if (b[n].isCrate()) plan.crateDestroy[n] = 1;
        }
    }
}

Engine::ClearPlan Engine::planSpecialSwap(const Board& afterSwap, int a, int b) const {
    ClearPlan plan;
    // afterSwap[a] == original[b], afterSwap[b] == original[a]
    const Tile& tA = afterSwap[a];
    const Tile& tB = afterSwap[b];
    const bool ra = tA.special == Special::Rainbow;
    const bool rb = tB.special == Special::Rainbow;
    Board work = afterSwap; // may carry converted specials for effect expansion

    if (ra && rb) {
        for (int i = 0; i < kCells; ++i) {
            if (!afterSwap[i].isAnimal()) continue;
            plan.toClear[i] = 1;
            if (i != a && i != b && afterSwap[i].special != Special::None) plan.triggered[i] = 1;
        }
        plan.rainbowTrig = 2;
        plan.manualRainbow = true;
        expandEffects(work, plan);
        return plan;
    }

    if (ra || rb) {
        const int rainbowPos = ra ? a : b;
        const int otherPos = ra ? b : a;
        const int targetKind = afterSwap[otherPos].kind;
        const Special targetSpecial = afterSwap[otherPos].special;
        plan.toClear[rainbowPos] = 1;
        plan.rainbowTrig = 1;
        plan.manualRainbow = true;

        if (targetSpecial == Special::None) {
            for (int i = 0; i < kCells; ++i) {
                if (i == rainbowPos) continue;
                if (afterSwap[i].isAnimal() && afterSwap[i].kind == targetKind) {
                    plan.toClear[i] = 1;
                    if (afterSwap[i].special != Special::None) plan.triggered[i] = 1;
                }
            }
        } else {
            // Every animal of the target species (except the rainbow itself)
            // becomes the other special, then all of them detonate.
            for (int i = 0; i < kCells; ++i) {
                if (i == rainbowPos) continue;
                if (afterSwap[i].isAnimal() && afterSwap[i].kind == targetKind) {
                    work[i].special = targetSpecial;
                    plan.toClear[i] = 1;
                    plan.triggered[i] = 1;
                }
            }
        }
        expandEffects(work, plan);
        return plan;
    }

    // Two non-rainbow specials detonate at their swapped positions.
    plan.toClear[a] = 1;
    plan.toClear[b] = 1;
    plan.triggered[a] = 1;
    plan.triggered[b] = 1;
    expandEffects(work, plan);
    return plan;
}

void Engine::applyWave(const Board& b, const ClearPlan& plan, int combo, std::vector<Step>& steps) {
    Board after = b;
    int cleared = 0, cratesBroken = 0;
    for (int i = 0; i < kCells; ++i) {
        if (plan.toClear[i] && b[i].isAnimal() && !plan.protect[i]) {
            after[i] = Tile{};
            ++cleared;
        }
        if (plan.crateDestroy[i] && b[i].isCrate()) {
            after[i] = Tile{};
            ++cratesBroken;
        }
    }
    for (int i = 0; i < kCells; ++i) {
        if (plan.protect[i] && plan.creation[i].kind >= 0) after[i] = plan.creation[i];
    }

    const int createdSpecials = plan.createdRockets + plan.createdBombs + plan.createdRainbows + plan.createdLightnings;
    const int trigRockets = plan.rocketTrig;
    const int trigBombs = plan.bombTrig;
    const int trigRainbows = plan.rainbowTrig;
    const int trigLightnings = plan.lightningTrig;
    const int delta =
        50 * cleared * combo
        + 40 * cratesBroken * combo
        + (80 * trigRockets + 120 * trigBombs + 150 * trigRainbows + 110 * trigLightnings) * combo
        + (60 * plan.createdRockets + 100 * plan.createdBombs + 160 * plan.createdRainbows + 120 * plan.createdLightnings);
    score_ += delta;

    Step st;
    st.type = StepType::Clear;
    st.after = after;
    st.clearing = plan.toClear;
    st.crateBreaking = plan.crateDestroy;
    for (int i = 0; i < kCells; ++i) st.pop[i] = plan.protect[i];
    st.clearedCount = cleared;
    st.cratesBroken = cratesBroken;
    st.scoreDelta = delta;
    st.combo = combo;
    st.bigEffect = (trigRockets + trigBombs + trigRainbows + trigLightnings) > 0;

    if (trigRainbows > 0) {
        st.sound = StepSound::Rainbow;
        st.label = "彩虹风暴！";
    } else if (trigBombs > 0) {
        st.sound = StepSound::Bomb;
        st.label = "炸弹来袭！";
    } else if (trigLightnings > 0) {
        st.sound = StepSound::Lightning;
        st.label = "超级闪电！";
    } else if (trigRockets > 0) {
        st.sound = StepSound::Rocket;
        st.label = "火箭冲刺！";
    } else if (createdSpecials > 0) {
        st.sound = StepSound::Special;
        st.label = plan.createdRainbows > 0 ? "超级彩虹！"
                 : plan.createdLightnings > 0 ? "超级闪电！"
                 : plan.createdBombs > 0 ? "超级炸弹！" : "超级火箭！";
    } else if (combo >= 3) {
        st.sound = StepSound::Combo;
        st.label = "连击 x" + std::to_string(combo) + "！";
    } else {
        st.sound = StepSound::Match;
        if (combo == 2) st.label = "连击 x2！";
    }
    st.soundTier = std::clamp(combo, 1, 4);

    steps.push_back(st);
    board_ = after;
}

void Engine::applyGravityAndRefill(std::vector<Step>& steps) {
    Board after = board_; // keeps stones and surviving crates in place
    std::array<int8_t, kCells> fall{};

    for (int c = 0; c < kCols; ++c) {
        std::vector<int> freeRows;
        std::vector<std::pair<int, Tile>> survivors;
        for (int r = 0; r < kRows; ++r) {
            const Tile& t = board_[idx(r, c)];
            if (t.isStone() || t.isCrate()) continue;
            freeRows.push_back(r);
            if (t.isAnimal()) survivors.emplace_back(r, t);
            after[idx(r, c)] = Tile{};
        }
        const int k = static_cast<int>(survivors.size());
        const int freeCount = static_cast<int>(freeRows.size());
        const int newCount = freeCount - k;
        for (int i = 0; i < k; ++i) {
            const int target = freeRows[static_cast<size_t>(newCount + i)];
            after[idx(target, c)] = survivors[static_cast<size_t>(i)].second;
            fall[idx(target, c)] = static_cast<int8_t>(target - survivors[static_cast<size_t>(i)].first);
        }
        for (int i = 0; i < newCount; ++i) {
            const int target = freeRows[static_cast<size_t>(i)];
            after[idx(target, c)] = Tile{static_cast<int8_t>(randomKind()), Special::None, Block::None};
            fall[idx(target, c)] = static_cast<int8_t>(newCount);
        }
    }
    Step st;
    st.type = StepType::Fall;
    st.after = after;
    st.fall = fall;
    steps.push_back(st);
    board_ = after;
}

void Engine::normalCascadeLoop(int preferred, std::vector<Step>& steps, int& combo) {
    int pref = preferred;
    for (int guard = 0; guard < 256; ++guard) {
        std::vector<Run> runs, squares;
        findRuns(board_, runs);
        findSquares(board_, runs, squares);
        if (runs.empty() && squares.empty()) break;
        runs.insert(runs.end(), squares.begin(), squares.end());
        ClearPlan plan = planFromRuns(board_, runs, pref);
        applyWave(board_, plan, combo, steps);
        ++combo;
        pref = -1;
        applyGravityAndRefill(steps);
    }
}

std::vector<Step> Engine::swapTiles(int a, int b) {
    std::vector<Step> steps;
    lastValid_ = false;
    if (state_ != GameState::Playing || movesLeft_ <= 0) return steps;
    if (a < 0 || b < 0 || a >= kCells || b >= kCells || !adjacent(a, b)) return steps;
    if (!board_[a].isAnimal() || !board_[b].isAnimal()) return steps;

    const Tile origA = board_[a];
    const Tile origB = board_[b];
    std::swap(board_[a], board_[b]);

    Step sw;
    sw.type = StepType::Swap;
    sw.a = a;
    sw.b = b;
    sw.after = board_;
    steps.push_back(sw);

    const bool specialInvolved = origA.special != Special::None || origB.special != Special::None;
    const bool normalMatch = !specialInvolved &&
        (matchAt(board_, rowOf(a), colOf(a)) || matchAt(board_, rowOf(b), colOf(b)) ||
         squareAt(board_, rowOf(a), colOf(a)) || squareAt(board_, rowOf(b), colOf(b)));
    if (!specialInvolved && !normalMatch) {
        std::swap(board_[a], board_[b]);
        Step back;
        back.type = StepType::SwapBack;
        back.a = a;
        back.b = b;
        back.after = board_;
        steps.push_back(back);
        return steps;
    }

    lastValid_ = true;
    int combo = 1;
    if (specialInvolved) {
        ClearPlan plan = planSpecialSwap(board_, a, b);
        applyWave(board_, plan, combo, steps);
        ++combo;
        applyGravityAndRefill(steps);
        normalCascadeLoop(-1, steps, combo);
    } else {
        normalCascadeLoop(b, steps, combo);
    }

    --movesLeft_;
    if (movesLeft_ <= 0) {
        movesLeft_ = 0;
        state_ = score_ >= target_ ? GameState::Won : GameState::Lost;
    } else {
        for (int guard = 0; guard < 20 && !hasValidMove(board_); ++guard) {
            shuffleBoard(true);
            Step sh;
            sh.type = StepType::Shuffle;
            sh.after = board_;
            steps.push_back(sh);
        }
    }
    return steps;
}

bool Engine::useShuffle(Step& out) {
    if (state_ != GameState::Playing || shufflesLeft_ <= 0) return false;
    shuffleBoard(true);
    --shufflesLeft_;
    out = Step{};
    out.type = StepType::Shuffle;
    out.after = board_;
    return true;
}

void Engine::loadForTest(const Board& b, int movesLeft, int target, int kinds,
                         int score, int star2, int star3) {
    board_ = b;
    movesLeft_ = movesLeft;
    target_ = target;
    kinds_ = std::clamp(kinds, 3, kNumKinds);
    score_ = score;
    star2_ = star2 >= 0 ? star2 : target * 3 / 2;
    star3_ = star3 >= 0 ? star3 : target * 2;
    shufflesLeft_ = kMaxManualShuffles;
    state_ = GameState::Playing;
    lastValid_ = false;
}

} // namespace game
