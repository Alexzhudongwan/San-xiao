// ============================================================================
// Home Coming: Candy Master — 游戏主场景
// ============================================================================

#include "GameScene.h"
#include "../Audio/AudioManager.h"
#include <string>

// ============================================================================
// 辅助：将回调推迟到下一帧执行（打断回调嵌套链，防止栈溢出）
// 使用 runAction + CallFunc 而非 Scheduler，避免 repeat 语义不一致
// ============================================================================

void GameScene::scheduleNext(std::function<void()> callback) {
    if (callback == nullptr) return;
    auto* action = cocos2d::Sequence::create(
        cocos2d::CallFunc::create([cb = std::move(callback)]() { cb(); }),
        nullptr);
    if (action) this->runAction(action);
}

// ============================================================================
// Cocos2d-x 工厂
// ============================================================================

GameScene* GameScene::create() {
    auto* scene = new (std::nothrow) GameScene();
    if (scene != nullptr && scene->init()) {
        scene->autorelease();
        return scene;
    }
    delete scene;
    return nullptr;
}

// ============================================================================
// init
// ============================================================================

bool GameScene::init() {
    if (!Scene::init()) {
        return false;
    }

    auto visibleSize = cocos2d::Director::getInstance()->getVisibleSize();
    float screenW = visibleSize.width;
    float screenH = visibleSize.height;
    CCLOG("[GameScene] Screen: %.0f x %.0f (Cocos2d-x bottom-left origin)", screenW, screenH);

    // ---- 0. 背景层（雪景插画，最底层 z=-1） ----
    auto* bgSprite = cocos2d::Sprite::create("bg_snow.png");
    if (bgSprite) {
        bgSprite->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
        bgSprite->setPosition(screenW * 0.5f, screenH * 0.55f);
        float sw = bgSprite->getContentSize().width;
        float sh = bgSprite->getContentSize().height;
        if (sw > 0.0f && sh > 0.0f) {
            float scale = std::max(screenW / sw, screenH / sh);
            bgSprite->setScale(scale);
        }
        this->addChild(bgSprite, -1);

        // 半透明暗色遮罩：压低背景亮度，突出游戏主体
        auto* dimOverlay = cocos2d::DrawNode::create();
        dimOverlay->drawSolidRect(
            cocos2d::Vec2(0, 0),
            cocos2d::Vec2(screenW, screenH),
            cocos2d::Color4F(0.0f, 0.0f, 0.0f, 0.45f));
        this->addChild(dimOverlay, 0);
    } else {
        CCLOG("[GameScene] WARNING: bg_snow.png not found, using black background");
    }

    // ---- 1. 棋盘逻辑初始化为固定布局 ----
    m_boardManager.initFixedLayout();
    CCLOG("[GameScene] Board initialized. Suitcases: %d",
          m_boardManager.getRemainingSuitcaseCount());

    // ---- 2. 棋盘渲染器（左对齐，顶部留 BOARD_TOP_MARGIN px UI 空间）----
    if (!m_boardRenderer.init(this, screenW, screenH)) {
        CCLOG("[GameScene] ERROR: BoardRenderer init failed");
        return false;
    }
    m_boardRenderer.renderFull(m_boardManager);

    // ---- 3. 输入处理器 ----
    if (!m_inputHandler.init(&m_boardRenderer, &m_boardManager)) {
        CCLOG("[GameScene] ERROR: InputHandler init failed");
        return false;
    }
    m_inputHandler.attachToNode(this);

    // 注入状态查询：仅 IDLE 状态允许点击
    m_inputHandler.setStateCheck([this]() {
        return m_gameState == GameState::IDLE;
    });

    // 交换回调
    m_inputHandler.onSwapSelected([this](const Position& a, const Position& b) {
        this->onPlayerSwap(a, b);
    });

    // 选中高亮
    m_inputHandler.onCellSelected([this](const Position& pos) {
        m_boardRenderer.setCellHighlight(pos, true);
    });

    // 取消选中 - 清除上次高亮的格子
    m_inputHandler.onCellDeselected([this](const Position& oldPos) {
        m_boardRenderer.setCellHighlight(oldPos, false);
    });

    // ★ 道具激活回调（单击带 specialType 的格子直接激活）
    m_inputHandler.onSpecialActivated([this](const Position& pos) {
        this->onSpecialActivate(pos);
    });

    // ---- 4. 顶部 UI ----
    createTopUI();

    // ---- 5. 音频 ----
    AudioManager::preloadAll();
    AudioManager::playBgm();

    // ---- 6. 落雪特效 ----
    auto* snowLayer = cocos2d::Node::create();
    this->addChild(snowLayer, -5);
    auto spawnSnow = [snowLayer, screenW, screenH](float) {
        for (int i = 0; i < 3; ++i) {
            auto* flake = cocos2d::DrawNode::create();
            float size = 2.0f + static_cast<float>(rand() % 6);
            flake->drawSolidCircle(cocos2d::Vec2::ZERO, size, 0.0f, 6,
                cocos2d::Color4F(1.0f, 1.0f, 1.0f, 0.55f + (rand()%30)/100.0f));
            float x = static_cast<float>(rand() % static_cast<int>(screenW));
            flake->setPosition(x, screenH + 20.0f);
            snowLayer->addChild(flake);
            float dur = 4.0f + (rand() % 400) / 100.0f;
            float dx = (rand() % 80) - 40.0f;
            auto* move = cocos2d::MoveTo::create(dur, cocos2d::Vec2(x + dx, -20.0f));
            auto* sway = cocos2d::Sequence::create(
                cocos2d::MoveBy::create(dur*0.3f, cocos2d::Vec2(15, 0)),
                cocos2d::MoveBy::create(dur*0.3f, cocos2d::Vec2(-30, 0)),
                cocos2d::MoveBy::create(dur*0.4f, cocos2d::Vec2(15, 0)), nullptr);
            flake->runAction(cocos2d::Sequence::create(
                cocos2d::Spawn::create(move, sway, nullptr),
                cocos2d::RemoveSelf::create(), nullptr));
        }
    };
    cocos2d::Director::getInstance()->getScheduler()->schedule(
        spawnSnow, snowLayer, 0.15f, false, "snow");

    // ---- 7. 启动 ----
    setState(GameState::IDLE);
    updateSuitcaseLabel();
    CCLOG("[GameScene] Ready. Click adjacent elements to swap.");

    return true;
}

// ============================================================================
// onExit
// ============================================================================

void GameScene::onExit() {
    m_actionQueue.cancelOnSceneExit();
    m_inputHandler.detachFromNode();
    Scene::onExit();
}

// ============================================================================
// 状态机
// ============================================================================

void GameScene::setState(GameState newState) {
    if (m_gameState != newState) {
        CCLOG("[GameScene] State: %s -> %s", stateName(m_gameState), stateName(newState));
        m_gameState = newState;
    }
}

const char* GameScene::stateName(GameState s) const {
    switch (s) {
    case GameState::IDLE:       return "IDLE";
    case GameState::SWAPPING:   return "SWAPPING";
    case GameState::MATCHING:   return "MATCHING";
    case GameState::ANIMATING:  return "ANIMATING";
    case GameState::GRAVITY:    return "GRAVITY";
    case GameState::FILLING:    return "FILLING";
    case GameState::CHECKING:   return "CHECKING";
    case GameState::WIN:        return "WIN";
    default:                    return "?";
    }
}

// ============================================================================
// 玩家交换入口（由 InputHandler 回调触发，仅在 IDLE 状态时到达）
// ============================================================================

void GameScene::onPlayerSwap(const Position& a, const Position& b) {
    if (m_gameState != GameState::IDLE) {
        CCLOG("[GameScene] WARNING: onPlayerSwap called in state %s — ignored",
              stateName(m_gameState));
        return;
    }

    // ★ 立即捕获坐标到局部变量和 lambda，防止成员变量被 setEnabled 回调覆盖
    Position posA = a;
    Position posB = b;
    CCLOG("[GameScene] onPlayerSwap: A(%d,%d) B(%d,%d)", posA.row, posA.col, posB.row, posB.col);

    // 禁用输入（会触发 deselectCell 回调，但不影响已捕获的 posA/posB）
    m_inputHandler.setEnabled(false);

    // 设定成员（仅供调试）
    m_swapPosA = posA;
    m_swapPosB = posB;

    // 交换棋盘数据
    m_boardManager.swapCells(posA, posB);

    // 播放交换动画
    setState(GameState::SWAPPING);

    m_boardRenderer.playSwapAnimation(posA, posB, [this, posA, posB]() {
        scheduleNext([this, posA, posB]() {
            onSwapAnimationDone(posA, posB);
        });
    });
}

void GameScene::onSwapAnimationDone(const Position& posA, const Position& posB) {
    CCLOG("[GameScene] Board after swap (%d,%d)<->(%d,%d):",
          posA.row, posA.col, posB.row, posB.col);
    m_boardManager.dumpBoard();

    const GridCell& cellA = m_boardManager.getCell(posA);
    const GridCell& cellB = m_boardManager.getCell(posB);
    CCLOG("[GameScene] Cell A(%d,%d)=%d sp=%d  Cell B(%d,%d)=%d sp=%d",
          posA.row, posA.col, (int)cellA.elemType, (int)cellA.specialType,
          posB.row, posB.col, (int)cellB.elemType, (int)cellB.specialType);

    // ================================================================
    // ★ 彩虹球 + 普通元素交换 → 全屏同色清除
    // ================================================================
    bool aIsRainbow = (cellA.specialType == SpecialType::RAINBOW_BALL);
    bool bIsRainbow = (cellB.specialType == SpecialType::RAINBOW_BALL);
    bool aIsNormal  = (cellA.specialType == SpecialType::NONE && cellA.elemType != ElementType::NONE);
    bool bIsNormal  = (cellB.specialType == SpecialType::NONE && cellB.elemType != ElementType::NONE);

    if ((aIsRainbow && bIsNormal) || (bIsRainbow && aIsNormal)) {
        Position rainbowPos = aIsRainbow ? posA : posB;
        CCLOG("[GameScene] RAINBOW swap: clearing ALL normal elements !");

        SpecialActivation activation = m_specialItemManager.activateRainbowBall(
            m_boardManager, rainbowPos, ElementType::NONE);

        // 清除彩虹球自身和交换格
        m_boardManager.clearCellAt(posA);
        m_boardManager.clearCellAt(posB);
        activation.affectedCells.push_back(posA);
        activation.affectedCells.push_back(posB);

        CCLOG("[GameScene] 彩虹消除%zu格", activation.affectedCells.size());

        m_boardRenderer.clearEffects();
        m_boardRenderer.playSpecialActivateAnimation(activation, m_boardManager,
            [this, activation]() {
                auto afterShatter = [this, activation]() {
                    for (const auto& p : activation.affectedCells)
                        m_boardRenderer.updateCell(m_boardManager, p);
                    updateSuitcaseLabel();
                    m_chainCount = 0;
                    scheduleNext([this]() { processGravity(); });
                };
                if (!activation.destroyedSuitcases.empty()) {
                    AudioManager::playObstacleDestroy();
                    m_boardRenderer.playSuitcaseShatterAnimation(
                        activation.destroyedSuitcases, afterShatter);
                } else {
                    afterShatter();
                }
            });
        return;
    }

    // ================================================================
    // ★ 道具 + 道具交换 → 联动 Combo
    // ================================================================
    bool aHasSpecial = (cellA.specialType != SpecialType::NONE);
    bool bHasSpecial = (cellB.specialType != SpecialType::NONE);

    if (aHasSpecial && bHasSpecial) {
        CCLOG("[GameScene] COMBO: sp%d + sp%d at (%d,%d) & (%d,%d)",
              (int)cellA.specialType, (int)cellB.specialType,
              posA.row, posA.col, posB.row, posB.col);

        SpecialActivation combo;
        SpecialType spA = cellA.specialType;
        SpecialType spB = cellB.specialType;

        // 判断联动类型
        bool aIsRocket = (spA == SpecialType::STRIPED_ROCKET_H || spA == SpecialType::STRIPED_ROCKET_V);
        bool bIsRocket = (spB == SpecialType::STRIPED_ROCKET_H || spB == SpecialType::STRIPED_ROCKET_V);
        bool aIsBomb   = (spA == SpecialType::BOOM_BOMB);
        bool bIsBomb   = (spB == SpecialType::BOOM_BOMB);

        if (aIsRocket && bIsRocket) {
            combo = m_specialItemManager.activateComboRocketRocket(m_boardManager, posA, posB);
            CCLOG("[GameScene] Combo: ROCKET+ROCKET → %zu cells", combo.affectedCells.size());
        } else if ((aIsRocket && bIsBomb) || (aIsBomb && bIsRocket)) {
            Position rPos = aIsRocket ? posA : posB;
            Position bPos = aIsBomb   ? posA : posB;
            combo = m_specialItemManager.activateComboRocketBomb(m_boardManager, rPos, bPos);
            CCLOG("[GameScene] Combo: ROCKET+BOMB → %zu cells", combo.affectedCells.size());
        } else if (aIsBomb && bIsBomb) {
            combo = m_specialItemManager.activateComboBombBomb(m_boardManager, posA, posB);
            CCLOG("[GameScene] Combo: BOMB+BOMB → %zu cells", combo.affectedCells.size());
        } else if (spA == SpecialType::RAINBOW_BALL || spB == SpecialType::RAINBOW_BALL) {
            Position rainbowPos = (spA == SpecialType::RAINBOW_BALL) ? posA : posB;
            Position specialPos = (spA == SpecialType::RAINBOW_BALL) ? posB : posA;
            // 彩虹+道具: 全屏同色转化为道具并引爆
            ElementType target = (spA == SpecialType::RAINBOW_BALL) ? cellB.elemType : cellA.elemType;
            combo = m_specialItemManager.activateComboRainbowSpecial(
                m_boardManager, rainbowPos, specialPos, target);
            CCLOG("[GameScene] Combo: RAINBOW+SPECIAL → %zu cells", combo.affectedCells.size());
        }

        // 清除两道具自身
        m_boardManager.clearCellAt(posA);
        m_boardManager.clearCellAt(posB);
        combo.affectedCells.push_back(posA);
        combo.affectedCells.push_back(posB);

        m_boardRenderer.clearEffects();
        m_boardRenderer.playSpecialActivateAnimation(combo, m_boardManager,
            [this, combo]() {
                auto afterShatter = [this, combo]() {
                    for (const auto& p : combo.affectedCells)
                        m_boardRenderer.updateCell(m_boardManager, p);
                    updateSuitcaseLabel();
                    m_chainCount = 0;
                    scheduleNext([this]() { processGravity(); });
                };
                if (!combo.destroyedSuitcases.empty()) {
                    AudioManager::playObstacleDestroy();
                    CCLOG("[GameScene] Combo destroyed %zu suitcases, playing shatter...",
                          combo.destroyedSuitcases.size());
                    m_boardRenderer.playSuitcaseShatterAnimation(
                        combo.destroyedSuitcases, afterShatter);
                } else {
                    afterShatter();
                }
            });
        return;
    }

    // ================================================================
    // 普通交换验证
    // ================================================================
    bool valid = m_matchEngine.validateSwap(m_boardManager, posA, posB);
    CCLOG("[GameScene] Swap validation: %s", valid ? "VALID" : "INVALID");

    if (!valid) {
        AudioManager::playSwapInvalid();
        m_boardManager.swapCells(posA, posB);
        CCLOG("[GameScene] Reverting swap...");
        m_boardRenderer.playSwapAnimation(posA, posB, [this]() {
            scheduleNext([this]() {
                setState(GameState::IDLE);
                m_inputHandler.setEnabled(true);
                CCLOG("[GameScene] Swap reverted. Waiting for input.");
            });
        });
        return;
    }

    // ★ 剩余步数-1，归零触发 Game Over
    AudioManager::playSwapValid();
    --m_stepCount;
    if (m_stepLabel) m_stepLabel->setString(std::to_string(m_stepCount));
    CCLOG("[GameScene] Steps left: %d", m_stepCount);

    if (m_stepCount <= 0) {
        CCLOG("[GameScene] GAME OVER — no steps remaining!");
        setState(GameState::WIN);  // 复用WIN状态停止交互
        m_inputHandler.setEnabled(false);
        return;
    }

    m_chainCount = 0;
    scheduleNext([this]() { processMatches(); });
}

// ============================================================================
// ★ 道具直接激活（单击道具格触发）
// ============================================================================

void GameScene::onSpecialActivate(const Position& pos) {
    // WIN状态下不允许任何操作
    if (m_gameState == GameState::WIN) return;

    const GridCell& cell = m_boardManager.getCell(pos);
    CCLOG("[GameScene] Activating special type=%d at (%d,%d)",
          (int)cell.specialType, pos.row, pos.col);

    m_inputHandler.setEnabled(false);
    setState(GameState::ANIMATING);
    m_chainCount = 0;

    // ★ 螺旋桨特殊处理：先飞过去，到达后再清除
    if (cell.specialType == SpecialType::PROPELLER) {
        AudioManager::playPropeller();
        m_boardManager.clearCellAt(pos);  // 消耗自身格子
        m_boardRenderer.updateCell(m_boardManager, pos);

        // 构建一个只含 origin 的激活信息，让动画层找到飞行目标
        SpecialActivation flyAct;
        flyAct.activationType = SpecialType::PROPELLER;
        flyAct.originPos = pos;
        // 先找目标位置填入 affectedCells（不实际清除）
        Position target = m_specialItemManager.findPropellerTarget(m_boardManager, pos);
        if (target.row >= 0) flyAct.affectedCells.push_back(target);

        m_boardRenderer.clearEffects();
        m_boardRenderer.playPropellerAnimation(flyAct, m_boardManager,
            [this, pos]() {
                // 飞行到达 → 实际清除
                SpecialActivation realAct = m_specialItemManager.activateSingle(
                    m_boardManager, pos, SpecialType::PROPELLER);
                CCLOG("[GameScene] 飞行器消除%zu格 (含%zu行李箱)",
                      realAct.affectedCells.size(), realAct.destroyedSuitcases.size());
                for (const auto& p : realAct.affectedCells)
                    m_boardRenderer.updateCell(m_boardManager, p);
                updateSuitcaseLabel();
                if (!realAct.destroyedSuitcases.empty()) {
                    AudioManager::playObstacleDestroy();
                    m_boardRenderer.playSuitcaseShatterAnimation(
                        realAct.destroyedSuitcases, [this]() {
                            scheduleNext([this]() { processGravity(); });
                        });
                } else {
                    scheduleNext([this]() { processGravity(); });
                }
            });
        return;
    }

    // 调用道具管理器激活（非螺旋桨）
    SpecialActivation activation = m_specialItemManager.activateSingle(
        m_boardManager, pos, cell.specialType);

    // ---- 验证日志 + 音效 ----
    switch (cell.specialType) {
    case SpecialType::STRIPED_ROCKET_H:
    case SpecialType::STRIPED_ROCKET_V:
        AudioManager::playRocket();
        CCLOG("[GameScene] 火箭消除%zu格 (含%zu行李箱)",
              activation.affectedCells.size(), activation.destroyedSuitcases.size());
        break;
    case SpecialType::BOOM_BOMB:
        AudioManager::playBomb();
        CCLOG("[GameScene] 炸弹消除%zu格 (含%zu行李箱)",
              activation.affectedCells.size(), activation.destroyedSuitcases.size());
        break;
    case SpecialType::RAINBOW_BALL:
        AudioManager::playRainbow();
        CCLOG("[GameScene] 彩虹消除%zu格", activation.affectedCells.size());
        break;
    default: break;
    }

    // 清除道具自身格子
    m_boardManager.clearCellAt(pos);
    activation.affectedCells.push_back(pos);

    // 播放道具激活动画 → (如有行李箱)碎裂动画 → 更新cell → 重力
    m_boardRenderer.clearEffects();
    m_boardRenderer.playSpecialActivateAnimation(activation, m_boardManager,
        [this, activation]() {
            auto afterShatter = [this, activation]() {
                for (const auto& p : activation.affectedCells)
                    m_boardRenderer.updateCell(m_boardManager, p);
                updateSuitcaseLabel();
                scheduleNext([this]() { processGravity(); });
            };
            if (!activation.destroyedSuitcases.empty()) {
                AudioManager::playObstacleDestroy();
                CCLOG("[GameScene] Playing suitcase shatter for %zu cells...",
                      activation.destroyedSuitcases.size());
                m_boardRenderer.playSuitcaseShatterAnimation(
                    activation.destroyedSuitcases, afterShatter);
            } else {
                afterShatter();
            }
        });
}

// ============================================================================
// 交换动画完成 → 验证匹配
// ============================================================================

// ============================================================================
// 匹配检测 → 消除
// ============================================================================

void GameScene::processMatches() {
    setState(GameState::MATCHING);

    // 连锁深度保护：达到上限立即停止
    ++m_chainCount;
    if (m_chainCount > MAX_CHAIN_DEPTH) {
        CCLOG("[GameScene] WARNING: max chain depth %d reached, forcing IDLE", MAX_CHAIN_DEPTH);
        updateSuitcaseLabel();
        m_chainCount = 0;
        setState(GameState::IDLE);
        m_inputHandler.setEnabled(true);
        return;
    }

    m_lastMatchResult = m_matchEngine.findMatches(m_boardManager);

    if (!m_lastMatchResult.hasMatch) {
        CCLOG("[GameScene] No matches found");
        scheduleNext([this]() { checkChainOrDone(); });
        return;
    }

    CCLOG("[GameScene] ========================================");
    CCLOG("[GameScene] Found %zu raw groups, %zu merged (chain #%d)",
          m_lastMatchResult.groups.size(),
          m_lastMatchResult.mergedGroups.size(), m_chainCount);

    // ---- 逐个合并组打印形状分析 ----
    for (size_t gi = 0; gi < m_lastMatchResult.mergedGroups.size(); ++gi) {
        const auto& mg = m_lastMatchResult.mergedGroups[gi];
        int32_t uniqueCount = mg.uniqueCellCount();

        bool allSameRow = true, allSameCol = true;
        if (!mg.cells.empty()) {
            int32_t refRow = mg.cells[0].row, refCol = mg.cells[0].col;
            for (const auto& p : mg.cells) {
                if (p.row != refRow) allSameRow = false;
                if (p.col != refCol) allSameCol = false;
            }
        }

        const char* shapeName = "?";
        if (allSameRow)        shapeName = "H-LINE";
        else if (allSameCol)   shapeName = "V-LINE";
        else                   shapeName = "L/T/CROSS";

        CCLOG("[GameScene]   Group[%zu]: %d cells, shape=%s, elemType=%d",
              gi, uniqueCount, shapeName, (int)mg.elemType);
    }

    // ---- 逐个道具打印 ----
    for (size_t si = 0; si < m_lastMatchResult.specials.size(); ++si) {
        const auto& sg = m_lastMatchResult.specials[si];
        const char* specialName = "?";
        switch (sg.type) {
        case SpecialType::STRIPED_ROCKET_H: specialName = "ROCKET_H"; break;
        case SpecialType::STRIPED_ROCKET_V: specialName = "ROCKET_V"; break;
        case SpecialType::BOOM_BOMB:        specialName = "BOOM_BOMB"; break;
        case SpecialType::PROPELLER:        specialName = "PROPELLER"; break;
        case SpecialType::RAINBOW_BALL:     specialName = "RAINBOW";   break;
        default:                            specialName = "NONE";      break;
        }
        CCLOG("[GameScene]   Special[%zu]: %s at center(%d,%d)",
              si, specialName, sg.pos.row, sg.pos.col);
    }
    // 根据最大匹配组大小播放音效
    {
        int32_t maxMatchSize = 3;
        for (const auto& mg : m_lastMatchResult.mergedGroups) {
            int32_t sz = mg.uniqueCellCount();
            if (sz > maxMatchSize) maxMatchSize = sz;
        }
        AudioManager::playMatch(maxMatchSize);
    }
    CCLOG("[GameScene] ========================================");

    setState(GameState::ANIMATING);

    // 清除上一次特效残留，防止黑色残影
    m_boardRenderer.clearEffects();

    // 收集受影响格子
    std::vector<Position> allAffected;
    for (const auto& group : m_lastMatchResult.mergedGroups) {
        for (const auto& pos : group.cells) {
            allAffected.push_back(pos);
        }
    }

    MatchResult capturedResult = m_lastMatchResult;

    CCLOG("[GameScene] Playing elimination animation for %zu cells...",
          allAffected.size());

    m_boardRenderer.playEliminateAnimation(allAffected, [this, capturedResult]() {
        // ★ 先检测匹配组中的特殊道具（清除前提取 specialType）
        std::vector<std::pair<Position, SpecialType>> chainedSpecials;
        for (const auto& group : capturedResult.mergedGroups) {
            for (const auto& pos : group.cells) {
                const GridCell& cell = m_boardManager.getCell(pos);
                if (cell.hasObstacle) continue;
                if (cell.specialType != SpecialType::NONE) {
                    chainedSpecials.emplace_back(pos, cell.specialType);
                }
            }
        }

        // 消除匹配格子
        for (const auto& group : capturedResult.mergedGroups) {
            for (const auto& pos : group.cells) {
                if (m_boardManager.getCell(pos).hasObstacle) continue;
                m_boardManager.clearCellAt(pos);
            }
        }

        // ★ 链式激活被匹配波及的特殊道具（彩虹球等）
        for (const auto& item : chainedSpecials) {
            CCLOG("[GameScene] Chain-activating special type=%d at (%d,%d)",
                  (int)item.second, item.first.row, item.first.col);
            m_specialItemManager.activateSingle(m_boardManager, item.first, item.second);
        }

        // ★ 规则2：生成道具时的"冲击波"波及消除
        if (!capturedResult.specials.empty()) {
            std::vector<Position> shockwaveSuitcases;
            static constexpr int32_t ADJ_DR[4] = {-1, 1, 0, 0};
            static constexpr int32_t ADJ_DC[4] = {0, 0, -1, 1};
            auto addAdjacent = [&](const Position& center) {
                for (int32_t d = 0; d < 4; ++d) {
                    Position adj{center.row + ADJ_DR[d], center.col + ADJ_DC[d]};
                    if (!m_boardManager.isValid(adj)) continue;
                    if (m_boardManager.getCell(adj).hasObstacle) {
                        bool dup = false;
                        for (const auto& s : shockwaveSuitcases)
                            if (s == adj) { dup = true; break; }
                        if (!dup) shockwaveSuitcases.push_back(adj);
                    }
                }
            };
            for (const auto& group : capturedResult.mergedGroups)
                for (const auto& pos : group.cells) addAdjacent(pos);
            for (const auto& sg : capturedResult.specials) addAdjacent(sg.pos);
            if (!shockwaveSuitcases.empty()) {
                CCLOG("[GameScene] Shockwave destroyed %zu suitcases", shockwaveSuitcases.size());
                for (const auto& s : shockwaveSuitcases)
                    m_boardManager.destroyObstacleAt(s);
            }
        }

        // 放置道具
        std::vector<Position> propellersToAutoActivate;
        for (size_t i = 0; i < capturedResult.specials.size(); ++i) {
            const auto& sg = capturedResult.specials[i];
            ElementType color = ElementType::GREEN_APPLE;
            if (i < capturedResult.mergedGroups.size())
                color = capturedResult.mergedGroups[i].elemType;
            GridCell sc;
            sc.isEmpty = false; sc.hasObstacle = false;
            sc.elemType = color; sc.specialType = sg.type;
            m_boardManager.setCell(sg.pos, sc);
            CCLOG("[GameScene] Special %d generated at (%d,%d)", (int)sg.type, sg.pos.row, sg.pos.col);
            if (sg.type == SpecialType::PROPELLER)
                propellersToAutoActivate.push_back(sg.pos);
        }

        // 刷新渲染
        for (const auto& sg : capturedResult.specials)
            m_boardRenderer.updateCell(m_boardManager, sg.pos);
        updateSuitcaseLabel();

        // ★ 螺旋桨延迟0.5s自动激活
        for (const auto& propPos : propellersToAutoActivate) {
            CCLOG("[GameScene] Propeller at (%d,%d) auto-activate in 0.5s", propPos.row, propPos.col);
            auto* delay = cocos2d::DelayTime::create(0.5f);
            auto* activate = cocos2d::CallFunc::create([this, propPos]() {
                if (m_boardManager.getCell(propPos).specialType == SpecialType::PROPELLER)
                    this->onSpecialActivate(propPos);
            });
            this->runAction(cocos2d::Sequence::create(delay, activate, nullptr));
        }

        // ★ 总是执行重力（螺旋桨自动激活通过独立 runAction 触发）
        scheduleNext([this]() { processGravity(); });
    });
}

// ============================================================================
// 重力下落
// ============================================================================

void GameScene::processGravity() {
    setState(GameState::GRAVITY);
    m_lastGravityResult = m_gravityEngine.execute(m_boardManager);

    CCLOG("[GameScene] Gravity: %d falls, %d fills",
          (int)m_lastGravityResult.fallActions.size(),
          (int)m_lastGravityResult.fillActions.size());

    if (!m_lastGravityResult.boardChanged) {
        scheduleNext([this]() { checkChainOrDone(); });
        return;
    }

    GravityResult capturedGravity = m_lastGravityResult;

    m_boardRenderer.playFallAnimation(capturedGravity.fallActions, [this, capturedGravity]() {
        for (const auto& fa : capturedGravity.fallActions)
            m_boardRenderer.updateCell(m_boardManager, fa.dst);
        scheduleNext([this]() { processFill(); });
    });
}

// ============================================================================
// 顶部填充
// ============================================================================

void GameScene::processFill() {
    setState(GameState::FILLING);

    if (m_lastGravityResult.fillActions.empty()) {
        scheduleNext([this]() { checkChainOrDone(); });
        return;
    }

    GravityResult capturedGravity = m_lastGravityResult;

    m_boardRenderer.playFillAnimation(capturedGravity.fillActions, [this]() {
        scheduleNext([this]() { checkChainOrDone(); });
    });
}

// ============================================================================
// 连锁检测 / 通关
// ============================================================================

void GameScene::checkChainOrDone() {
    setState(GameState::CHECKING);

    int32_t remaining = m_boardManager.getRemainingSuitcaseCount();
    updateSuitcaseLabel();
    CCLOG("[GameScene] Suitcases remaining: %d (chain #%d)", remaining, m_chainCount);

    if (remaining == 0) {
        onWin();
        return;
    }

    // 检测连锁
    MatchResult chainResult = m_matchEngine.findMatches(m_boardManager);

    if (chainResult.hasMatch) {
        CCLOG("[GameScene] Chain reaction detected!");
        m_lastMatchResult = chainResult;
        scheduleNext([this]() { processMatches(); });
        return;
    }

    // 无连锁 → 回到空闲，恢复输入
    m_chainCount = 0;
    m_boardRenderer.clearEffects();  // 清除残留特效
    setState(GameState::IDLE);
    m_inputHandler.setEnabled(true);
    CCLOG("[GameScene] Turn complete. Waiting for input.");
}

// ============================================================================
// 通关结算
// ============================================================================

void GameScene::onWin() {
    setState(GameState::WIN);
    m_inputHandler.setEnabled(false);
    AudioManager::playWin();
    CCLOG("[GameScene] YOU WIN! All suitcases cleared!");

    auto visibleSize = cocos2d::Director::getInstance()->getVisibleSize();
    float screenW = visibleSize.width;
    float screenH = visibleSize.height;
    auto center = cocos2d::Vec2(screenW * 0.5f, screenH * 0.5f);

    // ================================================================
    // 7步结算序列
    // ================================================================

    // 步骤 2: 延迟 1.0 秒
    auto* step2_delay = cocos2d::DelayTime::create(1.0f);

    // 步骤 3: 棋盘淡出 (0.5s)
    auto* step3_fadeBoard = cocos2d::CallFunc::create([this]() {
        for (int32_t r = 0; r < BoardManager::BOARD_ROWS; ++r) {
            for (int32_t c = 0; c < BoardManager::BOARD_COLS; ++c) {
                cocos2d::Sprite* sprite = m_boardRenderer.getCellSprite(Position{r, c});
                if (sprite) sprite->runAction(cocos2d::FadeOut::create(0.5f));
            }
        }
        // 顶部UI淡出
        if (m_suitcaseLabel) m_suitcaseLabel->runAction(cocos2d::FadeOut::create(0.5f));
        if (m_stepLabel)     m_stepLabel->runAction(cocos2d::FadeOut::create(0.5f));
    });

    // 步骤 4: 剧情图渐显 (1.0s)
    auto* step4_showStory = cocos2d::CallFunc::create([this, center, screenW, screenH]() {
        m_endingSprite = cocos2d::Sprite::create("goal_ministory1.png");
        if (m_endingSprite) {
            m_endingSprite->setPosition(center.x, screenH * 0.55f);
            m_endingSprite->setOpacity(0);
            float sw = m_endingSprite->getContentSize().width;
            float sh = m_endingSprite->getContentSize().height;
            if (sw > 0 && sh > 0) {
                float maxW = screenW * 0.85f;
                float maxH = screenH * 0.50f;
                float scale = std::min(maxW / sw, maxH / sh);
                m_endingSprite->setScale(scale);
            }
            this->addChild(m_endingSprite, 200);
            m_endingSprite->runAction(cocos2d::FadeIn::create(1.0f));
        }
    });

    // 步骤 5: "Great!" 弹性弹出 + 步骤6: 金色光圈 + 步骤7: 星星
    auto* step5_great = cocos2d::CallFunc::create([this, center, screenW, screenH]() {
        // --- "Great!" 文字 (弹性弹出) ---
        auto* label = cocos2d::Label::createWithSystemFont("Great!", "Arial", 72);
        if (label) {
            label->setPosition(center.x, center.y * 0.35f);
            label->setTextColor(cocos2d::Color4B(255, 215, 0, 255));
            label->setScale(0.1f);
            this->addChild(label, 400);
            auto* pop = cocos2d::EaseElasticOut::create(
                cocos2d::ScaleTo::create(0.8f, 1.0f));
            label->runAction(pop);
        }

        // --- 金色光圈脉冲 (DrawNode) ---
        auto* glowNode = cocos2d::DrawNode::create();
        this->addChild(glowNode, 250);
        float ringRadius = 120.0f;
        cocos2d::Vec2 ringCenter(center.x, center.y * 0.50f);
        // 多层圆环
        for (int32_t i = 0; i < 3; ++i) {
            float r = ringRadius * (1.0f + 0.3f * i);
            glowNode->drawCircle(ringCenter, r, 0.0f, 48, false,
                cocos2d::Color4F(1.0f, 0.84f, 0.15f, 0.35f - 0.08f * i));
        }
        // 脉冲缩放动画
        auto* glowScale = cocos2d::Sequence::create(
            cocos2d::ScaleTo::create(0.6f, 1.3f),
            cocos2d::ScaleTo::create(0.6f, 1.0f),
            nullptr);
        auto* glowRepeat = cocos2d::Repeat::create(glowScale, 3);
        auto* glowFade = cocos2d::FadeOut::create(1.0f);
        auto* glowClean = cocos2d::RemoveSelf::create();
        glowNode->runAction(cocos2d::Sequence::create(
            cocos2d::Spawn::create(glowRepeat,
                cocos2d::Sequence::create(cocos2d::DelayTime::create(2.5f), glowFade, nullptr),
                nullptr),
            glowClean, nullptr));

        // --- 星星粒子（从底部向上飘散） ---
        auto* starNode = cocos2d::Node::create();
        this->addChild(starNode, 350);
        constexpr int32_t STAR_COUNT = 45;
        for (int32_t i = 0; i < STAR_COUNT; ++i) {
            auto* star = cocos2d::DrawNode::create();
            if (!star) continue;
            float size = 6.0f + (i % 4) * 3.0f;
            // 五角星近似（4个三角形拼成星形 → 简化：十字+交叉线）
            float hs = size * 0.5f;
            cocos2d::Vec2 verts[8] = {
                {0, size}, {hs*0.4f, hs*0.4f}, {size, 0}, {hs*0.4f, -hs*0.4f},
                {0, -size}, {-hs*0.4f, -hs*0.4f}, {-size, 0}, {-hs*0.4f, hs*0.4f}
            };
            star->drawPoly(verts, 8, true,
                cocos2d::Color4F(1.0f, 0.92f, 0.4f, 0.9f));

            float x = static_cast<float>(rand() % static_cast<int32_t>(screenW));
            float y = -30.0f - static_cast<float>(rand() % 100);
            star->setPosition(x, y);
            star->setScale(0.3f + (rand() % 70) / 100.0f);
            starNode->addChild(star);

            float duration = 2.0f + (rand() % 150) / 100.0f;
            float targetY = screenH + 40.0f + static_cast<float>(rand() % 200);
            auto* move = cocos2d::MoveTo::create(duration, cocos2d::Vec2(x, targetY));
            auto* fadeIn = cocos2d::FadeIn::create(0.3f);
            auto* fadeOut = cocos2d::FadeOut::create(duration * 0.6f);
            star->runAction(cocos2d::Sequence::create(
                cocos2d::Spawn::create(move,
                    cocos2d::Sequence::create(
                        cocos2d::DelayTime::create(duration * 0.25f),
                        fadeIn,
                        cocos2d::DelayTime::create(duration * 0.15f),
                        fadeOut, nullptr),
                    nullptr),
                cocos2d::RemoveSelf::create(), nullptr));
        }
        // 4s后清理星星容器
        auto* starClean = cocos2d::Sequence::create(
            cocos2d::DelayTime::create(4.0f),
            cocos2d::RemoveSelf::create(), nullptr);
        starNode->runAction(starClean);
    });

    // 串联全部步骤
    auto* seq = cocos2d::Sequence::create(
        step2_delay, step3_fadeBoard, step4_showStory, step5_great, nullptr);
    this->runAction(seq);
}

// ============================================================================
// 顶部 UI
// ============================================================================

void GameScene::createTopUI() {
    auto visibleSize = cocos2d::Director::getInstance()->getVisibleSize();

    // 背景板（半透明深色条，置于屏幕顶部）
    auto* bg = cocos2d::DrawNode::create();
    if (bg) {
        cocos2d::Vec2 bl(0, visibleSize.height - 100);
        cocos2d::Vec2 tr(visibleSize.width, visibleSize.height);
        bg->drawSolidRect(bl, tr, cocos2d::Color4F(0.05f, 0.05f, 0.12f, 0.9f));
        this->addChild(bg, 400);
    }

    // 左侧：行李箱计数
    m_suitcaseLabel = cocos2d::Label::createWithSystemFont(
        "Suitcases: 33", "Arial", 26);
    if (m_suitcaseLabel) {
        m_suitcaseLabel->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
        m_suitcaseLabel->setPosition(20.0f, visibleSize.height - 50.0f);
        m_suitcaseLabel->setTextColor(cocos2d::Color4B(255, 200, 100, 255));
        this->addChild(m_suitcaseLabel, 500);
    }

    // 右侧：步数
    m_stepLabel = cocos2d::Label::createWithSystemFont("30", "Arial", 26);
    if (m_stepLabel) {
        m_stepLabel->setAnchorPoint(cocos2d::Vec2(1.0f, 0.5f));
        m_stepLabel->setPosition(visibleSize.width - 20.0f, visibleSize.height - 50.0f);
        m_stepLabel->setTextColor(cocos2d::Color4B(180, 220, 255, 255));
        this->addChild(m_stepLabel, 500);
    }

}

void GameScene::updateSuitcaseLabel() {
    if (!m_suitcaseLabel) return;
    int32_t count = m_boardManager.getRemainingSuitcaseCount();
    m_suitcaseLabel->setString("Suitcases: " + std::to_string(count));
}
