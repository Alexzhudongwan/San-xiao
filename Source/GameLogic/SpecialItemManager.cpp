// ============================================================================
// Home Coming: Candy Master — 道具管理器 实现
// ============================================================================

#include "SpecialItemManager.h"

#include <algorithm>

// ============================================================================
// 内部辅助 — 单格清除
// ============================================================================

bool SpecialItemManager::clearSingleCell(BoardManager& board,
                                          const Position& pos,
                                          SpecialActivation& result) const {
    if (!board.isValid(pos)) {
        return false;
    }

    const GridCell& cell = board.getCell(pos);

    // 已是空格，无需处理
    if (cell.isEmpty && !cell.hasObstacle) {
        return false;
    }

    // 摧毁行李箱
    if (cell.hasObstacle) {
        board.destroyObstacleAt(pos);
        result.destroyedSuitcases.push_back(pos);
        result.affectedCells.push_back(pos);
        return true;
    }

    // ★ 链式激活：若该格有特殊道具，触发其效果而非简单清除
    //    用静态递归深度计数器防止 A激活→B激活→A激活 的无限递归
    if (cell.specialType != SpecialType::NONE) {
        static int32_t s_chainDepth = 0;
        if (s_chainDepth >= 8) {
            // 递归深度超限，降级为普通清除
            board.clearCellAt(pos);
            result.affectedCells.push_back(pos);
            return true;
        }
        ++s_chainDepth;
        SpecialActivation sub = activateSingle(board, pos, cell.specialType);
        --s_chainDepth;
        for (const auto& p : sub.affectedCells)
            result.affectedCells.push_back(p);
        for (const auto& p : sub.destroyedSuitcases)
            result.destroyedSuitcases.push_back(p);
        return !sub.affectedCells.empty();
    }

    // 清除普通元素
    board.clearCellAt(pos);
    result.affectedCells.push_back(pos);
    return true;
}

// ============================================================================
// 内部辅助 — 矩形区域清除
// ============================================================================

void SpecialItemManager::clearRect(BoardManager& board,
                                    int32_t rowMin, int32_t rowMax,
                                    int32_t colMin, int32_t colMax,
                                    SpecialActivation& result) const {
    // 裁剪到棋盘边界
    int32_t r0 = std::max<int32_t>(0, rowMin);
    int32_t r1 = std::min<int32_t>(BoardManager::BOARD_ROWS - 1, rowMax);
    int32_t c0 = std::max<int32_t>(0, colMin);
    int32_t c1 = std::min<int32_t>(BoardManager::BOARD_COLS - 1, colMax);

    for (int32_t r = r0; r <= r1; ++r) {
        for (int32_t c = c0; c <= c1; ++c) {
            clearSingleCell(board, Position{r, c}, result);
        }
    }
}

// ============================================================================
// 内部辅助 — 清除整行/整列
// ============================================================================

void SpecialItemManager::clearRow(BoardManager& board, int32_t row,
                                   SpecialActivation& result) const {
    for (int32_t col = 0; col < BoardManager::BOARD_COLS; ++col) {
        clearSingleCell(board, Position{row, col}, result);
    }
}

void SpecialItemManager::clearCol(BoardManager& board, int32_t col,
                                   SpecialActivation& result) const {
    for (int32_t row = 0; row < BoardManager::BOARD_ROWS; ++row) {
        clearSingleCell(board, Position{row, col}, result);
    }
}

// ============================================================================
// 内部辅助 — 曼哈顿距离最近行李箱
// ============================================================================

Position SpecialItemManager::findNearestSuitcase(
    const BoardManager& board,
    const Position& origin) const {

    // ★ 第一优先级：同列且路径未被障碍物阻断的行李箱
    // 向上搜索（row 递减）
    for (int32_t row = origin.row - 1; row >= 0; --row) {
        const GridCell& cell = board.getCell(row, origin.col);
        if (cell.hasObstacle) {
            return Position{row, origin.col}; // 直接命中，路径清空
        }
        // 非空格且非障碍物 = 有元素挡路，停止向上搜索
        if (!cell.isEmpty) break;
    }
    // 向下搜索（row 递增）
    for (int32_t row = origin.row + 1; row < BoardManager::BOARD_ROWS; ++row) {
        const GridCell& cell = board.getCell(row, origin.col);
        if (cell.hasObstacle) {
            // 检查路径上是否有障碍物阻断
            bool blocked = false;
            for (int32_t r = origin.row + 1; r < row; ++r) {
                if (board.getCell(r, origin.col).hasObstacle) {
                    blocked = true;
                    break;
                }
            }
            if (!blocked) return Position{row, origin.col};
        }
        if (!cell.isEmpty) break; // 有元素挡路
    }

    // ★ 第二优先级：曼哈顿距离最近的行李箱
    int32_t bestDist   = INT32_MAX;
    Position bestPos   = {-1, -1};

    for (int32_t row = 0; row < BoardManager::BOARD_ROWS; ++row) {
        for (int32_t col = 0; col < BoardManager::BOARD_COLS; ++col) {
            const GridCell& cell = board.getCell(row, col);
            if (!cell.hasObstacle) continue;
            int32_t dr = (row > origin.row) ? (row - origin.row)
                                             : (origin.row - row);
            int32_t dc = (col > origin.col) ? (col - origin.col)
                                             : (origin.col - col);
            int32_t dist = dr + dc;
            if (dist < bestDist) {
                bestDist = dist;
                bestPos  = Position{row, col};
            }
        }
    }

    return bestPos;
}

// ============================================================================
// ★ 统一入口：activateRocket(row, col) — 自动检测 H/V
// ============================================================================

SpecialActivation SpecialItemManager::activateRocket(
    BoardManager& board, int32_t row, int32_t col) const {

    Position pos{row, col};
    if (!board.isValid(pos)) return SpecialActivation{};

    const GridCell& cell = board.getCell(pos);
    if (cell.specialType == SpecialType::STRIPED_ROCKET_H) {
        return activateStripedRocketH(board, pos);
    }
    if (cell.specialType == SpecialType::STRIPED_ROCKET_V) {
        return activateStripedRocketV(board, pos);
    }

    // 该格没有火箭道具 → 无效激活
    return SpecialActivation{};
}

// ============================================================================
// ★ 统一入口：activateBomb(row, col) — 3×3 爆炸（自动边界裁剪）
// ============================================================================

SpecialActivation SpecialItemManager::activateBomb(
    BoardManager& board, int32_t row, int32_t col) const {

    return activateBoomBomb(board, Position{row, col});
}

// ============================================================================
// 单个道具激活 — 横向条纹火箭
// ============================================================================

SpecialActivation SpecialItemManager::activateStripedRocketH(
    BoardManager& board,
    const Position& pos) const {

    SpecialActivation result;
    result.activationType = SpecialType::STRIPED_ROCKET_H;
    result.originPos = pos;
    if (!board.isValid(pos)) {
        return result;
    }

    clearRow(board, pos.row, result);
    result.hasAnyEffect = !result.affectedCells.empty();
    return result;
}

// ============================================================================
// 单个道具激活 — 纵向条纹火箭
// ============================================================================

SpecialActivation SpecialItemManager::activateStripedRocketV(
    BoardManager& board,
    const Position& pos) const {

    SpecialActivation result;
    result.activationType = SpecialType::STRIPED_ROCKET_V;
    result.originPos = pos;
    if (!board.isValid(pos)) {
        return result;
    }

    clearCol(board, pos.col, result);
    result.hasAnyEffect = !result.affectedCells.empty();
    return result;
}

// ============================================================================
// 单个道具激活 — BOOM 炸弹（3×3）
// ============================================================================

SpecialActivation SpecialItemManager::activateBoomBomb(
    BoardManager& board,
    const Position& pos) const {

    SpecialActivation result;
    result.activationType = SpecialType::BOOM_BOMB;
    result.originPos = pos;
    if (!board.isValid(pos)) {
        return result;
    }

    // 5×5 范围爆炸（row±2, col±2）
    clearRect(board,
              pos.row - 2, pos.row + 2,
              pos.col - 2, pos.col + 2,
              result);
    result.hasAnyEffect = !result.affectedCells.empty();
    return result;
}

// ============================================================================
// 螺旋桨目标查找（不清除，供飞行前定位）
// ============================================================================
Position SpecialItemManager::findPropellerTarget(
    const BoardManager& board, const Position& origin) const {

    // 优先找最近行李箱
    Position target = findNearestSuitcase(board, origin);
    if (target.row >= 0) return target;

    // 无行李箱：找最近同色元素
    const GridCell& pc = board.getCell(origin);
    ElementType color = pc.elemType;
    int32_t bestDist = INT32_MAX;
    for (int32_t r = 0; r < BoardManager::BOARD_ROWS; ++r) {
        for (int32_t c = 0; c < BoardManager::BOARD_COLS; ++c) {
            const GridCell& cell = board.getCell(r, c);
            if (cell.isEmpty || cell.hasObstacle) continue;
            if (cell.specialType != SpecialType::NONE) continue;
            if (cell.elemType != color) continue;
            int32_t dr = (r > origin.row) ? (r - origin.row) : (origin.row - r);
            int32_t dc = (c > origin.col) ? (c - origin.col) : (origin.col - c);
            if (dr + dc < bestDist) {
                bestDist = dr + dc;
                target = Position{r, c};
            }
        }
    }
    return target;
}

// ============================================================================
// 单个道具激活 — 螺旋桨飞行器
// ============================================================================

SpecialActivation SpecialItemManager::activatePropeller(
    BoardManager& board,
    const Position& pos) const {

    SpecialActivation result;
    result.activationType = SpecialType::PROPELLER;
    result.originPos = pos;
    if (!board.isValid(pos)) {
        return result;
    }

    // 1. 获取飞行器的元素颜色
    const GridCell& propellerCell = board.getCell(pos);
    ElementType propellerColor = propellerCell.elemType;

    // 2. 查找最近行李箱
    Position target = findNearestSuitcase(board, pos);
    if (target.row >= 0) {
        // 摧毁目标行李箱
        clearSingleCell(board, target, result);

        // 摧毁相邻4格中同色元素
        static constexpr int32_t ADJ_DR[4] = {-1, 1,  0, 0};
        static constexpr int32_t ADJ_DC[4] = { 0, 0, -1, 1};
        for (int32_t i = 0; i < 4; ++i) {
            Position adj{target.row + ADJ_DR[i], target.col + ADJ_DC[i]};
            if (!board.isValid(adj)) continue;
            const GridCell& adjCell = board.getCell(adj);
            if (adjCell.isEmpty || adjCell.hasObstacle) continue;
            if (adjCell.elemType == propellerColor) {
                clearSingleCell(board, adj, result);
            }
        }
    } else {
        // ★ 无行李箱时：选择曼哈顿距离最近的同色可消除元素
        int32_t bestDist = INT32_MAX;
        Position bestElem{-1, -1};
        for (int32_t r = 0; r < BoardManager::BOARD_ROWS; ++r) {
            for (int32_t c = 0; c < BoardManager::BOARD_COLS; ++c) {
                const GridCell& cell = board.getCell(r, c);
                if (cell.isEmpty || cell.hasObstacle) continue;
                if (cell.specialType != SpecialType::NONE) continue;
                if (cell.elemType != propellerColor) continue;
                int32_t dr = (r > pos.row) ? (r - pos.row) : (pos.row - r);
                int32_t dc = (c > pos.col) ? (c - pos.col) : (pos.col - c);
                int32_t dist = dr + dc;
                if (dist < bestDist) {
                    bestDist = dist;
                    bestElem = Position{r, c};
                }
            }
        }
        if (bestElem.row >= 0) {
            target = bestElem;
            clearSingleCell(board, target, result);
        }
    }

    // 3. 飞行器自身也被消耗
    clearSingleCell(board, pos, result);

    result.hasAnyEffect = !result.affectedCells.empty();
    return result;
}

// ============================================================================
// 单个道具激活 — 彩虹万能彩球
// ============================================================================

SpecialActivation SpecialItemManager::activateRainbowBall(
    BoardManager& board,
    const Position& pos,
    ElementType /*targetType*/) const {

    SpecialActivation result;
    result.activationType = SpecialType::RAINBOW_BALL;
    result.originPos = pos;

    // ★ 全屏清除：清除棋盘上所有普通元素（不区分颜色）
    for (int32_t row = 0; row < BoardManager::BOARD_ROWS; ++row) {
        for (int32_t col = 0; col < BoardManager::BOARD_COLS; ++col) {
            const GridCell& cell = board.getCell(row, col);
            if (cell.isEmpty || cell.hasObstacle) continue;
            // 清除所有普通元素和道具
            clearSingleCell(board, Position{row, col}, result);
        }
    }

    result.hasAnyEffect = !result.affectedCells.empty();
    return result;
}

// ============================================================================
// 道具联动 — 火箭 + 火箭
// ============================================================================

SpecialActivation SpecialItemManager::activateComboRocketRocket(
    BoardManager& board,
    const Position& posA,
    const Position& posB) const {

    SpecialActivation result;
    result.activationType = SpecialType::STRIPED_ROCKET_H; // 光束动画
    result.originPos = Position{(posA.row + posB.row) / 2, (posA.col + posB.col) / 2};

    const GridCell& cellA = board.getCell(posA);
    const GridCell& cellB = board.getCell(posB);

    bool aIsH = (cellA.specialType == SpecialType::STRIPED_ROCKET_H);
    bool bIsH = (cellB.specialType == SpecialType::STRIPED_ROCKET_H);

    // 清除两个火箭所在行/列
    if (aIsH) {
        clearRow(board, posA.row, result);
    } else {
        clearCol(board, posA.col, result);
    }

    if (bIsH) {
        clearRow(board, posB.row, result);
    } else {
        clearCol(board, posB.col, result);
    }

    result.hasAnyEffect = !result.affectedCells.empty();
    return result;
}

// ============================================================================
// 道具联动 — 火箭 + 炸弹
// 火箭清除其所在行/列 + 炸弹5×5爆炸，效果叠加
// ============================================================================

SpecialActivation SpecialItemManager::activateComboRocketBomb(
    BoardManager& board,
    const Position& rocketPos,
    const Position& bombPos) const {

    SpecialActivation result;
    result.activationType = SpecialType::BOOM_BOMB; // 爆炸+光束联合动画
    result.originPos = Position{(rocketPos.row + bombPos.row) / 2,
                                (rocketPos.col + bombPos.col) / 2};

    // 火箭：清除所在行/列
    const GridCell& rocketCell = board.getCell(rocketPos);
    if (rocketCell.specialType == SpecialType::STRIPED_ROCKET_H) {
        clearRow(board, rocketPos.row, result);
    } else {
        clearCol(board, rocketPos.col, result);
    }

    // 炸弹：5×5 爆炸
    clearRect(board,
              bombPos.row - 2, bombPos.row + 2,
              bombPos.col - 2, bombPos.col + 2,
              result);

    result.hasAnyEffect = !result.affectedCells.empty();
    return result;
}

// ============================================================================
// 道具联动 — 炸弹 + 炸弹（5×5 范围）
// ============================================================================

SpecialActivation SpecialItemManager::activateComboBombBomb(
    BoardManager& board,
    const Position& posA,
    const Position& posB) const {

    SpecialActivation result;
    result.activationType = SpecialType::BOOM_BOMB; // 爆炸动画（7×7）
    result.originPos = Position{(posA.row + posB.row) / 2, (posA.col + posB.col) / 2};

    // BOOM+BOOM 联动：7×7 范围（row±3, col±3）
    int32_t centerRow = (posA.row + posB.row) / 2;
    int32_t centerCol = (posA.col + posB.col) / 2;

    clearRect(board,
              centerRow - 3, centerRow + 3,
              centerCol - 3, centerCol + 3,
              result);

    result.hasAnyEffect = !result.affectedCells.empty();
    return result;
}

// ============================================================================
// 道具联动 — 彩虹球 + 道具
// 全屏 targetType 元素 → 转化为 specialType → 批量引爆
// ============================================================================

SpecialActivation SpecialItemManager::activateComboRainbowSpecial(
    BoardManager& board,
    const Position& rainbowPos,
    const Position& specialPos,
    ElementType targetType) const {

    SpecialActivation result;
    result.activationType = SpecialType::RAINBOW_BALL;
    result.originPos = rainbowPos;

    if (targetType == ElementType::NONE) {
        return result;
    }

    const GridCell& specialCell = board.getCell(specialPos);
    SpecialType comboType = specialCell.specialType;
    if (comboType == SpecialType::NONE) {
        return result;
    }

    // 1. 收集全屏 targetType 元素的位置
    std::vector<Position> targets;
    for (int32_t row = 0; row < BoardManager::BOARD_ROWS; ++row) {
        for (int32_t col = 0; col < BoardManager::BOARD_COLS; ++col) {
            const GridCell& cell = board.getCell(row, col);
            if (cell.isEmpty || cell.hasObstacle) {
                continue;
            }
            if (cell.elemType == targetType) {
                targets.emplace_back(Position{row, col});
            }
        }
    }

    // 2. 将每个目标元素转化为对应道具
    for (const auto& tgt : targets) {
        GridCell converted;
        converted.isEmpty     = false;
        converted.hasObstacle = false;
        converted.elemType    = targetType;
        converted.specialType = comboType;
        board.setCell(tgt, converted);
    }

    // 3. 逐个引爆（注意：后续引爆可能清除前序引爆转化后的格子）
    for (const auto& tgt : targets) {
        SpecialActivation sub = activateSingle(board, tgt, comboType);
        // 合并受影响格子
        for (const auto& p : sub.affectedCells) {
            result.affectedCells.push_back(p);
        }
        for (const auto& p : sub.destroyedSuitcases) {
            result.destroyedSuitcases.push_back(p);
        }
    }

    result.hasAnyEffect = !result.affectedCells.empty();
    return result;
}

// ============================================================================
// 内部辅助 — 按类型单发激活（用于 Rainbow+Special 批量引爆）
// ============================================================================

SpecialActivation SpecialItemManager::activateSingle(
    BoardManager& board,
    const Position& pos,
    SpecialType specialType) const {

    switch (specialType) {
    case SpecialType::STRIPED_ROCKET_H:
        return activateStripedRocketH(board, pos);
    case SpecialType::STRIPED_ROCKET_V:
        return activateStripedRocketV(board, pos);
    case SpecialType::BOOM_BOMB:
        return activateBoomBomb(board, pos);
    case SpecialType::PROPELLER:
        return activatePropeller(board, pos);
    case SpecialType::RAINBOW_BALL:
        // 嵌套彩虹球取全屏最多元素类型
        {
            // 简易统计：取第一个遇到的非NONE元素类型
            ElementType fallback = ElementType::GREEN_APPLE;
            for (int32_t r = 0; r < BoardManager::BOARD_ROWS; ++r) {
                for (int32_t c = 0; c < BoardManager::BOARD_COLS; ++c) {
                    const GridCell& cell = board.getCell(r, c);
                    if (!cell.isEmpty && !cell.hasObstacle
                        && cell.elemType != ElementType::NONE) {
                        fallback = cell.elemType;
                        break;
                    }
                }
            }
            return activateRainbowBall(board, pos, fallback);
        }
    default:
        return SpecialActivation{};
    }
}
