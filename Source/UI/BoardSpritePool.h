// ============================================================================
// Home Coming: Candy Master — 棋盘精灵对象池
// 职责：按元素/道具/障碍物类型分桶管理 Sprite，基于 ObjectPool 实现
// UI 层 — 依赖 Cocos2d-x
// ============================================================================

#pragma once

#include <cocos2d.h>

#include <cstdint>
#include <string>

#include "../EngineWrapper/ObjectPool.h"
#include "../GameLogic/ElementTypes.h"

class BoardSpritePool {
public:
    BoardSpritePool();
    ~BoardSpritePool();

    // 禁止拷贝与移动
    BoardSpritePool(const BoardSpritePool&)            = delete;
    BoardSpritePool& operator=(const BoardSpritePool&) = delete;
    BoardSpritePool(BoardSpritePool&&)                 = delete;
    BoardSpritePool& operator=(BoardSpritePool&&)      = delete;

    // ==================================================================
    // 预创建（启动时调用，避免运行时分配）
    // ==================================================================
    void prewarmAll();

    // ==================================================================
    // 租用精灵
    // ==================================================================
    cocos2d::Sprite* acquireElement(ElementType type);
    cocos2d::Sprite* acquireSpecial(SpecialType type);
    cocos2d::Sprite* acquireObstacle();

    // ==================================================================
    // 归还精灵（自动 setVisible(false) + stopAllActions + removeFromParent）
    // ==================================================================
    void recycleElement(ElementType type, cocos2d::Sprite* sprite);
    void recycleSpecial(SpecialType type, cocos2d::Sprite* sprite);
    void recycleObstacle(cocos2d::Sprite* sprite);

    // ==================================================================
    // 清空全部缓存
    // ==================================================================
    void clearAll();

private:
    // 按资源名取 key
    static std::string keyForElement(ElementType type);
    static std::string keyForSpecial(SpecialType type);
    static const char*  RESOURCE_DIR;

    // 精灵工厂
    static cocos2d::Sprite* createSprite(const std::string& resourcePath);

    // 通用对象池实例
    ObjectPool<cocos2d::Sprite> m_pool;

    // 预创建数量
    static constexpr int32_t PREWARM_ELEMENT_COUNT  = 30;  // 每种元素
    static constexpr int32_t PREWARM_SPECIAL_COUNT  = 8;   // 每种道具
    static constexpr int32_t PREWARM_OBSTACLE_COUNT = 33;  // 全部行李箱
};
