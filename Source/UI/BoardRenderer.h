// ============================================================================
// Home Coming: Candy Master — 棋盘渲染器
// 职责：棋盘精灵全量/增量渲染、坐标转换、各类动画播放
// UI 层 — 依赖 Cocos2d-x / BoardManager / BoardSpritePool
//
// 坐标约定（严格遵循 Cocos2d-x 左下角原点）：
//   - Cocos2d-x: 屏幕左下角 = (0,0)，X 向右，Y 向上
//   - 棋盘原点 m_boardOriginX / m_boardOriginY = 棋盘左上角在 Cocos2d-x 系的坐标
//   - gridToScreen: row↓(0=顶行) → y↓（Y 从 m_boardOriginY 向下递减）
//   - screenToGrid: Cocos2d-x Y → row（从顶行向下）
// ============================================================================

#pragma once

#include <cocos2d.h>

#include <cstdint>
#include <functional>
#include <vector>

#include "../GameLogic/BoardManager.h"
#include "../GameLogic/GravityEngine.h"
#include "../GameLogic/SpecialItemManager.h"
#include "BoardSpritePool.h"

// ============================================================================
// BoardRenderer — 棋盘可视化渲染
// ============================================================================
class BoardRenderer {
public:
    static constexpr float CELL_SIZE      = 72.0f;
    static constexpr float BOARD_TOP_MARGIN = 100.0f; // 棋盘顶部距屏幕顶部的像素（给UI留空间）

    BoardRenderer();
    ~BoardRenderer();

    // 禁止拷贝与移动
    BoardRenderer(const BoardRenderer&)            = delete;
    BoardRenderer& operator=(const BoardRenderer&) = delete;
    BoardRenderer(BoardRenderer&&)                 = delete;
    BoardRenderer& operator=(BoardRenderer&&)      = delete;

    // ==================================================================
    // 初始化
    // ==================================================================

    // parent: 棋盘精灵的父节点（通常为 GameScene Layer）
    // screenHeight: 屏幕设计高度（Cocos2d-x 坐标系，左下角原点）
    // screenWidth:  屏幕设计宽度
    bool init(cocos2d::Node* parent, float screenWidth, float screenHeight);

    // ==================================================================
    // 坐标转换（严格 Cocos2d-x 左下角原点）
    // ==================================================================

    // 棋盘行列 → Cocos2d-x 系屏幕像素（格子中心点）
    // row=0 是棋盘顶行，row=7 是底行
    cocos2d::Vec2 gridToScreen(int32_t row, int32_t col) const;

    // Cocos2d-x 系屏幕像素 → 棋盘行列
    // 返回的 Position 若越界，调用方应通过 BoardManager::isValid 校验
    Position screenToGrid(const cocos2d::Vec2& screenPos) const;

    // 判断屏幕坐标是否落在棋盘矩形区域内
    bool isPointOnBoard(const cocos2d::Vec2& screenPos) const;

    // ==================================================================
    // 渲染
    // ==================================================================

    void renderFull(BoardManager& board);
    void updateCell(BoardManager& board, const Position& pos);
    void clearAllSprites();

    cocos2d::Sprite* getCellSprite(const Position& pos) const;
    void setCellHighlight(const Position& pos, bool highlight);

    // 清除所有格子高亮（遍历全部）
    void clearAllHighlights();

    // 清除特效节点（防止渲染残影）
    void clearEffects();

    // ==================================================================
    // 动画
    // ==================================================================

    void playSwapAnimation(const Position& a, const Position& b,
                           std::function<void()> onComplete = nullptr);

    void playEliminateAnimation(const std::vector<Position>& cells,
                                std::function<void()> onComplete = nullptr);

    void playFallAnimation(const std::vector<FallAction>& falls,
                           std::function<void()> onComplete = nullptr);

    void playFillAnimation(const std::vector<FillAction>& fills,
                           std::function<void()> onComplete = nullptr);

    void playSuitcaseShatterAnimation(const std::vector<Position>& suitcases,
                                      std::function<void()> onComplete = nullptr);

    void playSpecialActivateAnimation(const SpecialActivation& activation,
                                       BoardManager& board,
                                       std::function<void()> onComplete = nullptr);

    // ★ 螺旋桨飞行动画（公开，GameScene 直接调用）
    void playPropellerAnimation(const SpecialActivation& activation,
                                BoardManager& board,
                                std::function<void()> onComplete);

    // ==================================================================
    // 查询
    // ==================================================================

    float getBoardOriginX() const { return m_boardOriginX; }
    float getBoardOriginY() const { return m_boardOriginY; }

    // 棋盘总像素尺寸
    float getBoardWidthPx()  const { return BoardManager::BOARD_COLS * CELL_SIZE; }
    float getBoardHeightPx() const { return BoardManager::BOARD_ROWS * CELL_SIZE; }

private:
    cocos2d::Sprite* ensureSpriteForCell(const GridCell& cell, const Position& pos);
    void removeSpriteAt(const Position& pos);

    void createBoardBackground();
    void redrawBoardBackground();

    // ---- ★ 按道具类型分发的动画 ----
    void playRocketHAnimation(const SpecialActivation& activation, BoardManager& board,
                              std::function<void()> onComplete);
    void playRocketVAnimation(const SpecialActivation& activation, BoardManager& board,
                              std::function<void()> onComplete);
    void playBombAnimation(const SpecialActivation& activation, BoardManager& board,
                           std::function<void()> onComplete);
    void playRainbowAnimation(const SpecialActivation& activation, BoardManager& board,
                              std::function<void()> onComplete);
    void playDefaultSpecialAnimation(const SpecialActivation& activation,
                                     std::function<void()> onComplete);

    // ---- 成员 ----
    cocos2d::Node*  m_parent       = nullptr;
    cocos2d::Node*  m_bgNode       = nullptr;
    BoardSpritePool m_spritePool;

    // 棋盘左上角在 Cocos2d-x 坐标系中的位置
    // m_boardOriginX: 左边缘 X（从屏幕左边算起）
    // m_boardOriginY: 上边缘 Y（从屏幕底部算起，即 boardTop）
    float m_boardOriginX = 0.0f;  // 左对齐，无左侧空白
    float m_boardOriginY = 0.0f;

    // m_cellSprites[row][col] — row=0 顶行, row=7 底行
    cocos2d::Sprite* m_cellSprites[BoardManager::BOARD_ROWS]
                                   [BoardManager::BOARD_COLS] = {};

    cocos2d::DrawNode* m_effectNode = nullptr;
};
