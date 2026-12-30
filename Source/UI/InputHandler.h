// ============================================================================
// Home Coming: Candy Master — 输入处理器
// 鼠标左键：单击选中 → 再单击相邻格交换
//
// 状态机约定：
//   - 输入仅在 GameScene 状态为 IDLE 时生效
//   - m_stateCheck 回调由 GameScene 注入，用于查询当前游戏状态
//   - 交换发起后 GameScene 负责禁用输入（setEnabled(false)）
//   - 消除/下落/连锁全部完成后 GameScene 负责恢复输入（setEnabled(true)）
// ============================================================================

#pragma once

#include <cocos2d.h>
#include <cstdint>
#include <functional>
#include "../GameLogic/BoardManager.h"

class BoardRenderer;

class InputHandler {
public:
    using SwapCallback          = std::function<void(const Position& a, const Position& b)>;
    using SelectCallback        = std::function<void(const Position& pos)>;
    using DeselectCallback      = std::function<void(const Position& oldPos)>;
    using SpecialActivateCallback = std::function<void(const Position& pos)>; // 单击道具直接激活
    using StateCheckCallback    = std::function<bool()>;

    InputHandler();
    ~InputHandler();

    InputHandler(const InputHandler&)            = delete;
    InputHandler& operator=(const InputHandler&) = delete;
    InputHandler(InputHandler&&)                 = delete;
    InputHandler& operator=(InputHandler&&)      = delete;

    bool init(BoardRenderer* renderer, BoardManager* board);
    void attachToNode(cocos2d::Node* node);
    void detachFromNode();

    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }

    // 注入状态查询回调（GameScene 提供，返回 true=IDLE 可接收输入）
    void setStateCheck(StateCheckCallback callback) { m_stateCheck = std::move(callback); }

    void onSwapSelected(SwapCallback callback);
    void onCellSelected(SelectCallback callback);
    void onCellDeselected(DeselectCallback callback);
    void onSpecialActivated(SpecialActivateCallback callback);
    void clearSelection();

    Position getSelectedPosition() const { return m_selectedPos; }
    bool     hasSelection()         const { return m_hasSelection; }

private:
    bool onTouchBegan(cocos2d::Touch* touch, cocos2d::Event*);
    void onTouchEnded(cocos2d::Touch* touch, cocos2d::Event*);

    // 判断当前是否允许接收触摸输入
    bool canAcceptInput() const;

    bool isSelectableCell(const Position& pos) const;
    void selectCell(const Position& pos);
    void deselectCell();
    void attemptSwap(const Position& target);

    BoardRenderer* m_renderer = nullptr;
    BoardManager*  m_board    = nullptr;
    cocos2d::EventListenerTouchOneByOne* m_listener = nullptr;
    cocos2d::Node* m_attachedNode = nullptr;

    Position m_selectedPos{-1, -1};
    bool     m_hasSelection = false;
    bool     m_enabled      = true;

    SwapCallback             m_swapCallback;
    SelectCallback           m_selectCallback;
    DeselectCallback         m_deselectCallback;
    SpecialActivateCallback  m_specialCallback;
    StateCheckCallback       m_stateCheck;
};
