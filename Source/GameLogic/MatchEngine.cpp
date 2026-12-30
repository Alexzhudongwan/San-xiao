// ============================================================================
// Home Coming: Candy Master — 匹配检测引擎 实现
// ============================================================================

#include "MatchEngine.h"

#include <algorithm>
#include <unordered_set>
#include <unordered_map>

// ============================================================================
// 辅助：Position 哈希（用于 unordered_set / unordered_map）
// ============================================================================
namespace {

struct PositionHash {
    size_t operator()(const Position& p) const {
        // 棋盘最大 9×8，row∈[0,7] col∈[0,8]，安全打包进 size_t
        return (static_cast<size_t>(p.row) << 16) ^ static_cast<size_t>(p.col);
    }
};

struct PositionEqual {
    bool operator()(const Position& a, const Position& b) const {
        return a.row == b.row && a.col == b.col;
    }
};

using PositionSet = std::unordered_set<Position, PositionHash, PositionEqual>;

// ---------------------------------------------------------------------------
// 简易并查集（用于合并交叉匹配组）
// ---------------------------------------------------------------------------
class UnionFind {
public:
    explicit UnionFind(int32_t n) : m_parent(n), m_rank(n, 0) {
        for (int32_t i = 0; i < n; ++i) {
            m_parent[i] = i;
        }
    }

    int32_t find(int32_t x) {
        if (m_parent[x] != x) {
            m_parent[x] = find(m_parent[x]); // 路径压缩
        }
        return m_parent[x];
    }

    void unite(int32_t a, int32_t b) {
        int32_t ra = find(a);
        int32_t rb = find(b);
        if (ra == rb) return;
        // 按秩合并
        if (m_rank[ra] < m_rank[rb]) {
            m_parent[ra] = rb;
        } else if (m_rank[ra] > m_rank[rb]) {
            m_parent[rb] = ra;
        } else {
            m_parent[rb] = ra;
            ++m_rank[ra];
        }
    }

private:
    std::vector<int32_t> m_parent;
    std::vector<int32_t> m_rank;
};

} // anonymous namespace

// ============================================================================
// MatchGroup
// ============================================================================

int32_t MatchGroup::uniqueCellCount() const {
    PositionSet seen;
    for (const auto& p : cells) {
        seen.insert(p);
    }
    return static_cast<int32_t>(seen.size());
}

// ============================================================================
// MatchEngine — 内部辅助
// ============================================================================

bool MatchEngine::isMatchable(const GridCell& cell) {
    // ★ 硬性规则：障碍物（行李箱）不参与任何普通匹配
    // 只有特殊道具（火箭/炸弹/飞行器/彩虹球）才能通过 SpecialItemManager 摧毁障碍物
    if (cell.hasObstacle) {
        return false;
    }
    // 空格子不可匹配
    if (cell.isEmpty) {
        return false;
    }
    // 仅基础元素类型（GREEN_APPLE / BLUE_CUSHION / RED_HAT / YELLOW_BELL）
    return cell.elemType != ElementType::NONE;
}

bool MatchEngine::groupContains(const MatchGroup& group, const Position& pos) {
    for (const auto& p : group.cells) {
        if (p == pos) {
            return true;
        }
    }
    return false;
}

// ============================================================================
// MatchEngine — 单行/单列扫描
// ============================================================================

std::vector<MatchGroup> MatchEngine::scanRow(const BoardManager& board,
                                              int32_t row) const {
    std::vector<MatchGroup> groups;

    int32_t col = 0;
    while (col < BoardManager::BOARD_COLS) {
        const GridCell& cell = board.getCell(row, col);

        if (!isMatchable(cell)) {
            ++col;
            continue;
        }

        ElementType currentType = cell.elemType;
        int32_t      startCol   = col;
        ++col;

        // 向后延伸同色元素
        while (col < BoardManager::BOARD_COLS) {
            const GridCell& nextCell = board.getCell(row, col);
            if (isMatchable(nextCell) && nextCell.elemType == currentType) {
                ++col;
            } else {
                break;
            }
        }

        int32_t length = col - startCol;
        if (length >= 3) {
            MatchGroup group;
            group.elemType    = currentType;
            group.isHorizontal = true;
            group.cells.reserve(length);
            for (int32_t c = startCol; c < col; ++c) {
                group.cells.emplace_back(Position{row, c});
            }
            groups.push_back(std::move(group));
        }
    }

    return groups;
}

std::vector<MatchGroup> MatchEngine::scanCol(const BoardManager& board,
                                              int32_t col) const {
    std::vector<MatchGroup> groups;

    int32_t row = 0;
    while (row < BoardManager::BOARD_ROWS) {
        const GridCell& cell = board.getCell(row, col);

        if (!isMatchable(cell)) {
            ++row;
            continue;
        }

        ElementType currentType = cell.elemType;
        int32_t      startRow   = row;
        ++row;

        while (row < BoardManager::BOARD_ROWS) {
            const GridCell& nextCell = board.getCell(row, col);
            if (isMatchable(nextCell) && nextCell.elemType == currentType) {
                ++row;
            } else {
                break;
            }
        }

        int32_t length = row - startRow;
        if (length >= 3) {
            MatchGroup group;
            group.elemType     = currentType;
            group.isHorizontal = false;
            group.cells.reserve(length);
            for (int32_t r = startRow; r < row; ++r) {
                group.cells.emplace_back(Position{r, col});
            }
            groups.push_back(std::move(group));
        }
    }

    return groups;
}

// ============================================================================
// MatchEngine — 2×2 正方形扫描（PROPELLER 生成条件）
// ============================================================================
std::vector<MatchGroup> MatchEngine::scanSquares(const BoardManager& board) const {
    std::vector<MatchGroup> groups;

    for (int32_t row = 0; row < BoardManager::BOARD_ROWS - 1; ++row) {
        for (int32_t col = 0; col < BoardManager::BOARD_COLS - 1; ++col) {
            // 检查 2×2 四格
            const GridCell& c00 = board.getCell(row, col);
            const GridCell& c01 = board.getCell(row, col + 1);
            const GridCell& c10 = board.getCell(row + 1, col);
            const GridCell& c11 = board.getCell(row + 1, col + 1);

            if (!isMatchable(c00) || !isMatchable(c01) ||
                !isMatchable(c10) || !isMatchable(c11)) continue;

            ElementType t = c00.elemType;
            if (c01.elemType == t && c10.elemType == t && c11.elemType == t) {
                MatchGroup group;
                group.elemType = t;
                group.cells = {
                    Position{row, col}, Position{row, col + 1},
                    Position{row + 1, col}, Position{row + 1, col + 1}
                };
                groups.push_back(std::move(group));
            }
        }
    }
    return groups;
}

// ============================================================================
// MatchEngine — 合并交叉匹配组
// ============================================================================

std::vector<MatchGroup> MatchEngine::mergeIntersectingGroups(
    const std::vector<MatchGroup>& groups) const {

    const int32_t n = static_cast<int32_t>(groups.size());
    if (n == 0) {
        return {};
    }
    if (n == 1) {
        return groups;
    }

    // 构建「坐标 → 所属组索引列表」映射
    std::unordered_map<Position, std::vector<int32_t>, PositionHash, PositionEqual> posToGroups;

    for (int32_t i = 0; i < n; ++i) {
        for (const auto& p : groups[i].cells) {
            posToGroups[p].push_back(i);
        }
    }

    // 并查集：若多个组共享同一坐标，则合并
    UnionFind uf(n);
    for (const auto& entry : posToGroups) {
        const auto& groupIndices = entry.second;
        if (groupIndices.size() > 1) {
            int32_t first = groupIndices[0];
            for (size_t k = 1; k < groupIndices.size(); ++k) {
                uf.unite(first, groupIndices[k]);
            }
        }
    }

    // 按根节点汇集
    std::unordered_map<int32_t, std::vector<int32_t>> rootToGroups;
    for (int32_t i = 0; i < n; ++i) {
        rootToGroups[uf.find(i)].push_back(i);
    }

    // 构建合并后的 MatchGroup
    std::vector<MatchGroup> merged;
    merged.reserve(rootToGroups.size());

    for (const auto& entry : rootToGroups) {
        const auto& indices = entry.second;

        MatchGroup mg;
        // 所有子组类型应一致（共享坐标即同色），取第一个即可
        mg.elemType    = groups[indices[0]].elemType;
        mg.isHorizontal = groups[indices[0]].isHorizontal;

        // 收集去重坐标
        PositionSet seen;
        for (int32_t idx : indices) {
            for (const auto& p : groups[idx].cells) {
                if (seen.insert(p).second) {
                    mg.cells.push_back(p);
                }
            }
        }

        // 修正 isHorizontal：依据实际形状
        if (!mg.cells.empty()) {
            bool allSameRow = true;
            bool allSameCol = true;
            int32_t refRow = mg.cells[0].row;
            int32_t refCol = mg.cells[0].col;
            for (const auto& p : mg.cells) {
                if (p.row != refRow) allSameRow = false;
                if (p.col != refCol) allSameCol = false;
            }
            if (allSameRow) {
                mg.isHorizontal = true;
            } else if (allSameCol) {
                mg.isHorizontal = false;
            }
            // 否则保持混合标记（L/T/cross 不依赖此字段）
        }

        merged.push_back(std::move(mg));
    }

    return merged;
}

// ============================================================================
// MatchEngine — 道具类型判定
// ============================================================================

SpecialType MatchEngine::determineSpecial(const MatchGroup& mergedGroup) {
    const int32_t count = mergedGroup.uniqueCellCount();

    // 判断形状：纯横向线 / 纯纵向线 / 十字 / L·T
    bool allSameRow = true;
    bool allSameCol = true;

    if (!mergedGroup.cells.empty()) {
        int32_t refRow = mergedGroup.cells[0].row;
        int32_t refCol = mergedGroup.cells[0].col;
        for (const auto& p : mergedGroup.cells) {
            if (p.row != refRow) allSameRow = false;
            if (p.col != refCol) allSameCol = false;
        }
    }

    // ---- 纯直线 ----
    if (allSameRow || allSameCol) {
        if (count == 4) {
            // 直线4消 → 对应方向条纹火箭
            return allSameRow ? SpecialType::STRIPED_ROCKET_H
                              : SpecialType::STRIPED_ROCKET_V;
        }
        if (count >= 5) {
            // 直线5消及以上 → 彩虹万能彩球
            return SpecialType::RAINBOW_BALL;
        }
        return SpecialType::NONE;
    }

    // ---- 混合形状：L/T → BOOM ----
    if (count >= 5) {
        return SpecialType::BOOM_BOMB;
    }

    return SpecialType::NONE;
}

// ============================================================================
// MatchEngine — 几何中心（中位数）
// ============================================================================

Position MatchEngine::geometricCenter(const MatchGroup& group) {
    if (group.cells.empty()) {
        return Position{0, 0};
    }

    const int32_t n = static_cast<int32_t>(group.cells.size());

    // 收集并排序行列值
    std::vector<int32_t> rows;
    std::vector<int32_t> cols;
    rows.reserve(n);
    cols.reserve(n);
    for (const auto& p : group.cells) {
        rows.push_back(p.row);
        cols.push_back(p.col);
    }
    std::sort(rows.begin(), rows.end());
    std::sort(cols.begin(), cols.end());

    // 中位数索引：(n-1)/2 向下取整
    int32_t medianIdx = (n - 1) / 2;

    return Position{rows[medianIdx], cols[medianIdx]};
}

// ============================================================================
// MatchEngine — 全盘扫描
// ============================================================================

MatchResult MatchEngine::findMatches(const BoardManager& board) const {
    MatchResult result;

    // 1. 扫描全部行（横向匹配组）
    for (int32_t row = 0; row < BoardManager::BOARD_ROWS; ++row) {
        auto rowGroups = scanRow(board, row);
        for (auto& g : rowGroups) {
            result.groups.push_back(std::move(g));
        }
    }

    // 2. 扫描全部列（纵向匹配组）
    for (int32_t col = 0; col < BoardManager::BOARD_COLS; ++col) {
        auto colGroups = scanCol(board, col);
        for (auto& g : colGroups) {
            result.groups.push_back(std::move(g));
        }
    }

    // 2.5 扫描 2×2 正方形（生成螺旋桨飞行器）
    {
        auto squareGroups = scanSquares(board);
        for (auto& g : squareGroups) {
            // 正方形4消 → PROPELLER，中心为正方形几何中心（右下角的列-0.5）
            SpecialGen sg;
            sg.pos  = Position{g.cells[0].row, g.cells[0].col}; // 左上角
            sg.type = SpecialType::PROPELLER;
            result.specials.push_back(sg);
            result.groups.push_back(std::move(g));
        }
    }

    result.hasMatch = !result.groups.empty();
    if (!result.hasMatch) {
        return result;
    }

    // 3. 合并交叉组
    result.mergedGroups = mergeIntersectingGroups(result.groups);

    // 4. 判定每个合并组应生成的道具
    for (const auto& mg : result.mergedGroups) {
        SpecialType st = determineSpecial(mg);
        if (st != SpecialType::NONE) {
            SpecialGen sg;
            sg.pos  = geometricCenter(mg);
            sg.type = st;
            result.specials.push_back(sg);
        }
    }

    return result;
}

// ============================================================================
// MatchEngine — 交换快速验证
// ============================================================================

bool MatchEngine::validateSwap(const BoardManager& board,
                               const Position& posA,
                               const Position& posB) const {
    // 检查 posA 所在行
    {
        auto groups = scanRow(board, posA.row);
        for (const auto& g : groups) {
            if (groupContains(g, posA) || groupContains(g, posB)) {
                return true;
            }
        }
    }

    // 检查 posB 所在行（若与 posA 不同行）
    if (posA.row != posB.row) {
        auto groups = scanRow(board, posB.row);
        for (const auto& g : groups) {
            if (groupContains(g, posA) || groupContains(g, posB)) {
                return true;
            }
        }
    }

    // 检查 posA 所在列
    {
        auto groups = scanCol(board, posA.col);
        for (const auto& g : groups) {
            if (groupContains(g, posA) || groupContains(g, posB)) {
                return true;
            }
        }
    }

    // 检查 posB 所在列（若与 posA 不同列）
    if (posA.col != posB.col) {
        auto groups = scanCol(board, posB.col);
        for (const auto& g : groups) {
            if (groupContains(g, posA) || groupContains(g, posB)) {
                return true;
            }
        }
    }

    return false;
}

// ============================================================================
// MatchEngine — 单点匹配检测
// ============================================================================

bool MatchEngine::hasMatchAt(const BoardManager& board,
                              const Position& pos) const {
    // 横向：检查所在行
    {
        auto groups = scanRow(board, pos.row);
        for (const auto& g : groups) {
            if (groupContains(g, pos)) {
                return true;
            }
        }
    }

    // 纵向：检查所在列
    {
        auto groups = scanCol(board, pos.col);
        for (const auto& g : groups) {
            if (groupContains(g, pos)) {
                return true;
            }
        }
    }

    return false;
}
