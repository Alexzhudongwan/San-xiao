// ============================================================================
// Home Coming: Candy Master — 道具管理器
// 职责：单个道具激活、道具联动组合、受影响格子收集
// 逻辑层零引擎依赖
// ============================================================================

#pragma once

#include <cstdint>
#include <vector>

#include "BoardManager.h"
#include "ElementTypes.h"

// ============================================================================
// SpecialActivation — 一次道具/联动激活的结果
// ============================================================================
struct SpecialActivation {
    std::vector<Position> affectedCells;      // 所有受影响的格子（被清除的元素/障碍物）
    std::vector<Position> destroyedSuitcases; // 被摧毁的行李箱位置（affectedCells 的子集）
    bool                  hasAnyEffect;       // 是否至少清除了一个格子
    SpecialType           activationType;     // ★ 激活的道具类型（供渲染层分发动画）
    Position              originPos;          // ★ 激活起始位置（火箭/飞行器的起点）

    SpecialActivation() : hasAnyEffect(false),
                          activationType(SpecialType::NONE),
                          originPos{-1, -1} {}
};

// ============================================================================
// SpecialItemManager — 道具激活引擎（无状态，纯函数）
// ============================================================================
class SpecialItemManager {
public:
    SpecialItemManager() = default;

    // ==================================================================
    // 单个道具激活
    // ==================================================================

    // ★ 统一入口：根据格子上的 specialType 自动选择 H/V 方向
    SpecialActivation activateRocket(BoardManager& board,
                                     int32_t row, int32_t col) const;

    // ★ 统一入口：3×3 范围爆炸（自动裁剪边界）
    SpecialActivation activateBomb(BoardManager& board,
                                    int32_t row, int32_t col) const;

    // 横向条纹火箭：清除整行9格（含行李箱）
    SpecialActivation activateStripedRocketH(BoardManager& board,
                                             const Position& pos) const;

    // 纵向条纹火箭：清除整列8格（含行李箱）
    SpecialActivation activateStripedRocketV(BoardManager& board,
                                             const Position& pos) const;

    // BOOM 炸弹：3×3 范围清除（棋盘边缘自动截断）
    SpecialActivation activateBoomBomb(BoardManager& board,
                                       const Position& pos) const;

    // 螺旋桨飞行器：曼哈顿距离查找最近行李箱，
    // 摧毁目标及4邻域中与飞行器同色的元素
    SpecialActivation activatePropeller(BoardManager& board,
                                        const Position& pos) const;

    // 彩虹万能彩球：全屏消除指定类型的所有元素
    SpecialActivation activateRainbowBall(BoardManager& board,
                                          const Position& /*pos*/,
                                          ElementType targetType) const;

    // ==================================================================
    // 道具联动（Combo）
    // ==================================================================

    // 火箭 + 火箭：双行/双列/十字光束
    SpecialActivation activateComboRocketRocket(BoardManager& board,
                                                const Position& posA,
                                                const Position& posB) const;

    // 火箭 + 炸弹：固定行1/3/5 + 列1/4/7 共6条光柱
    SpecialActivation activateComboRocketBomb(BoardManager& board,
                                              const Position& /*rocketPos*/,
                                              const Position& /*bombPos*/) const;

    // 炸弹 + 炸弹：5×5 范围双重爆炸
    SpecialActivation activateComboBombBomb(BoardManager& board,
                                            const Position& posA,
                                            const Position& posB) const;

    // 彩虹球 + 道具：全屏同色元素转化为对应道具并同步引爆
    // targetType: 彩虹球选中的目标元素类型
    SpecialActivation activateComboRainbowSpecial(BoardManager& board,
                                                  const Position& /*rainbowPos*/,
                                                  const Position& specialPos,
                                                  ElementType targetType) const;

    // ★ 公开：按类型单发激活（GameScene 道具点击入口）
    SpecialActivation activateSingle(BoardManager& board,
                                     const Position& pos,
                                     SpecialType specialType) const;

    // 查找螺旋桨目标（不实际清除，供飞行前使用）
    Position findPropellerTarget(const BoardManager& board,
                                 const Position& origin) const;

private:
    // ------------------------------------------------------------------
    // 内部辅助
    // ------------------------------------------------------------------

    // 清除单个格子：普通元素→置空，障碍物→destroyObstacleAt
    // 返回 true 表示实际清除了内容（非空格）
    bool clearSingleCell(BoardManager& board,
                         const Position& pos,
                         SpecialActivation& result) const;

    // 清除矩形区域 [rowMin,rowMax]×[colMin,colMax]（自动裁剪）
    void clearRect(BoardManager& board,
                   int32_t rowMin, int32_t rowMax,
                   int32_t colMin, int32_t colMax,
                   SpecialActivation& result) const;

    // 清除整行
    void clearRow(BoardManager& board, int32_t row,
                  SpecialActivation& result) const;

    // 清除整列
    void clearCol(BoardManager& board, int32_t col,
                  SpecialActivation& result) const;

    // 查找曼哈顿距离最近的行李箱；若无则返回 Position{-1,-1}
    Position findNearestSuitcase(const BoardManager& board,
                                 const Position& origin) const;

};
