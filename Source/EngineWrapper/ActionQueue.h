// ============================================================================
// Home Coming: Candy Master — 串行动画队列
// 职责：基于 Cocos2d-x Sequence 的串行任务调度，支持优先级/标签/安全取消
// 引擎封装层 — 依赖 Cocos2d-x Action API
// 线程模型：仅限 Cocos2d-x 主线程
// ============================================================================

#pragma once

#include <cocos2d.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// ============================================================================
// QueuedTask — 队列中的单个任务
// ============================================================================
struct QueuedTask {
    enum class Type : uint8_t {
        ANIMATION,  // Cocos2d-x FiniteTimeAction
        DELAY,      // 纯延时（秒）
    };

    Type                        type;
    int32_t                     priority;     // 越小越优先执行
    std::string                 tag;          // 标签（用于 cancelByTag）
    cocos2d::FiniteTimeAction*  action;       // ANIMATION 类型持有
    float                       delaySeconds; // DELAY 类型持有

    // 优先级比较（用于排序）
    bool operator<(const QueuedTask& other) const {
        return priority < other.priority;
    }
};

// ============================================================================
// ActionQueue — 串行动画队列
// ============================================================================
class ActionQueue {
public:
    // 用于标记队列专属 Action 的 tag 值
    static constexpr int32_t QUEUE_ACTION_TAG = 0x48434D51; // "HCMQ"

    ActionQueue()  = default;
    ~ActionQueue();

    // 禁止拷贝与移动
    ActionQueue(const ActionQueue&)            = delete;
    ActionQueue& operator=(const ActionQueue&) = delete;
    ActionQueue(ActionQueue&&)                 = delete;
    ActionQueue& operator=(ActionQueue&&)      = delete;

    // ==================================================================
    // 任务添加
    // ==================================================================

    // 添加 Cocos2d-x 动画（FiniteTimeAction，含 CallFunc 可用于回调）
    // priority 越小越优先；tag 非空时可用于 cancelByTag
    void addAnimation(cocos2d::FiniteTimeAction* action,
                      int32_t priority = 0,
                      const std::string& tag = "");

    // 添加纯延时
    void addDelay(float seconds,
                  int32_t priority = 0,
                  const std::string& tag = "");

    // ==================================================================
    // 队列控制
    // ==================================================================

    // 在指定节点上启动队列执行
    // onComplete: 队列全部任务完成后回调（空队列立即触发）
    void start(cocos2d::Node* target,
               std::function<void()> onComplete = nullptr);

    // 取消全部待执行任务，停止当前正在运行的任务
    void cancel();

    // 按标签取消待执行任务（不影响正在运行的任务）
    void cancelByTag(const std::string& tag);

    // 场景销毁安全保护：标记队列已销毁，阻止后续回调触发
    // 应在目标节点 onExit 或场景替换前调用
    void cancelOnSceneExit();

    // ==================================================================
    // 状态查询
    // ==================================================================

    bool   isEmpty()       const;
    size_t pendingCount()  const;
    bool   isRunning()     const;
    bool   isDestroyed()   const;

private:
    // 处理下一个任务（由 Sequence 末尾 CallFunc 触发）
    void processNext();

    // 对 pending 队列按优先级排序
    void sortByPriority();

    // 停止目标节点上当前队列专属 Action
    void stopCurrentAction();

    // ---- 状态 ----
    std::vector<QueuedTask> m_pending;        // 待执行任务列表
    cocos2d::Node*          m_target = nullptr;   // 执行目标节点（不 retain）
    std::function<void()>   m_onComplete;         // 队列完成回调
    bool                    m_running   = false;
    bool                    m_destroyed = false;
};
