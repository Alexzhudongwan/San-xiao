// ============================================================================
// Home Coming: Candy Master — 棋盘精灵对象池 实现
// 使用实际游戏美术资源
// ============================================================================

#include "BoardSpritePool.h"

const char* BoardSpritePool::RESOURCE_DIR = "";  // 资源在根 Resources 目录

BoardSpritePool::BoardSpritePool()  = default;
BoardSpritePool::~BoardSpritePool() { clearAll(); }

// ---------------------------------------------------------------------------
// Key 生成 — 映射到实际美术资源文件名
// ---------------------------------------------------------------------------

std::string BoardSpritePool::keyForElement(ElementType type) {
    switch (type) {
    case ElementType::GREEN_APPLE:  return "candy_1_1_1.png";
    case ElementType::BLUE_CUSHION: return "candy_1_2_1.png";
    case ElementType::RED_HAT:      return "candy_1_3_1.png";
    case ElementType::YELLOW_BELL:  return "candy_1_4_1.png";
    default:                        return "";
    }
}

std::string BoardSpritePool::keyForSpecial(SpecialType type) {
    switch (type) {
    case SpecialType::STRIPED_ROCKET_H: return "boost_candy_hv.png";
    case SpecialType::STRIPED_ROCKET_V: return "boost_candy_hv.png";
    case SpecialType::BOOM_BOMB:        return "boost_candy_bomb.png";
    case SpecialType::PROPELLER:        return "royal_leaves_feiji.png";
    case SpecialType::RAINBOW_BALL:     return "boost_candy_rainbow.png";
    default:                            return "";
    }
}

// ---------------------------------------------------------------------------
// 精灵工厂
// ---------------------------------------------------------------------------

cocos2d::Sprite* BoardSpritePool::createSprite(const std::string& resourcePath) {
    if (resourcePath.empty()) return nullptr;
    auto* sprite = cocos2d::Sprite::create(resourcePath);
    if (sprite != nullptr) {
        sprite->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
        sprite->setVisible(false);
    }
    return sprite;
}

// ---------------------------------------------------------------------------
// 预创建
// ---------------------------------------------------------------------------

void BoardSpritePool::prewarmAll() {
    // 基础元素（4种）
    static constexpr ElementType ELEM_TYPES[4] = {
        ElementType::GREEN_APPLE,
        ElementType::BLUE_CUSHION,
        ElementType::RED_HAT,
        ElementType::YELLOW_BELL,
    };
    for (auto et : ELEM_TYPES) {
        std::string key = keyForElement(et);
        if (key.empty()) continue;
        m_pool.prewarm(key, PREWARM_ELEMENT_COUNT, [key]() {
            return createSprite(key);
        });
    }

    // 特殊道具
    static constexpr SpecialType SPEC_TYPES[5] = {
        SpecialType::STRIPED_ROCKET_H,
        SpecialType::STRIPED_ROCKET_V,
        SpecialType::BOOM_BOMB,
        SpecialType::PROPELLER,
        SpecialType::RAINBOW_BALL,
    };
    for (auto st : SPEC_TYPES) {
        std::string key = keyForSpecial(st);
        if (key.empty()) continue;
        m_pool.prewarm(key, PREWARM_SPECIAL_COUNT, [key]() {
            return createSprite(key);
        });
    }

    // 障碍物（橙色行李箱 / Orange Suitcase）
    {
        std::string key = "goal_suitcase.png";
        m_pool.prewarm(key, PREWARM_OBSTACLE_COUNT, [key]() {
            return createSprite(key);
        });
    }
}

// ---------------------------------------------------------------------------
// 租用
// ---------------------------------------------------------------------------

cocos2d::Sprite* BoardSpritePool::acquireElement(ElementType type) {
    std::string key = keyForElement(type);
    if (key.empty()) return nullptr;
    return m_pool.acquire(key, [key]() { return createSprite(key); });
}

cocos2d::Sprite* BoardSpritePool::acquireSpecial(SpecialType type) {
    std::string key = keyForSpecial(type);
    if (key.empty()) return nullptr;
    return m_pool.acquire(key, [key]() { return createSprite(key); });
}

cocos2d::Sprite* BoardSpritePool::acquireObstacle() {
    std::string key = "goal_suitcase.png";
    return m_pool.acquire(key, [key]() { return createSprite(key); });
}

// ---------------------------------------------------------------------------
// 归还
// ---------------------------------------------------------------------------

void BoardSpritePool::recycleElement(ElementType type, cocos2d::Sprite* sprite) {
    m_pool.recycle(keyForElement(type), sprite);
}

void BoardSpritePool::recycleSpecial(SpecialType type, cocos2d::Sprite* sprite) {
    m_pool.recycle(keyForSpecial(type), sprite);
}

void BoardSpritePool::recycleObstacle(cocos2d::Sprite* sprite) {
    m_pool.recycle("goal_suitcase.png", sprite);
}

// ---------------------------------------------------------------------------
// 清场
// ---------------------------------------------------------------------------

void BoardSpritePool::clearAll() {
    m_pool.clearAll();
}
