// ============================================================================
// Home Coming: Candy Master — 棋盘管理器 实现
// ============================================================================

#include "BoardManager.h"

#include <iostream>
#include <sstream>

// ---------------------------------------------------------------------------
// GridCell 成员
// ---------------------------------------------------------------------------

void GridCell::reset() {
    elemType    = ElementType::NONE;
    specialType = SpecialType::NONE;
    hasObstacle = false;
    isEmpty     = true;
}

// ---------------------------------------------------------------------------
// Position 成员
// ---------------------------------------------------------------------------

bool Position::operator==(const Position& other) const {
    return row == other.row && col == other.col;
}

bool Position::operator!=(const Position& other) const {
    return !(*this == other);
}

// ---------------------------------------------------------------------------
// BoardManager 静态哨兵
// ---------------------------------------------------------------------------
GridCell BoardManager::s_sentinelCell{};

// ---------------------------------------------------------------------------
// 布局定义
// ---------------------------------------------------------------------------

// 附录10.4 固定初始棋盘布局
// G=GreenApple  B=BlueCushion  R=RedHat  Y=YellowBell  X=Suitcase(obstacle)
//
//  R1:  G B R R Y G Y B R     (row 0)
//  R2:  G Y R Y B Y Y R B     (row 1)
//  R3:  R B Y G R G G Y G     (row 2)
//  R4:  B G G B G B Y R Y     (row 3)
//  R5:  X X X G Y G X X X     (row 4)
//  R6:  X X X X X X X X X     (row 5)
//  R7:  X X X X X X X X X     (row 6)
//  R8:  X X X X X X X X X     (row 7)
//
// 行李箱总数：6 + 3×9 = 33 ✓

static constexpr const char* FIXED_LAYOUT[BoardManager::BOARD_ROWS] = {
    "GBRRYGYBR",   // row 0
    "GYRYBYYRB",   // row 1
    "RBYGRGGYG",   // row 2
    "BGGBGBYRY",   // row 3
    "XXXGYGXXX",   // row 4
    "XXXXXXXXX",   // row 5
    "XXXXXXXXX",   // row 6
    "XXXXXXXXX",   // row 7
};

// ---------------------------------------------------------------------------
// 字符 ↔ GridCell 映射
// ---------------------------------------------------------------------------

GridCell BoardManager::charToCell(char ch) {
    GridCell cell;
    cell.isEmpty = false;

    switch (ch) {
    case 'G':
        cell.elemType = ElementType::GREEN_APPLE;
        break;
    case 'B':
        cell.elemType = ElementType::BLUE_CUSHION;
        break;
    case 'R':
        cell.elemType = ElementType::RED_HAT;
        break;
    case 'Y':
        cell.elemType = ElementType::YELLOW_BELL;
        break;
    case 'X':
        // 行李箱：障碍物，占位但不可移动
        cell.elemType    = ElementType::NONE;
        cell.specialType = SpecialType::NONE;
        cell.hasObstacle = true;
        cell.isEmpty     = true;
        break;
    default:
        cell.elemType = ElementType::NONE;
        cell.isEmpty  = true;
        break;
    }
    return cell;
}

char BoardManager::cellToChar(const GridCell& cell) {
    // 障碍物优先
    if (cell.hasObstacle) {
        return 'X';
    }
    if (cell.isEmpty) {
        return '.';
    }
    switch (cell.elemType) {
    case ElementType::GREEN_APPLE:  return 'G';
    case ElementType::BLUE_CUSHION: return 'B';
    case ElementType::RED_HAT:      return 'R';
    case ElementType::YELLOW_BELL:  return 'Y';
    default:                         return '?';
    }
}

// ---------------------------------------------------------------------------
// 初始化
// ---------------------------------------------------------------------------

void BoardManager::initFixedLayout() {
    for (int32_t row = 0; row < BOARD_ROWS; ++row) {
        const char* line = FIXED_LAYOUT[row];
        for (int32_t col = 0; col < BOARD_COLS; ++col) {
            m_board[row][col] = charToCell(line[col]);
        }
    }
}

void BoardManager::clear() {
    for (auto& row : m_board) {
        for (auto& cell : row) {
            cell.reset();
        }
    }
}

// ---------------------------------------------------------------------------
// 查询
// ---------------------------------------------------------------------------

const GridCell& BoardManager::getCell(const Position& pos) const {
    return getCell(pos.row, pos.col);
}

const GridCell& BoardManager::getCell(int32_t row, int32_t col) const {
    if (!isValid(row, col)) {
        return s_sentinelCell;
    }
    return m_board[row][col];
}

void BoardManager::setCell(const Position& pos, const GridCell& cell) {
    setCell(pos.row, pos.col, cell);
}

void BoardManager::setCell(int32_t row, int32_t col, const GridCell& cell) {
    if (isValid(row, col)) {
        m_board[row][col] = cell;
    }
}

bool BoardManager::isValid(const Position& pos) const {
    return isValid(pos.row, pos.col);
}

bool BoardManager::isValid(int32_t row, int32_t col) const {
    return row >= 0 && row < BOARD_ROWS && col >= 0 && col < BOARD_COLS;
}

bool BoardManager::isAdjacent(const Position& a, const Position& b) const {
    if (!isValid(a) || !isValid(b)) {
        return false;
    }
    int32_t dr = (a.row > b.row) ? (a.row - b.row) : (b.row - a.row);
    int32_t dc = (a.col > b.col) ? (a.col - b.col) : (b.col - a.col);
    // 四连通相邻：曼哈顿距离 == 1
    return (dr + dc) == 1;
}

int32_t BoardManager::getRemainingSuitcaseCount() const {
    int32_t count = 0;
    for (const auto& row : m_board) {
        for (const auto& cell : row) {
            if (cell.hasObstacle) {
                ++count;
            }
        }
    }
    return count;
}

// ---------------------------------------------------------------------------
// 操作
// ---------------------------------------------------------------------------

void BoardManager::swapCells(const Position& a, const Position& b) {
    if (!isValid(a) || !isValid(b)) {
        return;
    }
    std::swap(m_board[a.row][a.col], m_board[b.row][b.col]);
}

void BoardManager::clearCellAt(const Position& pos) {
    if (isValid(pos)) {
        m_board[pos.row][pos.col].reset();
    }
}

void BoardManager::destroyObstacleAt(const Position& pos) {
    if (isValid(pos) && m_board[pos.row][pos.col].hasObstacle) {
        m_board[pos.row][pos.col].hasObstacle = false;
        m_board[pos.row][pos.col].isEmpty     = true;
    }
}

// ---------------------------------------------------------------------------
// 调试
// ---------------------------------------------------------------------------

void BoardManager::dumpBoard() const {
    std::cout << boardToString() << std::endl;
}

std::string BoardManager::boardToString() const {
    std::ostringstream oss;

    // 列标头
    oss << "  ";
    for (int32_t col = 0; col < BOARD_COLS; ++col) {
        oss << col << ' ';
    }
    oss << '\n';

    for (int32_t row = 0; row < BOARD_ROWS; ++row) {
        oss << row << ' ';
        for (int32_t col = 0; col < BOARD_COLS; ++col) {
            oss << cellToChar(m_board[row][col]) << ' ';
        }
        oss << '\n';
    }

    // 底栏统计
    oss << "---\n";
    oss << "Suitcases remaining: " << getRemainingSuitcaseCount() << " / 33\n";

    return oss.str();
}
