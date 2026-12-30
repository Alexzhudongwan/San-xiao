// ============================================================================
// Home Coming: Candy Master — 数据库管理器（单例）
// 职责：SQLite3 封装、WAL模式、预编译语句、4表CRUD、错误处理
// 数据库层 — 仅依赖 SQLite3
// 线程模型：所有操作在主线程执行（非线程安全）
// ============================================================================

#pragma once

#include <cstdint>
#include <string>

// 前向声明
struct sqlite3;

// ============================================================================
// LevelProgress — 关卡进度数据
// ============================================================================
struct LevelProgress {
    int32_t     levelId      = 0;
    bool        completed    = false;
    int32_t     bestSteps    = 0;
    float       bestTimeSec  = 0.0f;
    std::string firstPlayed;
    std::string lastPlayed;
};

// ============================================================================
// DatabaseManager — 数据库管理器单例
// ============================================================================
class DatabaseManager {
public:
    // Meyer's 单例
    static DatabaseManager& getInstance();

    // 禁止拷贝与移动
    DatabaseManager(const DatabaseManager&)            = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;
    DatabaseManager(DatabaseManager&&)                 = delete;
    DatabaseManager& operator=(DatabaseManager&&)      = delete;

    // ==================================================================
    // 生命周期
    // ==================================================================

    // 打开/创建数据库，启用 WAL，建表；成功返回 true
    bool initialize(const std::string& dbPath);

    // 关闭数据库连接
    void shutdown();

    // 是否已初始化
    bool isInitialized() const { return m_initialized; }

    // ==================================================================
    // game_settings 表 — 键值设置
    // ==================================================================

    // 写入设置（key 已存在则更新）
    bool setSetting(const std::string& key, const std::string& value);

    // 读取设置；key 不存在或出错返回 defaultValue
    std::string getSetting(const std::string& key,
                           const std::string& defaultValue = "") const;

    // ==================================================================
    // level_progress 表 — 关卡进度
    // ==================================================================

    // 保存/更新关卡进度（completed=false 时不更新 bestSteps/bestTimeSec）
    bool saveLevelProgress(int32_t levelId, bool completed,
                           int32_t steps, float timeSec);

    // 读取某关卡的进度
    LevelProgress getLevelProgress(int32_t levelId) const;

    // ==================================================================
    // session_log 表 — 游戏会话
    // ==================================================================

    // 开始新会话，返回 session_id；失败返回 -1
    int64_t startSession();

    // 结束指定会话
    bool endSession(int64_t sessionId, int32_t totalSteps,
                    int32_t suitcasesCleared, const std::string& result);

    // ==================================================================
    // perf_metrics 表 — 性能指标
    // ==================================================================

    // 写入一条性能指标记录
    bool logPerfMetric(const std::string& category,
                       const std::string& metricName,
                       double metricValue,
                       const std::string& extraInfo = "");

private:
    DatabaseManager()  = default;
    ~DatabaseManager();

    // ------------------------------------------------------------------
    // 内部
    // ------------------------------------------------------------------

    // 建表
    bool createTables();

    // 执行无参数 SQL（CREATE TABLE / PRAGMA）
    bool executeRaw(const std::string& sql);

    // 获取当前 UTC 时间戳（ISO 8601）
    static std::string currentTimestamp();

    // 错误日志
    static void logError(const char* context);

    // ------------------------------------------------------------------
    // 成员
    // ------------------------------------------------------------------
    sqlite3* m_db          = nullptr;
    bool     m_initialized = false;
};
