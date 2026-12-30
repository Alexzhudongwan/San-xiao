// ============================================================================
// Home Coming: Candy Master — 棋盘渲染器 实现
// 坐标：严格遵循 Cocos2d-x 左下角原点 (0,0) 规则
// ============================================================================

#include "BoardRenderer.h"
#include <algorithm>
#include <cmath>
#include <memory>

// ============================================================================
// 构造 / 析构
// ============================================================================

BoardRenderer::BoardRenderer() {
    for (int32_t r = 0; r < BoardManager::BOARD_ROWS; ++r)
        for (int32_t c = 0; c < BoardManager::BOARD_COLS; ++c)
            m_cellSprites[r][c] = nullptr;
}

BoardRenderer::~BoardRenderer() {
    clearAllSprites();
}

// ============================================================================
// 初始化
// ============================================================================

bool BoardRenderer::init(cocos2d::Node* parent, float screenWidth, float screenHeight) {
    if (parent == nullptr) return false;

    m_parent = parent;

    // 棋盘水平居中
    m_boardOriginX = (screenWidth - BoardManager::BOARD_COLS * CELL_SIZE) * 0.5f;

    // 棋盘顶边距屏幕顶部 BOARD_TOP_MARGIN px
    // Cocos2d-x 左下角原点，屏幕顶部 Y = screenHeight
    m_boardOriginY = screenHeight - BOARD_TOP_MARGIN;

    // 预创建精灵池
    m_spritePool.prewarmAll();

    // 特效绘制节点（置于精灵层之上）
    m_effectNode = cocos2d::DrawNode::create();
    if (m_effectNode != nullptr)
        m_parent->addChild(m_effectNode, 100);

    // 棋盘底板节点
    m_bgNode = cocos2d::Node::create();
    if (m_bgNode != nullptr)
        m_parent->addChild(m_bgNode, -10);

    // 立即绘制背景
    redrawBoardBackground();

    return true;
}

// ============================================================================
// 棋盘背景
// ============================================================================

void BoardRenderer::redrawBoardBackground() {
    if (m_bgNode == nullptr) return;
    m_bgNode->removeAllChildren();

    auto* bg = cocos2d::DrawNode::create();
    if (bg == nullptr) return;

    const float boardW = getBoardWidthPx();
    const float boardH = getBoardHeightPx();

    // Cocos2d-x 系：origin = 棋盘左下角，dest = 棋盘右上角
    cocos2d::Vec2 bl(m_boardOriginX, m_boardOriginY - boardH);
    cocos2d::Vec2 tr(m_boardOriginX + boardW, m_boardOriginY);

    // 半透明深色底板
    bg->drawSolidRect(bl, tr,
        cocos2d::Color4F(0.04f, 0.04f, 0.10f, 0.88f));

    // 网格线（水平线，row 从顶到底）
    for (int32_t r = 0; r <= BoardManager::BOARD_ROWS; ++r) {
        float y = m_boardOriginY - static_cast<float>(r) * CELL_SIZE;
        bg->drawLine(cocos2d::Vec2(m_boardOriginX, y),
                     cocos2d::Vec2(m_boardOriginX + boardW, y),
                     cocos2d::Color4F(0.25f, 0.25f, 0.35f, 0.6f));
    }
    // 网格线（垂直线）
    for (int32_t c = 0; c <= BoardManager::BOARD_COLS; ++c) {
        float x = m_boardOriginX + static_cast<float>(c) * CELL_SIZE;
        bg->drawLine(cocos2d::Vec2(x, m_boardOriginY),
                     cocos2d::Vec2(x, m_boardOriginY - boardH),
                     cocos2d::Color4F(0.25f, 0.25f, 0.35f, 0.6f));
    }

    m_bgNode->addChild(bg);
}

void BoardRenderer::createBoardBackground() {
    redrawBoardBackground();
}

// ============================================================================
// 坐标转换（严格 Cocos2d-x 左下角原点）
//
// 棋盘坐标系约定：
//   - (row=0, col=0) = 棋盘左上角第一个格子
//   - row 向下递增，col 向右递增
//   - m_boardOrigin = 棋盘左上角在 Cocos2d-x 系中的坐标
//
//   gridToScreen(row, col):
//     x = originX + col * CELL_SIZE + CELL_SIZE/2    （格子中心 X）
//     y = originY - row * CELL_SIZE - CELL_SIZE/2    （格子中心 Y，向下递减）
//
//   screenToGrid(x, y):
//     col = floor((x - originX) / CELL_SIZE)
//     row = floor((originY - y) / CELL_SIZE)
// ============================================================================

cocos2d::Vec2 BoardRenderer::gridToScreen(int32_t row, int32_t col) const {
    float x = m_boardOriginX + static_cast<float>(col) * CELL_SIZE + CELL_SIZE * 0.5f;
    float y = m_boardOriginY - static_cast<float>(row) * CELL_SIZE - CELL_SIZE * 0.5f;
    return cocos2d::Vec2(x, y);
}

Position BoardRenderer::screenToGrid(const cocos2d::Vec2& screenPos) const {
    float colFloat = (screenPos.x - m_boardOriginX) / CELL_SIZE;
    float rowFloat = (m_boardOriginY - screenPos.y) / CELL_SIZE;

    int32_t col = static_cast<int32_t>(std::floor(colFloat));
    int32_t row = static_cast<int32_t>(std::floor(rowFloat));

    return Position{row, col};
}

bool BoardRenderer::isPointOnBoard(const cocos2d::Vec2& screenPos) const {
    float boardW = getBoardWidthPx();
    float boardH = getBoardHeightPx();
    float boardBottom = m_boardOriginY - boardH;

    return screenPos.x >= m_boardOriginX &&
           screenPos.x <  m_boardOriginX + boardW &&
           screenPos.y >= boardBottom &&
           screenPos.y <  m_boardOriginY;
}

// ============================================================================
// 精灵管理
// ============================================================================

cocos2d::Sprite* BoardRenderer::ensureSpriteForCell(const GridCell& cell,
                                                     const Position& pos) {
    // 边界校验
    if (pos.row < 0 || pos.row >= BoardManager::BOARD_ROWS ||
        pos.col < 0 || pos.col >= BoardManager::BOARD_COLS) {
        return nullptr;
    }

    cocos2d::Sprite* existing = m_cellSprites[pos.row][pos.col];

    // 空格子（非障碍物）→ 移除精灵
    if (cell.isEmpty && !cell.hasObstacle) {
        if (existing != nullptr) removeSpriteAt(pos);
        return nullptr;
    }

    // 判断应显示的精灵类型
    bool needObstacle = cell.hasObstacle;
    bool needSpecial  = (cell.specialType != SpecialType::NONE) && !needObstacle;
    bool needElement  = (!cell.isEmpty) && !needObstacle && !needSpecial;

    cocos2d::Sprite* desired = nullptr;
    int32_t zOrder = 5;

    if (needObstacle) {
        if (existing != nullptr && existing->getTag() == -1)
            return existing;
        removeSpriteAt(pos);
        desired = m_spritePool.acquireObstacle();
        zOrder  = 3;
    } else if (needSpecial) {
        if (existing != nullptr && existing->getTag() == static_cast<int>(cell.specialType))
            return existing;
        removeSpriteAt(pos);
        desired = m_spritePool.acquireSpecial(cell.specialType);
        zOrder  = 7;
    } else if (needElement) {
        if (existing != nullptr && existing->getTag() == static_cast<int>(cell.elemType))
            return existing;
        removeSpriteAt(pos);
        desired = m_spritePool.acquireElement(cell.elemType);
        zOrder  = 5;
    } else {
        removeSpriteAt(pos);
        return nullptr;
    }

    if (desired == nullptr || m_parent == nullptr)
        return nullptr;

    // ★ 重置精灵全部渲染状态（池回收的精灵可能残留颜色/透明度）
    desired->setColor(cocos2d::Color3B(255, 255, 255));
    desired->setOpacity(255);
    desired->stopAllActions();

    // 统一定位到格子中心
    cocos2d::Vec2 center = gridToScreen(pos.row, pos.col);
    desired->setPosition(center);
    desired->setVisible(true);

    // 等比缩放到 CELL_SIZE × CELL_SIZE
    float spriteW = desired->getContentSize().width;
    float spriteH = desired->getContentSize().height;
    if (spriteW > 0.0f && spriteH > 0.0f) {
        float scale = std::min(CELL_SIZE / spriteW, CELL_SIZE / spriteH);
        desired->setScale(scale);
    } else {
        desired->setScale(1.0f);
    }

    m_parent->addChild(desired, zOrder);
    m_cellSprites[pos.row][pos.col] = desired;

    return desired;
}

void BoardRenderer::removeSpriteAt(const Position& pos) {
    if (pos.row < 0 || pos.row >= BoardManager::BOARD_ROWS ||
        pos.col < 0 || pos.col >= BoardManager::BOARD_COLS) {
        return;
    }

    cocos2d::Sprite* sprite = m_cellSprites[pos.row][pos.col];
    if (sprite == nullptr) return;

    int32_t tag = sprite->getTag();
    if (tag == -1) {
        m_spritePool.recycleObstacle(sprite);
    } else if (tag >= static_cast<int32_t>(SpecialType::STRIPED_ROCKET_H) &&
               tag <= static_cast<int32_t>(SpecialType::RAINBOW_BALL)) {
        m_spritePool.recycleSpecial(static_cast<SpecialType>(tag), sprite);
    } else if (tag >= static_cast<int32_t>(ElementType::GREEN_APPLE) &&
               tag <= static_cast<int32_t>(ElementType::YELLOW_BELL)) {
        m_spritePool.recycleElement(static_cast<ElementType>(tag), sprite);
    } else {
        sprite->setVisible(false);
        sprite->stopAllActions();
        sprite->removeFromParent();
    }

    m_cellSprites[pos.row][pos.col] = nullptr;
}

// ============================================================================
// 全量渲染
// ============================================================================

void BoardRenderer::renderFull(BoardManager& board) {
    for (int32_t row = 0; row < BoardManager::BOARD_ROWS; ++row) {
        for (int32_t col = 0; col < BoardManager::BOARD_COLS; ++col) {
            const GridCell& cell = board.getCell(row, col);
            cocos2d::Sprite* sprite = ensureSpriteForCell(cell, Position{row, col});
            if (sprite != nullptr) {
                if (cell.hasObstacle)
                    sprite->setTag(-1);
                else if (cell.specialType != SpecialType::NONE)
                    sprite->setTag(static_cast<int>(cell.specialType));
                else
                    sprite->setTag(static_cast<int>(cell.elemType));
            }
        }
    }
}

// ============================================================================
// 增量更新
// ============================================================================

void BoardRenderer::updateCell(BoardManager& board, const Position& pos) {
    if (!board.isValid(pos)) return;
    const GridCell& cell = board.getCell(pos);
    cocos2d::Sprite* sprite = ensureSpriteForCell(cell, pos);
    if (sprite != nullptr) {
        if (cell.hasObstacle)
            sprite->setTag(-1);
        else if (cell.specialType != SpecialType::NONE)
            sprite->setTag(static_cast<int>(cell.specialType));
        else
            sprite->setTag(static_cast<int>(cell.elemType));
    }
}

// ============================================================================
// 清除全部
// ============================================================================

void BoardRenderer::clearAllSprites() {
    for (int32_t r = 0; r < BoardManager::BOARD_ROWS; ++r)
        for (int32_t c = 0; c < BoardManager::BOARD_COLS; ++c)
            removeSpriteAt(Position{r, c});
    m_spritePool.clearAll();
}

// ============================================================================
// 精灵访问
// ============================================================================

cocos2d::Sprite* BoardRenderer::getCellSprite(const Position& pos) const {
    if (pos.row < 0 || pos.row >= BoardManager::BOARD_ROWS ||
        pos.col < 0 || pos.col >= BoardManager::BOARD_COLS)
        return nullptr;
    return m_cellSprites[pos.row][pos.col];
}

void BoardRenderer::setCellHighlight(const Position& pos, bool highlight) {
    cocos2d::Sprite* sprite = getCellSprite(pos);
    if (sprite == nullptr) return;
    if (highlight) {
        sprite->setScale(sprite->getScale() * 1.15f);
        sprite->setColor(cocos2d::Color3B(255, 255, 180));
    } else {
        float spriteW = sprite->getContentSize().width;
        float spriteH = sprite->getContentSize().height;
        if (spriteW > 0.0f && spriteH > 0.0f) {
            float scale = std::min(CELL_SIZE / spriteW, CELL_SIZE / spriteH);
            sprite->setScale(scale);
        } else {
            sprite->setScale(1.0f);
        }
        sprite->setColor(cocos2d::Color3B(255, 255, 255));
    }
}

void BoardRenderer::clearAllHighlights() {
    for (int32_t r = 0; r < BoardManager::BOARD_ROWS; ++r)
        for (int32_t c = 0; c < BoardManager::BOARD_COLS; ++c)
            setCellHighlight(Position{r, c}, false);
}

void BoardRenderer::clearEffects() {
    if (m_effectNode != nullptr) {
        m_effectNode->clear();
    }
}

// ============================================================================
// 动画 — 交换
// ============================================================================

void BoardRenderer::playSwapAnimation(const Position& a, const Position& b,
                                       std::function<void()> onComplete) {
    // 边界校验
    if (a.row < 0 || a.row >= BoardManager::BOARD_ROWS || a.col < 0 || a.col >= BoardManager::BOARD_COLS ||
        b.row < 0 || b.row >= BoardManager::BOARD_ROWS || b.col < 0 || b.col >= BoardManager::BOARD_COLS) {
        if (onComplete) onComplete();
        return;
    }

    cocos2d::Sprite* spriteA = m_cellSprites[a.row][a.col];
    cocos2d::Sprite* spriteB = m_cellSprites[b.row][b.col];
    if (spriteA == nullptr || spriteB == nullptr) {
        if (onComplete) onComplete();
        return;
    }

    cocos2d::Vec2 posA = gridToScreen(a.row, a.col);
    cocos2d::Vec2 posB = gridToScreen(b.row, b.col);

    std::swap(m_cellSprites[a.row][a.col], m_cellSprites[b.row][b.col]);

    float sA = spriteA->getScale();
    float sB = spriteB->getScale();

    // ★ 果冻交换：拉扯(0.10s) → 弹滑(0.18s) → 回弹(0.12s)
    auto makeJelly = [](cocos2d::Sprite* sp, float orig, const cocos2d::Vec2& tgt) {
        cocos2d::Vec2 from = sp->getPosition();
        cocos2d::Vec2 dir = tgt - from;
        // 拉扯阶段移动30%路程
        cocos2d::Vec2 pullTo = from + dir * 0.30f;

        // ① 拉扯：拉伸1.18×/压缩0.85× + 移动30%路程
        auto* pull = cocos2d::Spawn::create(
            cocos2d::ScaleTo::create(0.10f, orig * 1.18f, orig * 0.85f),
            cocos2d::MoveTo::create(0.10f, pullTo),
            nullptr);
        // ② 弹滑：弹性滑完剩余70%
        auto* slide = cocos2d::EaseElasticOut::create(
            cocos2d::MoveTo::create(0.18f, tgt), 0.45f);
        // ③ 回弹：弹性恢复比例
        auto* bounce = cocos2d::EaseElasticOut::create(
            cocos2d::ScaleTo::create(0.12f, orig), 0.4f);
        return cocos2d::Sequence::create(pull, slide, bounce, nullptr);
    };

    spriteA->runAction(makeJelly(spriteA, sA, posB));
    auto* actB = makeJelly(spriteB, sB, posA);

    if (onComplete) {
        spriteB->runAction(cocos2d::Sequence::create(actB,
            cocos2d::CallFunc::create(onComplete), nullptr));
    } else {
        spriteB->runAction(actB);
    }
}

// ============================================================================
// 动画 — 消除
// ============================================================================

void BoardRenderer::playEliminateAnimation(const std::vector<Position>& cells,
                                            std::function<void()> onComplete) {
    if (cells.empty()) { if (onComplete) onComplete(); return; }

    auto pCompleted = std::make_shared<int32_t>(0);
    int32_t total = static_cast<int32_t>(cells.size());

    auto onOneDone = [pCompleted, total, onComplete]() {
        ++(*pCompleted);
        if (*pCompleted >= total && onComplete) onComplete();
    };

    for (const auto& pos : cells) {
        if (pos.row < 0 || pos.row >= BoardManager::BOARD_ROWS ||
            pos.col < 0 || pos.col >= BoardManager::BOARD_COLS) {
            onOneDone();
            continue;
        }

        cocos2d::Sprite* sprite = m_cellSprites[pos.row][pos.col];
        if (sprite == nullptr) { onOneDone(); continue; }

        bool isNormal = (sprite->getTag() >= 1 && sprite->getTag() <= 4);
        float origScale = sprite->getScale();

        cocos2d::FiniteTimeAction* anim = nullptr;
        if (isNormal) {
            // ★ 果冻消除：膨胀软化后淡出 (0.06s放大→0.14s收缩)
            float bs = origScale;
            auto* expand  = cocos2d::Spawn::create(
                cocos2d::EaseOut::create(cocos2d::ScaleTo::create(0.06f, bs * 1.2f), 2.0f),
                cocos2d::FadeTo::create(0.06f, 128),
                nullptr);
            auto* dissolve = cocos2d::Spawn::create(
                cocos2d::EaseIn::create(cocos2d::ScaleTo::create(0.14f, bs * 0.8f), 2.0f),
                cocos2d::FadeOut::create(0.14f),
                nullptr);
            anim = cocos2d::Sequence::create(expand, dissolve, nullptr);
        } else {
            // 道具/障碍物：快速缩放消失
            anim = cocos2d::Spawn::create(
                cocos2d::ScaleTo::create(0.2f, 0.0f),
                cocos2d::FadeOut::create(0.2f),
                nullptr);
        }

        auto* cb = cocos2d::CallFunc::create([this, pos, onOneDone]() {
            this->removeSpriteAt(pos);
            onOneDone();
        });
        sprite->runAction(cocos2d::Sequence::create(anim, cb, nullptr));
    }
}

// ============================================================================
// 动画 — 重力下落
// ============================================================================

void BoardRenderer::playFallAnimation(const std::vector<FallAction>& falls,
                                       std::function<void()> onComplete) {
    if (falls.empty()) { if (onComplete) onComplete(); return; }

    float maxDuration = 0.0f;
    for (const auto& fa : falls) {
        if (fa.src.row < 0 || fa.src.row >= BoardManager::BOARD_ROWS ||
            fa.src.col < 0 || fa.src.col >= BoardManager::BOARD_COLS ||
            fa.dst.row < 0 || fa.dst.row >= BoardManager::BOARD_ROWS ||
            fa.dst.col < 0 || fa.dst.col >= BoardManager::BOARD_COLS) {
            continue;
        }

        cocos2d::Sprite* sprite = m_cellSprites[fa.src.row][fa.src.col];
        if (sprite == nullptr) continue;

        float duration = static_cast<float>(fa.fallDistance) *
                         GravityResult::SINGLE_CELL_FALL_SEC;
        if (duration > maxDuration) maxDuration = duration;

        cocos2d::Vec2 targetPos = gridToScreen(fa.dst.row, fa.dst.col);

        // ★ 先清理目标位置的残留精灵（防止孤儿精灵泄漏）
        cocos2d::Sprite* dstOrphan = m_cellSprites[fa.dst.row][fa.dst.col];
        if (dstOrphan != nullptr && dstOrphan != sprite) {
            dstOrphan->stopAllActions();
            dstOrphan->removeFromParent();
        }

        m_cellSprites[fa.src.row][fa.src.col] = nullptr;
        m_cellSprites[fa.dst.row][fa.dst.col] = sprite;

        auto* move = cocos2d::MoveTo::create(duration, targetPos);
        auto* ease = cocos2d::EaseIn::create(move, 2.0f);
        sprite->runAction(ease);
    }

    if (onComplete) {
        auto* seq = cocos2d::Sequence::create(
            cocos2d::DelayTime::create(maxDuration),
            cocos2d::CallFunc::create(onComplete), nullptr);
        if (m_parent != nullptr) m_parent->runAction(seq);
        else onComplete();
    }
}

// ============================================================================
// 动画 — 顶部填充
// ============================================================================

void BoardRenderer::playFillAnimation(const std::vector<FillAction>& fills,
                                       std::function<void()> onComplete) {
    if (fills.empty()) { if (onComplete) onComplete(); return; }

    float maxDuration = 0.0f;
    for (const auto& fa : fills) {
        if (fa.target.row < 0 || fa.target.row >= BoardManager::BOARD_ROWS ||
            fa.target.col < 0 || fa.target.col >= BoardManager::BOARD_COLS) {
            continue;
        }

        int32_t row = fa.target.row;
        int32_t col = fa.target.col;

        // ★ 先清理目标位置上的残留精灵（上一次循环遗留的孤儿精灵）
        cocos2d::Sprite* orphan = m_cellSprites[row][col];
        if (orphan != nullptr) {
            orphan->stopAllActions();
            orphan->removeFromParent();
            m_cellSprites[row][col] = nullptr;
        }

        cocos2d::Sprite* sprite = m_spritePool.acquireElement(fa.elemType);
        if (sprite == nullptr) continue;

        // ★ 重置渲染状态
        sprite->setColor(cocos2d::Color3B(255, 255, 255));
        sprite->setOpacity(255);
        sprite->stopAllActions();

        // ★ 写入精灵表 BEFORE 动画开始（防止动画期间其他代码找不到精灵）
        m_cellSprites[row][col] = sprite;

        cocos2d::Vec2 targetPos = gridToScreen(row, col);
        // 生成位置：棋盘上方 offset 格（即高于 m_boardOriginY）
        float startY = m_boardOriginY + static_cast<float>(fa.offset) * CELL_SIZE;
        sprite->setPosition(targetPos.x, startY);
        sprite->setVisible(true);
        sprite->setTag(static_cast<int>(fa.elemType));

        float sw = sprite->getContentSize().width;
        float sh = sprite->getContentSize().height;
        if (sw > 0.0f && sh > 0.0f)
            sprite->setScale(std::min(CELL_SIZE / sw, CELL_SIZE / sh));

        if (m_parent == nullptr) {
            m_cellSprites[row][col] = nullptr;
            continue;
        }
        m_parent->addChild(sprite, 5);

        float duration = static_cast<float>(fa.offset) *
                         GravityResult::SINGLE_CELL_FALL_SEC;
        if (duration > maxDuration) maxDuration = duration;

        auto* move = cocos2d::MoveTo::create(duration, targetPos);
        auto* ease = cocos2d::EaseIn::create(move, 2.0f);
        sprite->runAction(ease);
    }

    if (onComplete) {
        auto* seq = cocos2d::Sequence::create(
            cocos2d::DelayTime::create(maxDuration),
            cocos2d::CallFunc::create(onComplete), nullptr);
        if (m_parent != nullptr) m_parent->runAction(seq);
        else onComplete();
    }
}

// ============================================================================
// 动画 — 行李箱碎裂
// ============================================================================

void BoardRenderer::playSuitcaseShatterAnimation(
    const std::vector<Position>& suitcases,
    std::function<void()> onComplete) {
    if (suitcases.empty()) { if (onComplete) onComplete(); return; }

    constexpr float DURATION = 0.4f;
    auto pCompleted = std::make_shared<int32_t>(0);
    int32_t total = static_cast<int32_t>(suitcases.size());

    auto onOneDone = [pCompleted, total, onComplete]() {
        ++(*pCompleted);
        if (*pCompleted >= total && onComplete) onComplete();
    };

    for (const auto& pos : suitcases) {
        if (pos.row < 0 || pos.row >= BoardManager::BOARD_ROWS ||
            pos.col < 0 || pos.col >= BoardManager::BOARD_COLS) {
            onOneDone();
            continue;
        }

        cocos2d::Sprite* sprite = m_cellSprites[pos.row][pos.col];
        if (sprite == nullptr) { onOneDone(); continue; }

        auto* scaleUp   = cocos2d::ScaleTo::create(DURATION * 0.2f, 1.3f);
        auto* scaleDown = cocos2d::ScaleTo::create(DURATION * 0.3f, 0.0f);
        auto* fadeOut   = cocos2d::FadeOut::create(DURATION * 0.3f);
        auto* cb = cocos2d::CallFunc::create([this, pos, onOneDone]() {
            this->removeSpriteAt(pos);
            onOneDone();
        });

        auto* seq = cocos2d::Sequence::create(scaleUp,
            cocos2d::Spawn::create(scaleDown, fadeOut, nullptr),
            cb, nullptr);
        sprite->runAction(seq);
    }
}

// ============================================================================
// 动画 — 道具激活
// ============================================================================

void BoardRenderer::playSpecialActivateAnimation(
    const SpecialActivation& activation,
    BoardManager& board,
    std::function<void()> onComplete) {

    if (m_effectNode == nullptr || m_parent == nullptr) {
        if (onComplete) onComplete();
        return;
    }

    m_effectNode->clear();

    // ★ 按激活类型分发动画
    switch (activation.activationType) {
    case SpecialType::STRIPED_ROCKET_H:
        playRocketHAnimation(activation, board, onComplete);
        break;
    case SpecialType::STRIPED_ROCKET_V:
        playRocketVAnimation(activation, board, onComplete);
        break;
    case SpecialType::BOOM_BOMB:
        playBombAnimation(activation, board, onComplete);
        break;
    case SpecialType::PROPELLER:
        playPropellerAnimation(activation, board, onComplete);
        break;
    case SpecialType::RAINBOW_BALL:
        playRainbowAnimation(activation, board, onComplete);
        break;
    default:
        // 通用黄色方块（兜底）
        playDefaultSpecialAnimation(activation, onComplete);
        break;
    }
}

// ======================================================================
// 火箭 H 动画 — 光柱背景 + 火箭精灵横向飞行
// ======================================================================
void BoardRenderer::playRocketHAnimation(
    const SpecialActivation& activation,
    BoardManager& /*board*/,
    std::function<void()> onComplete) {

    float boardW = getBoardWidthPx();
    int32_t row = activation.originPos.row;
    if (row < 0 || row >= BoardManager::BOARD_ROWS) {
        if (onComplete) onComplete();
        return;
    }

    float yCenter = m_boardOriginY - static_cast<float>(row) * CELL_SIZE - CELL_SIZE * 0.5f;
    float cellH   = CELL_SIZE;

    // ---- 光柱背景（整行，1.2倍格宽，高亮橙红） ----
    float beamHalfH = cellH * 0.6f;
    m_effectNode->drawSolidRect(
        cocos2d::Vec2(m_boardOriginX, yCenter - beamHalfH),
        cocos2d::Vec2(m_boardOriginX + boardW, yCenter + beamHalfH),
        cocos2d::Color4F(1.0f, 0.5f, 0.0f, 0.9f));
    m_effectNode->drawSolidRect(
        cocos2d::Vec2(m_boardOriginX, yCenter - beamHalfH * 0.2f),
        cocos2d::Vec2(m_boardOriginX + boardW, yCenter + beamHalfH * 0.2f),
        cocos2d::Color4F(1.0f, 0.85f, 0.3f, 0.95f));

    // ---- 火箭精灵飞行动画 ----
    auto* rocketSprite = cocos2d::Sprite::create("boost_candy_hv.png");
    if (rocketSprite == nullptr) {
        constexpr float DURATION = 0.8f;
        auto* seq = cocos2d::Sequence::create(
            cocos2d::DelayTime::create(DURATION),
            cocos2d::CallFunc::create([this]() { if (m_effectNode) m_effectNode->clear(); }),
            cocos2d::CallFunc::create(onComplete ? onComplete : [](){}),
            nullptr);
        m_parent->runAction(seq);
        return;
    }

    float sw = rocketSprite->getContentSize().width;
    float sh = rocketSprite->getContentSize().height;
    if (sw > 0 && sh > 0) {
        rocketSprite->setScale(std::min(CELL_SIZE / sw, CELL_SIZE / sh));
    }
    rocketSprite->setRotation(0.0f);
    rocketSprite->setPosition(m_boardOriginX, yCenter);
    m_parent->addChild(rocketSprite, 150);

    float flyDuration = boardW / 600.0f;
    auto* fly = cocos2d::MoveTo::create(flyDuration,
        cocos2d::Vec2(m_boardOriginX + boardW, yCenter));
    auto* clean = cocos2d::CallFunc::create([this, rocketSprite]() {
        if (m_effectNode) m_effectNode->clear();
        rocketSprite->removeFromParent();
    });
    auto* seq = cocos2d::Sequence::create(fly, clean,
        cocos2d::CallFunc::create(onComplete ? onComplete : [](){}),
        nullptr);
    rocketSprite->runAction(seq);
}

// ======================================================================
// 火箭 V 动画 — 光柱背景 + 火箭精灵纵向飞行
// ======================================================================
void BoardRenderer::playRocketVAnimation(
    const SpecialActivation& activation,
    BoardManager& /*board*/,
    std::function<void()> onComplete) {

    float boardH = getBoardHeightPx();
    int32_t col = activation.originPos.col;
    if (col < 0 || col >= BoardManager::BOARD_COLS) {
        if (onComplete) onComplete();
        return;
    }

    float xCenter = m_boardOriginX + static_cast<float>(col) * CELL_SIZE + CELL_SIZE * 0.5f;
    float cellW   = CELL_SIZE;

    // ---- 光柱背景（整列，1.2倍格宽，高亮橙红） ----
    float beamHalfW = cellW * 0.6f;
    m_effectNode->drawSolidRect(
        cocos2d::Vec2(xCenter - beamHalfW, m_boardOriginY - boardH),
        cocos2d::Vec2(xCenter + beamHalfW, m_boardOriginY),
        cocos2d::Color4F(1.0f, 0.5f, 0.0f, 0.9f));
    m_effectNode->drawSolidRect(
        cocos2d::Vec2(xCenter - beamHalfW * 0.2f, m_boardOriginY - boardH),
        cocos2d::Vec2(xCenter + beamHalfW * 0.2f, m_boardOriginY),
        cocos2d::Color4F(1.0f, 0.85f, 0.3f, 0.95f));

    // ---- 火箭精灵飞行动画 ----
    auto* rocketSprite = cocos2d::Sprite::create("boost_candy_hv.png");
    if (rocketSprite == nullptr) {
        constexpr float DURATION = 0.8f;
        auto* seq = cocos2d::Sequence::create(
            cocos2d::DelayTime::create(DURATION),
            cocos2d::CallFunc::create([this]() { if (m_effectNode) m_effectNode->clear(); }),
            cocos2d::CallFunc::create(onComplete ? onComplete : [](){}),
            nullptr);
        m_parent->runAction(seq);
        return;
    }

    float sw = rocketSprite->getContentSize().width;
    float sh = rocketSprite->getContentSize().height;
    if (sw > 0 && sh > 0) {
        rocketSprite->setScale(std::min(CELL_SIZE / sw, CELL_SIZE / sh));
    }
    rocketSprite->setRotation(90.0f);
    rocketSprite->setPosition(xCenter, m_boardOriginY);
    m_parent->addChild(rocketSprite, 150);

    float flyDuration = boardH / 600.0f;
    auto* fly = cocos2d::MoveTo::create(flyDuration,
        cocos2d::Vec2(xCenter, m_boardOriginY - boardH));
    auto* clean = cocos2d::CallFunc::create([this, rocketSprite]() {
        if (m_effectNode) m_effectNode->clear();
        rocketSprite->removeFromParent();
    });
    auto* seq = cocos2d::Sequence::create(fly, clean,
        cocos2d::CallFunc::create(onComplete ? onComplete : [](){}),
        nullptr);
    rocketSprite->runAction(seq);
}

// ======================================================================
// BOOM 炸弹动画 — 3×3 红色爆炸光圈
// ======================================================================
void BoardRenderer::playBombAnimation(
    const SpecialActivation& activation,
    BoardManager& /*board*/,
    std::function<void()> onComplete) {

    cocos2d::Vec2 center = gridToScreen(activation.originPos.row, activation.originPos.col);
    float maxRadius = CELL_SIZE * 1.5f; // ~108px (覆盖3×3区域)

    // ---- 内层：红色火焰圆环 ----
    for (int32_t i = 0; i < 4; ++i) {
        float radius = maxRadius * (0.3f + 0.18f * i);
        float alpha  = 0.7f - 0.12f * i;
        m_effectNode->drawCircle(center, radius, 0.0f, 36, false,
            cocos2d::Color4F(1.0f, 0.2f, 0.02f, alpha));
    }

    // ---- 中层：巨大白色爆炸光圈 ----
    m_effectNode->drawSolidCircle(center, maxRadius, 0.0f, 48,
        cocos2d::Color4F(1.0f, 1.0f, 0.95f, 0.35f));
    m_effectNode->drawCircle(center, maxRadius * 0.85f, 0.0f, 48, false,
        cocos2d::Color4F(1.0f, 1.0f, 1.0f, 0.7f));
    m_effectNode->drawCircle(center, maxRadius, 0.0f, 48, false,
        cocos2d::Color4F(1.0f, 0.95f, 0.8f, 0.45f));

    // ---- 内层：爆炸核心白闪光 ----
    m_effectNode->drawSolidCircle(center, CELL_SIZE * 0.25f, 0.0f, 16,
        cocos2d::Color4F(1.0f, 1.0f, 0.95f, 0.95f));
    m_effectNode->drawSolidCircle(center, CELL_SIZE * 0.5f, 0.0f, 24,
        cocos2d::Color4F(1.0f, 0.9f, 0.5f, 0.5f));

    // ---- 5×5 区域高亮方格 (row±2, col±2 = 25格) ----
    float halfCell = CELL_SIZE * 0.5f;
    for (int32_t r = -2; r <= 2; ++r) {
        for (int32_t c = -2; c <= 2; ++c) {
            int32_t gr = activation.originPos.row + r;
            int32_t gc = activation.originPos.col + c;
            if (gr < 0 || gr >= BoardManager::BOARD_ROWS ||
                gc < 0 || gc >= BoardManager::BOARD_COLS) continue;
            cocos2d::Vec2 cellCenter = gridToScreen(gr, gc);
            m_effectNode->drawSolidRect(
                cocos2d::Vec2(cellCenter.x - halfCell, cellCenter.y - halfCell),
                cocos2d::Vec2(cellCenter.x + halfCell, cellCenter.y + halfCell),
                cocos2d::Color4F(1.0f, 0.9f, 0.4f, 0.3f));
        }
    }

    // 震屏
    auto* shakeBomb = cocos2d::CallFunc::create([this]() {
        if (m_parent) {
            auto op = m_parent->getPosition();
            m_parent->runAction(cocos2d::Sequence::create(
                cocos2d::MoveTo::create(0.04f, op + cocos2d::Vec2(4, 0)),
                cocos2d::MoveTo::create(0.04f, op + cocos2d::Vec2(-4, 0)),
                cocos2d::MoveTo::create(0.04f, op + cocos2d::Vec2(0, 3)),
                cocos2d::MoveTo::create(0.04f, op), nullptr));
        }
    });
    constexpr float DURATION = 0.35f;
    auto* seq = cocos2d::Sequence::create(
        shakeBomb,
        cocos2d::DelayTime::create(DURATION),
        cocos2d::CallFunc::create([this]() { if (m_effectNode) m_effectNode->clear(); }),
        cocos2d::CallFunc::create(onComplete ? onComplete : [](){}),
        nullptr);
    m_parent->runAction(seq);
}

// ======================================================================
// 螺旋桨 — 0.5s起飞蓄力 → 200px/s飞行 → 撞击爆炸+震屏
// ======================================================================
void BoardRenderer::playPropellerAnimation(
    const SpecialActivation& activation,
    BoardManager& /*board*/,
    std::function<void()> onComplete) {

    cocos2d::Vec2 from = gridToScreen(activation.originPos.row, activation.originPos.col);
    cocos2d::Vec2 to = from;
    if (!activation.destroyedSuitcases.empty())
        to = gridToScreen(activation.destroyedSuitcases[0].row, activation.destroyedSuitcases[0].col);
    else for (const auto& p : activation.affectedCells)
        if (p.row != activation.originPos.row || p.col != activation.originPos.col)
            { to = gridToScreen(p.row, p.col); break; }

    float len = (to - from).length();
    float flyDur = std::max(0.3f, len / 400.0f);

    // 轨迹虚线
    cocos2d::Vec2 d = to - from;
    if (len > 4.0f) { d.normalize();
        float t = 0; bool on = true;
        while (t < len) {
            float seg = on ? 14.0f : 10.0f;
            if (t + seg > len) seg = len - t;
            if (on) m_effectNode->drawLine(from+d*t, from+d*(t+seg), {0.2f,0.6f,1,0.85f});
            t += seg; on = !on;
        }
    }

    auto* sp = cocos2d::Sprite::create("royal_leaves_feiji.png");
    if (!sp) {
        auto* s = cocos2d::Sequence::create(cocos2d::DelayTime::create(0.5f+flyDur),
            cocos2d::CallFunc::create([this](){ if(m_effectNode)m_effectNode->clear(); }),
            cocos2d::CallFunc::create(onComplete ? onComplete : [](){}), nullptr);
        m_parent->runAction(s); return;
    }

    float bs = std::min(CELL_SIZE*0.9f/sp->getContentSize().width,
                        CELL_SIZE*0.9f/sp->getContentSize().height);
    sp->setScale(bs);
    sp->setPosition(from);
    m_parent->addChild(sp, 150);

    // 起飞：0.25s 旋转540° + 放大1.5x
    auto* tko = cocos2d::Spawn::create(
        cocos2d::RotateBy::create(0.25f, 540.0f),
        cocos2d::ScaleTo::create(0.25f, bs*1.5f), nullptr);

    // 飞行：旋转 + 移动
    auto* fly = cocos2d::MoveTo::create(flyDur, to);
    auto* spn = cocos2d::Repeat::create(cocos2d::RotateBy::create(0.06f, 30.0f),
        static_cast<int>(flyDur/0.06f));

    // 撞击
    auto* hit = cocos2d::CallFunc::create([this, to, sp, onComplete]() {
        sp->stopAllActions(); sp->removeFromParent();
        if (m_effectNode) {
            for (int i=0;i<6;++i)
                m_effectNode->drawSolidCircle(to, CELL_SIZE*(0.2f+0.15f*i), 0, 16,
                    {1,1,0.95f, 0.95f-0.13f*i});
            m_effectNode->drawCircle(to, CELL_SIZE*1.0f, 0, 24, false, {1,0.4f,0.05f,0.75f});
            m_effectNode->drawCircle(to, CELL_SIZE*1.3f, 0, 32, false, {1,0.25f,0.02f,0.45f});
        }
        if (m_parent) {
            auto op = m_parent->getPosition();
            m_parent->runAction(cocos2d::Sequence::create(
                cocos2d::MoveTo::create(0.04f, op+cocos2d::Vec2(5,0)),
                cocos2d::MoveTo::create(0.04f, op+cocos2d::Vec2(-5,0)),
                cocos2d::MoveTo::create(0.04f, op+cocos2d::Vec2(0,4)),
                cocos2d::MoveTo::create(0.04f, op), nullptr));
        }
        auto* s = cocos2d::Sequence::create(cocos2d::DelayTime::create(0.25f),
            cocos2d::CallFunc::create([this](){ if(m_effectNode)m_effectNode->clear(); }),
            cocos2d::CallFunc::create(onComplete ? onComplete : [](){}), nullptr);
        m_parent->runAction(s);
    });

    sp->runAction(cocos2d::Sequence::create(tko, cocos2d::Spawn::create(fly,spn,nullptr), hit, nullptr));
}

// ======================================================================
// 彩虹球动画 — 0.5s蓄力(旋转放大) → 全屏6色光圈爆炸 + 白闪
// ======================================================================
void BoardRenderer::playRainbowAnimation(
    const SpecialActivation& activation,
    BoardManager& /*board*/,
    std::function<void()> onComplete) {

    auto vs = cocos2d::Director::getInstance()->getVisibleSize();
    cocos2d::Vec2 c = gridToScreen(activation.originPos.row, activation.originPos.col);

    auto* charge = cocos2d::Sprite::create("boost_candy_rainbow.png");
    if (charge) {
        float s = std::min(CELL_SIZE/charge->getContentSize().width,
                           CELL_SIZE/charge->getContentSize().height);
        charge->setScale(s);
        charge->setPosition(c);
        m_parent->addChild(charge, 200);
        auto* up = cocos2d::Spawn::create(
            cocos2d::ScaleTo::create(0.25f, s * 2.5f),
            cocos2d::RotateBy::create(0.25f, 540.0f),
            nullptr);
        charge->runAction(cocos2d::Sequence::create(up,
            cocos2d::CallFunc::create([charge](){ charge->removeFromParent(); }),
            nullptr));
    }

    auto* boom = cocos2d::CallFunc::create([this, activation, c, vs]() {
        if (!m_effectNode) return;
        m_effectNode->clear();
        const cocos2d::Color4F cols[6] = {
            {1,0.2f,0.2f,0.65f},{1,0.55f,0,0.65f},{1,0.9f,0.1f,0.65f},
            {0.15f,0.8f,0.2f,0.65f},{0.1f,0.4f,1,0.65f},{0.55f,0.2f,1,0.65f}};
        float mr = std::max(vs.width, vs.height) * 0.75f;
        for (int i = 0; i < 6; ++i)
            m_effectNode->drawCircle(c, mr*(0.25f+0.12f*i), 0, 48, false, cols[i]);
        m_effectNode->drawSolidCircle(c, CELL_SIZE*0.6f, 0, 24, {1,1,1,0.95f});
        m_effectNode->drawSolidRect({0,0}, {vs.width,vs.height}, {1,1,1,0.55f});
    });

    auto* seq = cocos2d::Sequence::create(
        cocos2d::DelayTime::create(0.25f), boom,
        cocos2d::DelayTime::create(0.4f),
        cocos2d::CallFunc::create([this](){ if(m_effectNode)m_effectNode->clear(); }),
        cocos2d::CallFunc::create(onComplete ? onComplete : [](){}),
        nullptr);
    m_parent->runAction(seq);
}

// ======================================================================
// 默认动画（兜底：黄色方块）
// ======================================================================
void BoardRenderer::playDefaultSpecialAnimation(
    const SpecialActivation& activation,
    std::function<void()> onComplete) {

    for (const auto& pos : activation.affectedCells) {
        if (pos.row < 0 || pos.row >= BoardManager::BOARD_ROWS ||
            pos.col < 0 || pos.col >= BoardManager::BOARD_COLS) {
            continue;
        }
        cocos2d::Vec2 center = gridToScreen(pos.row, pos.col);
        float half = CELL_SIZE * 0.45f;
        m_effectNode->drawSolidRect(
            cocos2d::Vec2(center.x - half, center.y - half),
            cocos2d::Vec2(center.x + half, center.y + half),
            cocos2d::Color4F(1.0f, 0.85f, 0.15f, 0.6f));
    }

    constexpr float DURATION = 0.35f;
    auto* seq = cocos2d::Sequence::create(
        cocos2d::DelayTime::create(DURATION),
        cocos2d::CallFunc::create([this]() { if (m_effectNode) m_effectNode->clear(); }),
        cocos2d::CallFunc::create(onComplete ? onComplete : [](){}),
        nullptr);
    m_parent->runAction(seq);
}
