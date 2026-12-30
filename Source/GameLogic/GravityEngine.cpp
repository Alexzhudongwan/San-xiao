// ============================================================================
// Home Coming: Candy Master — 重力引擎 实现
// ============================================================================

#include "GravityEngine.h"

#include <algorithm>
#include <random>

// ============================================================================
// 构造 / 种子
// ============================================================================

GravityEngine::GravityEngine() {
    std::random_device rd;
    // random_device 在某些平台可能为确定性实现，叠加时间戳增强熵
    m_rng.seed(rd() ^ 0x9E3779B9u);
}

GravityEngine::GravityEngine(uint32_t s) {
    m_rng.seed(s);
}

void GravityEngine::seed(uint32_t s) {
    m_rng.seed(s);
}

ElementType GravityEngine::generateRandomElement() {
    std::uniform_int_distribution<int32_t> dist(0, ELEMENT_COUNT - 1);
    return ELEMENT_TABLE[dist(m_rng)];
}

// ============================================================================
// 单列重力下落
// ============================================================================

void GravityEngine::applyGravityToColumn(
    BoardManager& board,
    int32_t col,
    std::vector<FallAction>& fallActions) {

    // 从底部向上扫描，将元素"沉"到最低可用位置
    int32_t writeRow = BoardManager::BOARD_ROWS - 1;

    for (int32_t readRow = BoardManager::BOARD_ROWS - 1; readRow >= 0; --readRow) {
        const GridCell& cell = board.getCell(readRow, col);

        // 障碍物阻断下落通道，后续元素只能落至障碍物上方
        if (cell.hasObstacle) {
            writeRow = readRow - 1;
            continue;
        }

        // 空格子：writeRow 不动（保持为最低可用槽位）
        if (cell.isEmpty) {
            continue;
        }

        // 有元素的格子：可能下落
        if (readRow != writeRow) {
            // 记录下落动作
            FallAction fa;
            fa.src          = Position{readRow, col};
            fa.dst          = Position{writeRow, col};
            fa.elemType     = cell.elemType;
            fa.specialType  = cell.specialType;
            fa.fallDistance = writeRow - readRow; // > 0
            fallActions.push_back(fa);

            // 移动元素到目标位置
            GridCell movedCell;
            movedCell.isEmpty     = false;
            movedCell.hasObstacle = false;
            movedCell.elemType    = cell.elemType;
            movedCell.specialType = cell.specialType;
            board.setCell(writeRow, col, movedCell);

            // 清空源位置
            GridCell emptyCell;
            emptyCell.reset();
            board.setCell(readRow, col, emptyCell);
        }
        // 否则元素已在原位（readRow == writeRow），无需移动

        --writeRow;
    }
}

// ============================================================================
// 单列顶部填充
// ============================================================================

void GravityEngine::fillColumnFromTop(
    BoardManager& board,
    int32_t col,
    std::vector<FillAction>& fillActions) {

    // 统计本列需填充的空格数（仅计算无障碍物阻拦的可达空格）
    int32_t emptyCount = 0;
    for (int32_t row = 0; row < BoardManager::BOARD_ROWS; ++row) {
        const GridCell& cell = board.getCell(row, col);
        if (cell.hasObstacle) {
            break; // 障碍物阻断，其下方不可达
        }
        if (cell.isEmpty) {
            ++emptyCount;
        }
    }

    if (emptyCount == 0) {
        return;
    }

    // 自上而下填充，偏移量自底向上递增（形成顶→底依次落下的动画序列）
    // 最底部的空格 offset=1，往上依次 +1
    int32_t offsetCounter = emptyCount;

    for (int32_t row = 0; row < BoardManager::BOARD_ROWS; ++row) {
        const GridCell& cell = board.getCell(row, col);
        if (cell.hasObstacle) {
            break;
        }
        if (!cell.isEmpty) {
            continue;
        }

        // 轻度拦截：最多重试3次，只检查左侧2格和上方2格
        ElementType newElem = generateRandomElement();
        for (int32_t attempt = 0; attempt < 3; ++attempt) {
            bool bad = false;
            if (col >= 2) {
                const auto& c1 = board.getCell(row, col - 1);
                const auto& c2 = board.getCell(row, col - 2);
                if (!c1.isEmpty && !c1.hasObstacle && !c2.isEmpty && !c2.hasObstacle
                    && c1.elemType == newElem && c2.elemType == newElem) bad = true;
            }
            if (row >= 2 && !bad) {
                const auto& c1 = board.getCell(row - 1, col);
                const auto& c2 = board.getCell(row - 2, col);
                if (!c1.isEmpty && !c1.hasObstacle && !c2.isEmpty && !c2.hasObstacle
                    && c1.elemType == newElem && c2.elemType == newElem) bad = true;
            }
            if (!bad) break;
            newElem = generateRandomElement();
        }

        FillAction fa;
        fa.target   = Position{row, col};
        fa.elemType = newElem;
        fa.offset   = offsetCounter; // 起始在棋盘上方 offsetCounter 格
        fillActions.push_back(fa);

        GridCell filledCell;
        filledCell.isEmpty     = false;
        filledCell.hasObstacle = false;
        filledCell.elemType    = newElem;
        filledCell.specialType = SpecialType::NONE;
        board.setCell(row, col, filledCell);

        --offsetCounter;
    }
}

// ============================================================================
// 主入口：全盘重力 + 填充
// ============================================================================

GravityResult GravityEngine::execute(BoardManager& board) {
    GravityResult result;

    std::vector<FallAction> fallActions;
    std::vector<FillAction> fillActions;

    // 逐列处理
    for (int32_t col = 0; col < BoardManager::BOARD_COLS; ++col) {
        applyGravityToColumn(board, col, fallActions);
        fillColumnFromTop(board, col, fillActions);
    }

    result.fallActions  = std::move(fallActions);
    result.fillActions  = std::move(fillActions);
    result.boardChanged = !result.fallActions.empty() || !result.fillActions.empty();

    return result;
}
