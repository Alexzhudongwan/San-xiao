// ============================================================================
// Home Coming: Candy Master — 匹配检测引擎
// 职责：全盘匹配扫描、合并交叉组、判定道具类型、快速交换验证
// 逻辑层零引擎依赖，所有核心方法为 const 纯函数
// ============================================================================

#pragma once

#include <cstdint>
#include <vector>

#include "BoardManager.h"
#include "ElementTypes.h"

// ============================================================================
// MatchGroup — 单个匹配组（连续3+同色元素）
// ============================================================================
struct MatchGroup {
    std::vector<Position> cells;      // 参与匹配的格子坐标列表
    ElementType           elemType;   // 匹配的元素类型
    bool                  isHorizontal; // true=横向扫描组，false=纵向扫描组

    // 返回唯一格子数（去重后）
    int32_t uniqueCellCount() const;
};

// ============================================================================
// SpecialGen — 待生成的道具信息
// ============================================================================
struct SpecialGen {
    Position    pos;   // 道具生成位置（匹配组几何中心）
    SpecialType type;  // 道具类型
};

// ============================================================================
// MatchResult — 一次匹配检测的完整结果
// ============================================================================
struct MatchResult {
    std::vector<MatchGroup> groups;        // 原始匹配组（合并前）
    std::vector<MatchGroup> mergedGroups;  // 合并交叉后的匹配组
    std::vector<SpecialGen>  specials;     // 待生成的道具列表
    bool                     hasMatch;     // 是否存在至少一个匹配

    MatchResult() : hasMatch(false) {}
};

// ============================================================================
// MatchEngine — 匹配检测引擎（无状态，纯函数）
// ============================================================================
class MatchEngine {
public:
    MatchEngine() = default;

    // ------------------------------------------------------------------
    // 全盘扫描：检测所有匹配、合并交叉组、判定道具
    // ------------------------------------------------------------------
    MatchResult findMatches(const BoardManager& board) const;

    // ------------------------------------------------------------------
    // 交换验证：仅检测两个参与位置是否形成匹配（性能优化）
    // 假设 board 上 posA 与 posB 已完成交换
    // ------------------------------------------------------------------
    bool validateSwap(const BoardManager& board,
                      const Position& posA,
                      const Position& posB) const;

    // ------------------------------------------------------------------
    // 单点检测：判断指定格子是否参与任何匹配
    // ------------------------------------------------------------------
    bool hasMatchAt(const BoardManager& board, const Position& pos) const;

private:
    // 扫描某行中的全部横向匹配组
    std::vector<MatchGroup> scanRow(const BoardManager& board,
                                    int32_t row) const;

    // 扫描某列中的全部纵向匹配组
    std::vector<MatchGroup> scanCol(const BoardManager& board,
                                    int32_t col) const;

    // 扫描全盘 2×2 正方形匹配（用于生成螺旋桨）
    std::vector<MatchGroup> scanSquares(const BoardManager& board) const;

    // 判断格子是否可参与匹配（非空、非障碍、有效元素类型）
    static bool isMatchable(const GridCell& cell);

    // 合并所有存在交叉的匹配组（共享至少一个格子的组合并为一个）
    std::vector<MatchGroup> mergeIntersectingGroups(
        const std::vector<MatchGroup>& groups) const;

    // 根据合并后匹配组的形状与大小判定应生成的道具类型
    static SpecialType determineSpecial(const MatchGroup& mergedGroup);

    // 计算匹配组的几何中心（行列中位数）
    static Position geometricCenter(const MatchGroup& group);

    // 判断匹配组是否包含指定坐标
    static bool groupContains(const MatchGroup& group, const Position& pos);
};
