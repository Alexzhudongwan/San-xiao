// ============================================================================
// Home Coming: Candy Master — 输入处理器 实现
// 选择 → 交换流程（状态机驱动的两点式输入）
// ============================================================================

#include "InputHandler.h"
#include "BoardRenderer.h"

InputHandler::InputHandler()  = default;
InputHandler::~InputHandler() = default;

bool InputHandler::init(BoardRenderer* renderer, BoardManager* board) {
    if (renderer == nullptr || board == nullptr) {
        CCLOG("[InputHandler] ERROR: init failed — renderer=%p board=%p",
              (void*)renderer, (void*)board);
        return false;
    }
    m_renderer = renderer;
    m_board    = board;

    m_listener = cocos2d::EventListenerTouchOneByOne::create();
    if (m_listener == nullptr) {
        CCLOG("[InputHandler] ERROR: failed to create EventListenerTouchOneByOne");
        return false;
    }
    m_listener->setSwallowTouches(true);

    m_listener->onTouchBegan = [this](cocos2d::Touch* t, cocos2d::Event* e) {
        return this->onTouchBegan(t, e);
    };
    m_listener->onTouchEnded = [this](cocos2d::Touch* t, cocos2d::Event* e) {
        this->onTouchEnded(t, e);
    };

    CCLOG("[InputHandler] init OK — ready to receive touches");
    return true;
}

void InputHandler::attachToNode(cocos2d::Node* node) {
    if (m_listener == nullptr || node == nullptr) {
        CCLOG("[InputHandler] ERROR: attachToNode failed — listener=%p node=%p",
              (void*)m_listener, (void*)node);
        return;
    }
    detachFromNode();
    m_attachedNode = node;
    auto* dispatcher = node->getEventDispatcher();
    if (dispatcher == nullptr) {
        CCLOG("[InputHandler] ERROR: getEventDispatcher returned null — touch events WILL NOT work!");
        return;
    }
    dispatcher->addEventListenerWithSceneGraphPriority(m_listener, node);
    CCLOG("[InputHandler] Touch listener attached. SwallowsTouches=%d",
          m_listener->isSwallowTouches() ? 1 : 0);
}

void InputHandler::detachFromNode() {
    if (m_listener && m_attachedNode) {
        auto* dispatcher = m_attachedNode->getEventDispatcher();
        if (dispatcher) {
            dispatcher->removeEventListener(m_listener);
            CCLOG("[InputHandler] Touch listener detached");
        }
        m_attachedNode = nullptr;
    }
}

void InputHandler::setEnabled(bool enabled) {
    if (m_enabled == enabled) return;
    m_enabled = enabled;
    if (m_listener) m_listener->setEnabled(enabled);
    CCLOG("[InputHandler] Enabled=%d", enabled ? 1 : 0);
    if (!enabled) deselectCell();
}

bool InputHandler::canAcceptInput() const {
    if (!m_enabled) return false;
    if (m_stateCheck) return m_stateCheck();
    return true;
}

void InputHandler::onSwapSelected(SwapCallback cb)              { m_swapCallback = std::move(cb); }
void InputHandler::onCellSelected(SelectCallback cb)            { m_selectCallback = std::move(cb); }
void InputHandler::onCellDeselected(DeselectCallback cb)        { m_deselectCallback = std::move(cb); }
void InputHandler::onSpecialActivated(SpecialActivateCallback cb) { m_specialCallback = std::move(cb); }
void InputHandler::clearSelection()                              { deselectCell(); }

// ============================================================================
// 触摸/鼠标按下 — 核心选择/交换逻辑
// ============================================================================

bool InputHandler::onTouchBegan(cocos2d::Touch* touch, cocos2d::Event*) {
    // 每次触摸都记录（诊断用）
    if (touch == nullptr) {
        CCLOG("[Touch] BEGAN: touch=nullptr — rejected");
        return false;
    }
    if (m_renderer == nullptr || m_board == nullptr) {
        CCLOG("[Touch] BEGAN: renderer=%p board=%p — rejected",
              (void*)m_renderer, (void*)m_board);
        return false;
    }
    if (!canAcceptInput()) {
        CCLOG("[Touch] BEGAN: input blocked (enabled=%d, stateCheck=%s)",
              m_enabled ? 1 : 0,
              m_stateCheck ? (m_stateCheck() ? "IDLE" : "BUSY") : "no-check");
        return false;
    }

    cocos2d::Vec2 screenPos = touch->getLocation();
    Position grid = m_renderer->screenToGrid(screenPos);

    bool gridValid     = m_board->isValid(grid);
    bool gridSelectable = gridValid && isSelectableCell(grid);

    CCLOG("[Touch] BEGAN: screen(%.0f,%.0f) -> grid(%d,%d) valid=%d sel=%d hasSel=%d selPos(%d,%d)",
          screenPos.x, screenPos.y,
          grid.row, grid.col,
          gridValid ? 1 : 0,
          gridSelectable ? 1 : 0,
          m_hasSelection ? 1 : 0,
          m_selectedPos.row, m_selectedPos.col);

    // ---- 越界或不可选中 → 忽略 ----
    if (!gridValid || !gridSelectable) {
        CCLOG("[Touch] BEGAN: rejected — not a selectable cell");
        return false;
    }

    // ================================================================
    // ★ 道具直接激活：点击 specialType != NONE 的格子
    //    彩虹球 → 仅通过交换触发
    //    螺旋桨 → 自动激活，不响应单击
    // ================================================================
    const GridCell& clickedCell = m_board->getCell(grid);
    if (clickedCell.specialType != SpecialType::NONE
        && clickedCell.specialType != SpecialType::RAINBOW_BALL
        && clickedCell.specialType != SpecialType::PROPELLER) {
        if (m_hasSelection) deselectCell();

        if (m_specialCallback) {
            CCLOG("[Touch] ACTION: ACTIVATE SPECIAL type=%d at (%d,%d)",
                  (int)clickedCell.specialType, grid.row, grid.col);
            m_specialCallback(grid);
        }
        return true;
    }

    // ================================================================
    // 状态机：选中 ↔ 交换
    // ================================================================

    if (!m_hasSelection) {
        // 状态 A：无选中 → 选中当前格
        selectCell(grid);
        return true;
    }

    // 已有选中的格子
    if (grid == m_selectedPos) {
        // 点击同格 → 取消选中
        CCLOG("[Touch] ACTION: DESELECT (%d,%d)", grid.row, grid.col);
        deselectCell();
        return true;
    }

    if (m_board->isAdjacent(m_selectedPos, grid) && gridSelectable) {
        // 相邻可选中格 → 触发交换
        CCLOG("[Touch] ACTION: SWAP (%d,%d) <-> (%d,%d)",
              m_selectedPos.row, m_selectedPos.col, grid.row, grid.col);
        attemptSwap(grid);
        return true;
    }

    // 不相邻 → 切换选中到新格
    CCLOG("[Touch] ACTION: SWITCH (%d,%d) -> (%d,%d)",
          m_selectedPos.row, m_selectedPos.col, grid.row, grid.col);
    deselectCell();
    selectCell(grid);
    return true;
}

void InputHandler::onTouchEnded(cocos2d::Touch*, cocos2d::Event*) {
    // 所有逻辑在 onTouchBegan 中处理
}

// ============================================================================
// 内部方法
// ============================================================================

void InputHandler::attemptSwap(const Position& target) {
    CCLOG("[Touch] attemptSwap: (%d,%d) <-> (%d,%d)",
          m_selectedPos.row, m_selectedPos.col, target.row, target.col);
    if (m_swapCallback) {
        m_swapCallback(m_selectedPos, target);
    }
    deselectCell();
}

bool InputHandler::isSelectableCell(const Position& pos) const {
    if (m_board == nullptr || !m_board->isValid(pos)) return false;
    const GridCell& cell = m_board->getCell(pos);
    // 可选条件：非空、非障碍物、有效元素类型
    return !cell.isEmpty && !cell.hasObstacle && cell.elemType != ElementType::NONE;
}

void InputHandler::selectCell(const Position& pos) {
    m_selectedPos  = pos;
    m_hasSelection = true;
    CCLOG("[Touch] SELECT (%d,%d)", pos.row, pos.col);
    if (m_selectCallback) m_selectCallback(pos);
}

void InputHandler::deselectCell() {
    if (!m_hasSelection) return;
    Position oldPos = m_selectedPos;
    m_selectedPos  = Position{-1, -1};
    m_hasSelection = false;
    CCLOG("[Touch] DESELECT old=(%d,%d)", oldPos.row, oldPos.col);
    if (m_deselectCallback) m_deselectCallback(oldPos);
}
