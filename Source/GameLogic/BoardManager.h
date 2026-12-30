// ============================================================================
// Home Coming: Candy Master — 棋盘管理器
// 职责：棋盘状态存储、初始化、查询、交换、调试输出
// 逻辑层零引擎依赖
// ============================================================================

#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "ElementTypes.h"

// ============================================================================
// GridCell — 单格状态（POD，支持memset清零初始化）
// ============================================================================
struct GridCell {
    ElementType elemType    = ElementType::NONE;   // 基础元素
    SpecialType specialType = SpecialType::NONE;   // 特殊道具
    bool        hasObstacle = false;               // 是否存在障碍物（行李箱）
    bool        isEmpty     = true;                // 格子是否为空

    // 重置为初始空状态
    void reset();
};

// ============================================================================
// Position — 棋盘坐标（row行 / col列），左上角为原点(0,0)
// ============================================================================
struct Position {
    int32_t row = 0;
    int32_t col = 0;

    bool operator==(const Position& other) const;
    bool operator!=(const Position& other) const;
};

// ============================================================================
// BoardManager — 9列×8行棋盘管理器
// ============================================================================
class BoardManager {
public:
    static constexpr int32_t BOARD_COLS = 9;
    static constexpr int32_t BOARD_ROWS = 8;

    BoardManager() = default;

    // ------------------------------------------------------------------
    // 初始化
    // ------------------------------------------------------------------

    // 加载固定初始布局（附录10.4），初始状态不存在可消除匹配
    void initFixedLayout();

    // 清空棋盘（全部格子重置为NONE/空）
    void clear();

    // ------------------------------------------------------------------
    // 查询
    // ------------------------------------------------------------------

    // 获取指定坐标的格子只读引用；坐标非法时返回哨兵空单元格
    const GridCell& getCell(const Position& pos) const;
    const GridCell& getCell(int32_t row, int32_t col) const;

    // 设置格子
    void setCell(const Position& pos, const GridCell& cell);
    void setCell(int32_t row, int32_t col, const GridCell& cell);

    // 坐标合法性校验
    bool isValid(const Position& pos) const;
    bool isValid(int32_t row, int32_t col) const;

    // 判断两格是否相邻（四连通，非对角）
    bool isAdjacent(const Position& a, const Position& b) const;

    // 当前棋盘剩余行李箱数量
    int32_t getRemainingSuitcaseCount() const;

    // ------------------------------------------------------------------
    // 操作
    // ------------------------------------------------------------------

    // 交换两个格子的全部内容；调用前应校验坐标合法且相邻
    void swapCells(const Position& a, const Position& b);

    // 清空指定格子（重置为空状态）
    void clearCellAt(const Position& pos);

    // 摧毁障碍物（行李箱）：hasObstacle→false, isEmpty→true
    // 用于道具/特效摧毁行李箱时调用
    void destroyObstacleAt(const Position& pos);

    // ------------------------------------------------------------------
    // 调试
    // ------------------------------------------------------------------

    // 打印当前棋盘状态到stdout（8行×9列字符网格）
    void dumpBoard() const;

    // 返回棋盘状态的字符串表示（供上层使用）
    std::string boardToString() const;

private:
    // 哨兵——用于坐标非法时返回的空引用
    static GridCell s_sentinelCell;

    // 棋盘存储：board[row][col]，左上角board[0][0]
    std::array<std::array<GridCell, BOARD_COLS>, BOARD_ROWS> m_board{};

    // 将元素字符映射为GridCell
    static GridCell charToCell(char ch);
    static char   cellToChar(const GridCell& cell);
};
