// ============================================================================
// Home Coming: Candy Master — 通用对象池模板
// 职责：Cocos2d-x 节点对象的预创建、租用、归还、批量释放
// 引擎封装层 — 可依赖 Cocos2d-x API
// 线程模型：仅限 Cocos2d-x 主线程使用（非线程安全）
// ============================================================================

#pragma once

#include <cocos2d.h>

#include <cstdint>
#include <functional>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

// ============================================================================
// ObjectPool<T> — 按 key 分桶的通用对象池
//
// 约束：T 必须继承自 cocos2d::Ref（静态断言校验）
//
// 引用计数契约：
//   prewarm()   → 工厂创建后 retain()，池持有 1 个引用
//   acquire()   → 不修改引用计数，调用方获得对象使用权
//   recycle()   → 不修改引用计数，恢复对象出厂设置
//   析构/~ObjectPool → 每个缓存对象 release()
//
// 典型生命周期：
//   prewarm → [acquire → 使用 → recycle] × N → ~ObjectPool
// ============================================================================

template <typename T>
class ObjectPool {
    // T 必须是 cocos2d::Ref 的派生类
    static_assert(std::is_base_of_v<cocos2d::Ref, T>,
                  "ObjectPool<T>: T must inherit from cocos2d::Ref");

public:
    using Factory = std::function<T*()>;  // 对象工厂函数类型
    using PoolMap = std::unordered_map<std::string, std::vector<T*>>;

    ObjectPool()  = default;
    ~ObjectPool();

    // 禁止拷贝与移动（持有原始指针，浅拷贝危险）
    ObjectPool(const ObjectPool&)            = delete;
    ObjectPool& operator=(const ObjectPool&) = delete;
    ObjectPool(ObjectPool&&)                 = delete;
    ObjectPool& operator=(ObjectPool&&)      = delete;

    // ==================================================================
    // 预创建（Prewarm）
    // ==================================================================

    // 为指定 key 批量预创建 count 个对象
    // factory: 无参工厂，返回已构造的 T*（通常为 autorelease 对象）
    // 每个对象创建后调用 retain()，池持有引用
    void prewarm(const std::string& key, int32_t count, Factory factory);

    // ==================================================================
    // 租用（Acquire）
    // ==================================================================

    // 从 key 对应的池中取出一个空闲对象
    // 若池已空，则调用 factory 创建一个新对象并 retain
    // 返回的对象处于就绪状态，调用方负责加入场景等后续操作
    T* acquire(const std::string& key, Factory factory);

    // ==================================================================
    // 归还（Recycle）
    // ==================================================================

    // 将对象归还到 key 对应的池中
    // 自动执行：
    //   1. setVisible(false)      — 不可见
    //   2. stopAllActions()       — 停止全部动作
    //   3. removeFromParent()     — 脱离父节点（内部 release 一次）
    // 调用方在 recycle 后不应再持有该对象指针
    void recycle(const std::string& key, T* obj);

    // ==================================================================
    // 清理（Clear）
    // ==================================================================

    // 释放指定 key 下所有缓存对象（逐个 release）
    void clear(const std::string& key);

    // 释放全部 key 下所有缓存对象
    void clearAll();

    // ==================================================================
    // 查询
    // ==================================================================

    // 返回指定 key 的池中空闲对象数量
    size_t availableCount(const std::string& key) const;

    // 返回总缓存对象数（所有 key 合计）
    size_t totalCachedCount() const;

private:
    // 分桶存储：key → 空闲对象列表
    PoolMap m_pools;
};

// ============================================================================
// 模板实现（头文件内联 — 模板类要求）
// ============================================================================

// ---------------------------------------------------------------------------
// 析构：释放全部缓存对象
// ---------------------------------------------------------------------------

template <typename T>
ObjectPool<T>::~ObjectPool() {
    clearAll();
}

// ---------------------------------------------------------------------------
// prewarm
// ---------------------------------------------------------------------------

template <typename T>
void ObjectPool<T>::prewarm(const std::string& key,
                             int32_t count,
                             Factory factory) {
    if (count <= 0 || factory == nullptr) {
        return;
    }

    auto& bucket = m_pools[key];
    bucket.reserve(bucket.size() + static_cast<size_t>(count));

    for (int32_t i = 0; i < count; ++i) {
        T* obj = factory();
        if (obj != nullptr) {
            obj->retain();               // 池持有引用，防止被 autorelease 回收
            obj->setVisible(false);      // 初始不可见
            bucket.push_back(obj);
        }
    }
}

// ---------------------------------------------------------------------------
// acquire
// ---------------------------------------------------------------------------

template <typename T>
T* ObjectPool<T>::acquire(const std::string& key, Factory factory) {
    auto it = m_pools.find(key);

    // 池中有空闲对象 → 弹出返回
    if (it != m_pools.end() && !it->second.empty()) {
        auto& bucket = it->second;
        T* obj = bucket.back();
        bucket.pop_back();
        return obj;
    }

    // 池空 → 即时创建
    if (factory != nullptr) {
        T* obj = factory();
        if (obj != nullptr) {
            obj->retain();  // 池持有引用
            return obj;
        }
    }

    return nullptr;
}

// ---------------------------------------------------------------------------
// recycle
// ---------------------------------------------------------------------------

template <typename T>
void ObjectPool<T>::recycle(const std::string& key, T* obj) {
    if (obj == nullptr) {
        return;
    }

    // 恢复出厂设置（假设 T 继承自 cocos2d::Node）
    obj->setVisible(false);
    obj->stopAllActions();
    obj->removeFromParent();   // 内部 release 父节点引用，池的 retain 保活

    // 不放回池的额外保护：若引用计数异常则放弃缓存
    // （正常情况池持有 1 次 retain，加上可能的外部引用）
    // 此处不做强制校验，由调用方保证契约

    m_pools[key].push_back(obj);
}

// ---------------------------------------------------------------------------
// clear
// ---------------------------------------------------------------------------

template <typename T>
void ObjectPool<T>::clear(const std::string& key) {
    auto it = m_pools.find(key);
    if (it == m_pools.end()) {
        return;
    }

    for (T* obj : it->second) {
        if (obj != nullptr) {
            obj->release();  // 释放池持有的引用
        }
    }
    m_pools.erase(it);
}

// ---------------------------------------------------------------------------
// clearAll
// ---------------------------------------------------------------------------

template <typename T>
void ObjectPool<T>::clearAll() {
    for (auto& entry : m_pools) {
        for (T* obj : entry.second) {
            if (obj != nullptr) {
                obj->release();
            }
        }
    }
    m_pools.clear();
}

// ---------------------------------------------------------------------------
// 查询
// ---------------------------------------------------------------------------

template <typename T>
size_t ObjectPool<T>::availableCount(const std::string& key) const {
    auto it = m_pools.find(key);
    if (it == m_pools.end()) {
        return 0;
    }
    return it->second.size();
}

template <typename T>
size_t ObjectPool<T>::totalCachedCount() const {
    size_t total = 0;
    for (const auto& entry : m_pools) {
        total += entry.second.size();
    }
    return total;
}
