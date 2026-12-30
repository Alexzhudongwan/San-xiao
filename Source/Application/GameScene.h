// ============================================================================
// Home Coming: Candy Master — 游戏主场景
// 职责：持有全部管理器、驱动游戏主循环状态机、渲染顶层 UI、通关结算
// 应用层 — 依赖 Cocos2d-x + 全部子模块
// ============================================================================

#pragma once

#include <cocos2d.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "../EngineWrapper/ActionQueue.h"
#include "../GameLogic/BoardManager.h"
#include "../GameLogic/GravityEngine.h"
#include "../GameLogic/MatchEngine.h"
#include "../GameLogic/SpecialItemManager.h"
#include "../UI/BoardRenderer.h"
#include "../UI/InputHandler.h"

// ============================================================================
// GameScene — 主游戏场景
// ============================================================================
class GameScene : public cocos2d::Scene {
public:
    // Cocos2d-x 标准工厂
    static GameScene* create();

    virtual bool init() override;
    virtual void onExit() override;

private:
    // ==================================================================
    // 游戏状态机
    // ==================================================================
    enum class GameState : uint8_t {
        IDLE,        // 空闲，等待玩家输入
        SWAPPING,    // 交换动画播放中
        MATCHING,    // 匹配检测中
        ANIMATING,   // 消除 / 道具动画播放中
        GRAVITY,     // 重力下落动画播放中
        FILLING,     // 顶部填充动画播放中
        CHECKING,    // 连锁检测中
        WIN,         // 通关结算
    };

    // 连锁消除最大深度保护（阻止死循环/栈溢出）
    static constexpr int32_t MAX_CHAIN_DEPTH = 10;

    void setState(GameState newState);
    const char* stateName(GameState s) const;
    GameState getState() const { return m_gameState; }

    // ==================================================================
    // 游戏主循环步骤
    // ==================================================================

    // 玩家交换入口（由 InputHandler 回调触发）
    void onPlayerSwap(const Position& a, const Position& b);

    // ★ 道具直接激活入口（由 InputHandler 单击道具触发）
    void onSpecialActivate(const Position& pos);

    // 交换动画完成 → 验证匹配（posA/posB 为 lambda 捕获的安全副本）
    void onSwapAnimationDone(const Position& posA, const Position& posB);

    // 匹配 → 消除 → 道具生成 → 动画
    void processMatches();

    // 重力 → 下落动画
    void processGravity();

    // 填充 → 填充动画
    void processFill();

    // 填充完成 → 连锁检测
    void checkChainOrDone();

    // ==================================================================
    // 通关结算
    // ==================================================================
    void onWin();
    void playWinSequence();

    // ==================================================================
    // 安全调度：将回调推迟到下一帧执行，打断回调嵌套链
    // ==================================================================
    void scheduleNext(std::function<void()> callback);

    // ==================================================================
    // UI
    // ==================================================================
    void createTopUI();
    void updateSuitcaseLabel();

    // ==================================================================
    // 成员变量
    // ==================================================================

    // ---- 游戏逻辑层 ----
    BoardManager       m_boardManager;
    MatchEngine        m_matchEngine;
    GravityEngine      m_gravityEngine;
    SpecialItemManager m_specialItemManager;

    // ---- 引擎封装层 ----
    ActionQueue m_actionQueue;

    // ---- 渲染 / 输入层 ----
    BoardRenderer m_boardRenderer;
    InputHandler  m_inputHandler;

    // ---- 状态 ----
    GameState m_gameState  = GameState::IDLE;
    int32_t   m_stepCount  = 30;
    int32_t   m_chainCount = 0;  // 当前连锁深度（每次消除+1，IDLE 重置）
    Position  m_swapPosA{-1, -1};
    Position  m_swapPosB{-1, -1};

    // 最近一次匹配结果（跨步骤传递）
    MatchResult   m_lastMatchResult;

    // 最近一次重力结果（跨步骤传递：fall → fill）
    GravityResult m_lastGravityResult;

    // ---- 顶层 UI ----
    cocos2d::Label* m_suitcaseLabel  = nullptr;
    cocos2d::Label* m_stepLabel      = nullptr;

    // ---- 通关结算节点 ----
    cocos2d::Sprite*         m_endingSprite   = nullptr;  // 剧情图
    cocos2d::Label*          m_greatLabel     = nullptr;  // "Great!" 文字
    cocos2d::ParticleSystem* m_goldParticles  = nullptr;  // 金光粒子
};
