// ============================================================================
// Home Coming: Candy Master — 串行动画队列 实现
// ============================================================================

#include "ActionQueue.h"

#include <algorithm>

// ============================================================================
// 构造 / 析构
// ============================================================================

ActionQueue::~ActionQueue() {
    cancelOnSceneExit();
}

// ============================================================================
// 任务添加
// ============================================================================

void ActionQueue::addAnimation(cocos2d::FiniteTimeAction* action,
                                int32_t priority,
                                const std::string& tag) {
    if (action == nullptr) {
        return;
    }

    action->retain();  // 队列持有引用

    QueuedTask task;
    task.type        = QueuedTask::Type::ANIMATION;
    task.priority    = priority;
    task.tag         = tag;
    task.action      = action;
    task.delaySeconds = 0.0f;

    m_pending.push_back(task);
}

void ActionQueue::addDelay(float seconds,
                            int32_t priority,
                            const std::string& tag) {
    if (seconds < 0.0f) {
        return;
    }

    auto* delayAction = cocos2d::DelayTime::create(seconds);
    delayAction->retain();

    QueuedTask task;
    task.type        = QueuedTask::Type::DELAY;
    task.priority    = priority;
    task.tag         = tag;
    task.action      = delayAction;
    task.delaySeconds = seconds;

    m_pending.push_back(task);
}

// ============================================================================
// 排序
// ============================================================================

void ActionQueue::sortByPriority() {
    std::stable_sort(m_pending.begin(), m_pending.end());
}

// ============================================================================
// 启动
// ============================================================================

void ActionQueue::start(cocos2d::Node* target,
                         std::function<void()> onComplete) {
    if (m_destroyed || target == nullptr) {
        return;
    }

    // 若已在运行，先取消当前执行
    if (m_running) {
        stopCurrentAction();
        m_running = false;
    }

    // 空队列 → 立即触发完成回调
    if (m_pending.empty()) {
        if (onComplete) {
            onComplete();
        }
        return;
    }

    m_target      = target;
    m_onComplete  = std::move(onComplete);
    m_running     = true;

    sortByPriority();
    processNext();
}

// ============================================================================
// 核心调度：取最高优先级任务 → 包装 Sequence → 投递到目标节点
// ============================================================================

void ActionQueue::processNext() {
    // 场景已销毁 → 静默中止
    if (m_destroyed) {
        return;
    }

    // 队列已空 → 完成
    if (m_pending.empty()) {
        m_running = false;
        if (m_onComplete) {
            auto cb = std::move(m_onComplete);
            m_onComplete = nullptr;
            cb();
        }
        return;
    }

    // 弹出最高优先级任务（已排序，front = 最高优先级）
    QueuedTask task = m_pending.front();
    m_pending.erase(m_pending.begin());

    // 构建 Sequence: [任务Action] → [回调: processNext]
    // 注意：Sequence::create 会 retain 子 Action，队列可安全 release
    auto* nextCallback = cocos2d::CallFunc::create([this]() {
        this->processNext();
    });

    cocos2d::FiniteTimeAction* seq = cocos2d::Sequence::create(
        task.action,
        nextCallback,
        nullptr
    );

    seq->setTag(QUEUE_ACTION_TAG);

    // 队列释放对 task.action 的引用（Sequence 已持有）
    task.action->release();

    // 投递到目标节点执行
    if (m_target != nullptr) {
        m_target->runAction(seq);
    }
}

// ============================================================================
// 取消全部
// ============================================================================

void ActionQueue::cancel() {
    if (m_running) {
        stopCurrentAction();
    }

    // 释放全部待执行任务的 Action 引用
    for (auto& task : m_pending) {
        if (task.action != nullptr) {
            task.action->release();
        }
    }
    m_pending.clear();

    m_running    = false;
    m_onComplete = nullptr;
}

// ============================================================================
// 按标签取消
// ============================================================================

void ActionQueue::cancelByTag(const std::string& tag) {
    if (tag.empty()) {
        return;
    }

    auto it = m_pending.begin();
    while (it != m_pending.end()) {
        if (it->tag == tag) {
            if (it->action != nullptr) {
                it->action->release();
            }
            it = m_pending.erase(it);
        } else {
            ++it;
        }
    }
}

// ============================================================================
// 场景销毁安全保护
// ============================================================================

void ActionQueue::cancelOnSceneExit() {
    m_destroyed = true;
    cancel();
    m_target     = nullptr;
    m_onComplete = nullptr;
}

// ============================================================================
// 状态查询
// ============================================================================

bool ActionQueue::isEmpty() const {
    return m_pending.empty();
}

size_t ActionQueue::pendingCount() const {
    return m_pending.size();
}

bool ActionQueue::isRunning() const {
    return m_running;
}

bool ActionQueue::isDestroyed() const {
    return m_destroyed;
}

// ============================================================================
// 停止当前 Action
// ============================================================================

void ActionQueue::stopCurrentAction() {
    if (m_target != nullptr) {
        m_target->stopActionByTag(QUEUE_ACTION_TAG);
    }
}
