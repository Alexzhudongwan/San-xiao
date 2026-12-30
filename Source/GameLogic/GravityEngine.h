// ============================================================================
// Home Coming: Candy Master — 重力引擎
// 职责：逐列重力下落、顶部随机填充、生成动画动作列表
// 逻辑层零引擎依赖
// ============================================================================

#pragma once

#include <cstdint>
#include <random>
#include <vector>

#include "BoardManager.h"
#include "ElementTypes.h"

// ============================================================================
// FallAction — 单次下落动作（已有元素受重力沉降）
// ============================================================================
struct FallAction {
    Position    src;          // 源坐标（下落前）
    Position    dst;          // 目标坐标（下落后），dst.row >= src.row
    ElementType elemType;     // 元素类型
    SpecialType specialType;  // 道具类型（可能为 NONE）
    int32_t     fallDistance; // 下落距离（格数，dst.row - src.row）
};

// ============================================================================
// FillAction — 单次填充动作（棋盘顶部生成新元素）
// ============================================================================
struct FillAction {
    Position    target;     // 目标坐标
    ElementType elemType;   // 随机生成的元素类型
    int32_t     offset;     // 生成偏移量（格数，元素起始位置在棋盘上方offset格处）
};

// ============================================================================
// GravityResult — 一次重力处理的完整结果
// ============================================================================
struct GravityResult {
    std::vector<FallAction> fallActions;   // 下落动作列表
    std::vector<FillAction> fillActions;   // 填充动作列表
    bool                    boardChanged;  // 棋盘是否发生任何变化

    GravityResult() : boardChanged(false) {}

    // 重力速度常量（供渲染层计算动画时长）
    static constexpr float FALL_SPEED_PX_PER_SEC = 220.0f;
    static constexpr float CELL_SIZE_PX           = 72.0f;

    // 单格下落时长（秒）
    static constexpr float SINGLE_CELL_FALL_SEC = CELL_SIZE_PX / FALL_SPEED_PX_PER_SEC;
};

// ============================================================================
// GravityEngine — 重力引擎（持有随机数生成器状态）
// ============================================================================
class GravityEngine {
public:
    GravityEngine();

    // 使用指定种子初始化（便于重现调试）
    explicit GravityEngine(uint32_t seed);

    // ------------------------------------------------------------------
    // 核心方法：对棋盘执行重力下落 + 顶部填充
    // 直接修改 board 数据结构，返回动作列表供渲染层使用
    // ------------------------------------------------------------------
    GravityResult execute(BoardManager& board);

    // ------------------------------------------------------------------
    // 随机数控制
    // ------------------------------------------------------------------
    void seed(uint32_t s);

    // 生成一个随机基础元素类型（4种均匀概率，不含 NONE）
    ElementType generateRandomElement();

private:
    // 对单列执行重力下落（修改 board 并填充 fallActions）
    void applyGravityToColumn(BoardManager& board,
                              int32_t col,
                              std::vector<FallAction>& fallActions);

    // 对单列执行顶部填充（修改 board 并填充 fillActions）
    void fillColumnFromTop(BoardManager& board,
                           int32_t col,
                           std::vector<FillAction>& fillActions);

    // 随机数引擎
    std::mt19937 m_rng;

    // 4种基础元素的均匀分布
    static constexpr int32_t ELEMENT_COUNT = 4;
    static constexpr ElementType ELEMENT_TABLE[ELEMENT_COUNT] = {
        ElementType::GREEN_APPLE,
        ElementType::BLUE_CUSHION,
        ElementType::RED_HAT,
        ElementType::YELLOW_BELL,
    };
};
