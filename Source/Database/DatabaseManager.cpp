// ============================================================================
// Home Coming: Candy Master — 数据库管理器 实现
// ============================================================================

#include "DatabaseManager.h"

#include <sqlite3.h>

#include <chrono>
#include <cstdio>
#include <ctime>
#include <string>

// ============================================================================
// 匿名命名空间：预编译语句 RAII 封装
// ============================================================================
namespace {

class Statement {
public:
    Statement(sqlite3* db, const char* sql)
        : m_db(db), m_stmt(nullptr) {
        if (m_db != nullptr && sql != nullptr) {
            sqlite3_prepare_v2(m_db, sql, -1, &m_stmt, nullptr);
        }
    }

    ~Statement() {
        if (m_stmt != nullptr) {
            sqlite3_finalize(m_stmt);
        }
    }

    // 禁止拷贝
    Statement(const Statement&)            = delete;
    Statement& operator=(const Statement&) = delete;

    bool isValid() const { return m_stmt != nullptr; }

    // 执行并返回 SQLite 结果码
    int step() {
        if (m_stmt == nullptr) return SQLITE_ERROR;
        return sqlite3_step(m_stmt);
    }

    // ---- 绑定 ----
    void bindInt(int index, int value) {
        if (m_stmt) sqlite3_bind_int(m_stmt, index, value);
    }
    void bindInt64(int index, int64_t value) {
        if (m_stmt) sqlite3_bind_int64(m_stmt, index, value);
    }
    void bindDouble(int index, double value) {
        if (m_stmt) sqlite3_bind_double(m_stmt, index, value);
    }
    void bindText(int index, const std::string& value) {
        if (m_stmt) {
            sqlite3_bind_text(m_stmt, index, value.c_str(),
                              static_cast<int>(value.size()),
                              SQLITE_TRANSIENT);
        }
    }
    void bindNull(int index) {
        if (m_stmt) sqlite3_bind_null(m_stmt, index);
    }

    // ---- 读取 ----
    int         getInt(int col)    const { return m_stmt ? sqlite3_column_int(m_stmt, col) : 0; }
    int64_t     getInt64(int col)  const { return m_stmt ? sqlite3_column_int64(m_stmt, col) : 0; }
    double      getDouble(int col) const { return m_stmt ? sqlite3_column_double(m_stmt, col) : 0.0; }
    std::string getText(int col)   const {
        if (m_stmt == nullptr) return {};
        const unsigned char* txt = sqlite3_column_text(m_stmt, col);
        if (txt == nullptr) return {};
        return std::string(reinterpret_cast<const char*>(txt),
                           sqlite3_column_bytes(m_stmt, col));
    }

private:
    sqlite3*      m_db;
    sqlite3_stmt* m_stmt;
};

} // anonymous namespace

// ============================================================================
// 单例
// ============================================================================

DatabaseManager& DatabaseManager::getInstance() {
    static DatabaseManager instance;
    return instance;
}

DatabaseManager::~DatabaseManager() {
    shutdown();
}

// ============================================================================
// 初始化 / 关闭
// ============================================================================

bool DatabaseManager::initialize(const std::string& dbPath) {
    if (m_initialized) {
        return true;
    }

    int rc = sqlite3_open(dbPath.c_str(), &m_db);
    if (rc != SQLITE_OK) {
        logError("sqlite3_open");
        m_db = nullptr;
        return false;
    }

    // ---- 启用 WAL 模式 ----
    executeRaw("PRAGMA journal_mode=WAL;");
    executeRaw("PRAGMA synchronous=NORMAL;");
    executeRaw("PRAGMA foreign_keys=ON;");
    executeRaw("PRAGMA cache_size=-8000;"); // 8MB 缓存

    // ---- 建表 ----
    if (!createTables()) {
        sqlite3_close(m_db);
        m_db = nullptr;
        return false;
    }

    m_initialized = true;
    return true;
}

void DatabaseManager::shutdown() {
    if (m_db != nullptr) {
        sqlite3_close(m_db);
        m_db = nullptr;
    }
    m_initialized = false;
}

// ============================================================================
// 建表
// ============================================================================

bool DatabaseManager::createTables() {
    const char* kGameSettings = R"SQL(
        CREATE TABLE IF NOT EXISTS game_settings (
            key   TEXT PRIMARY KEY NOT NULL,
            value TEXT NOT NULL
        );
    )SQL";

    const char* kLevelProgress = R"SQL(
        CREATE TABLE IF NOT EXISTS level_progress (
            level_id      INTEGER PRIMARY KEY NOT NULL,
            completed     INTEGER NOT NULL DEFAULT 0,
            best_steps    INTEGER NOT NULL DEFAULT 0,
            best_time_sec REAL    NOT NULL DEFAULT 0.0,
            first_played  TEXT    NOT NULL DEFAULT '',
            last_played   TEXT    NOT NULL DEFAULT ''
        );
    )SQL";

    const char* kSessionLog = R"SQL(
        CREATE TABLE IF NOT EXISTS session_log (
            session_id        INTEGER PRIMARY KEY AUTOINCREMENT,
            start_time        TEXT    NOT NULL,
            end_time          TEXT,
            total_steps       INTEGER NOT NULL DEFAULT 0,
            suitcases_cleared INTEGER NOT NULL DEFAULT 0,
            result            TEXT    NOT NULL DEFAULT 'in_progress'
        );
    )SQL";

    const char* kPerfMetrics = R"SQL(
        CREATE TABLE IF NOT EXISTS perf_metrics (
            id           INTEGER PRIMARY KEY AUTOINCREMENT,
            timestamp    TEXT    NOT NULL,
            category     TEXT    NOT NULL,
            metric_name  TEXT    NOT NULL,
            metric_value REAL    NOT NULL,
            extra_info   TEXT
        );
    )SQL";

    return executeRaw(kGameSettings)
        && executeRaw(kLevelProgress)
        && executeRaw(kSessionLog)
        && executeRaw(kPerfMetrics);
}

// ============================================================================
// 执行无参数 SQL
// ============================================================================

bool DatabaseManager::executeRaw(const std::string& sql) {
    if (m_db == nullptr) return false;

    char* errMsg = nullptr;
    int rc = sqlite3_exec(m_db, sql.c_str(), nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        std::fprintf(stderr, "[DB] executeRaw error: %s\n",
                     errMsg ? errMsg : "unknown");
        sqlite3_free(errMsg);
        return false;
    }
    return true;
}

// ============================================================================
// 设置读写
// ============================================================================

bool DatabaseManager::setSetting(const std::string& key,
                                  const std::string& value) {
    if (!m_initialized) return false;

    const char* sql =
        "INSERT OR REPLACE INTO game_settings (key, value) VALUES (?, ?);";

    Statement stmt(m_db, sql);
    if (!stmt.isValid()) {
        logError("setSetting prepare");
        return false;
    }

    stmt.bindText(1, key);
    stmt.bindText(2, value);

    int rc = stmt.step();
    if (rc != SQLITE_DONE) {
        logError("setSetting step");
        return false;
    }
    return true;
}

std::string DatabaseManager::getSetting(const std::string& key,
                                         const std::string& defaultValue) const {
    if (!m_initialized) return defaultValue;

    const char* sql = "SELECT value FROM game_settings WHERE key = ?;";

    Statement stmt(m_db, sql);
    if (!stmt.isValid()) {
        logError("getSetting prepare");
        return defaultValue;
    }

    stmt.bindText(1, key);

    int rc = stmt.step();
    if (rc == SQLITE_ROW) {
        return stmt.getText(0);
    }
    return defaultValue;
}

// ============================================================================
// 关卡进度
// ============================================================================

bool DatabaseManager::saveLevelProgress(int32_t levelId, bool completed,
                                         int32_t steps, float timeSec) {
    if (!m_initialized) return false;

    // 先读取现有记录以保留最佳成绩
    LevelProgress existing = getLevelProgress(levelId);

    bool isFirstPlay    = existing.firstPlayed.empty();
    int32_t bestSteps   = existing.bestSteps;
    float   bestTimeSec = existing.bestTimeSec;
    std::string firstPlayed = isFirstPlay ? currentTimestamp() : existing.firstPlayed;
    std::string lastPlayed  = currentTimestamp();

    if (completed) {
        // 仅在通关时更新最佳成绩
        if (bestSteps == 0 || steps < bestSteps) {
            bestSteps = steps;
        }
        if (bestTimeSec == 0.0f || timeSec < bestTimeSec) {
            bestTimeSec = timeSec;
        }
    }

    const char* sql = R"SQL(
        INSERT OR REPLACE INTO level_progress
            (level_id, completed, best_steps, best_time_sec,
             first_played, last_played)
        VALUES (?, ?, ?, ?, ?, ?);
    )SQL";

    Statement stmt(m_db, sql);
    if (!stmt.isValid()) {
        logError("saveLevelProgress prepare");
        return false;
    }

    stmt.bindInt(1, levelId);
    stmt.bindInt(2, completed ? 1 : 0);
    stmt.bindInt(3, bestSteps);
    stmt.bindDouble(4, static_cast<double>(bestTimeSec));
    stmt.bindText(5, firstPlayed);
    stmt.bindText(6, lastPlayed);

    int rc = stmt.step();
    return rc == SQLITE_DONE;
}

LevelProgress DatabaseManager::getLevelProgress(int32_t levelId) const {
    LevelProgress prog;
    prog.levelId = levelId;

    if (!m_initialized) return prog;

    const char* sql =
        "SELECT completed, best_steps, best_time_sec, "
        "first_played, last_played FROM level_progress WHERE level_id = ?;";

    Statement stmt(m_db, sql);
    if (!stmt.isValid()) {
        logError("getLevelProgress prepare");
        return prog;
    }

    stmt.bindInt(1, levelId);

    int rc = stmt.step();
    if (rc == SQLITE_ROW) {
        prog.completed   = stmt.getInt(0) != 0;
        prog.bestSteps   = stmt.getInt(1);
        prog.bestTimeSec = static_cast<float>(stmt.getDouble(2));
        prog.firstPlayed = stmt.getText(3);
        prog.lastPlayed  = stmt.getText(4);
    }
    return prog;
}

// ============================================================================
// 游戏会话
// ============================================================================

int64_t DatabaseManager::startSession() {
    if (!m_initialized) return -1;

    const char* sql =
        "INSERT INTO session_log (start_time) VALUES (?);";

    Statement stmt(m_db, sql);
    if (!stmt.isValid()) {
        logError("startSession prepare");
        return -1;
    }

    stmt.bindText(1, currentTimestamp());

    int rc = stmt.step();
    if (rc != SQLITE_DONE) {
        logError("startSession step");
        return -1;
    }

    return sqlite3_last_insert_rowid(m_db);
}

bool DatabaseManager::endSession(int64_t sessionId, int32_t totalSteps,
                                  int32_t suitcasesCleared,
                                  const std::string& result) {
    if (!m_initialized) return false;

    const char* sql = R"SQL(
        UPDATE session_log
        SET end_time         = ?,
            total_steps      = ?,
            suitcases_cleared = ?,
            result           = ?
        WHERE session_id = ?;
    )SQL";

    Statement stmt(m_db, sql);
    if (!stmt.isValid()) {
        logError("endSession prepare");
        return false;
    }

    stmt.bindText(1, currentTimestamp());
    stmt.bindInt(2, totalSteps);
    stmt.bindInt(3, suitcasesCleared);
    stmt.bindText(4, result);
    stmt.bindInt64(5, sessionId);

    int rc = stmt.step();
    return rc == SQLITE_DONE;
}

// ============================================================================
// 性能指标
// ============================================================================

bool DatabaseManager::logPerfMetric(const std::string& category,
                                     const std::string& metricName,
                                     double metricValue,
                                     const std::string& extraInfo) {
    if (!m_initialized) return false;

    const char* sql = R"SQL(
        INSERT INTO perf_metrics
            (timestamp, category, metric_name, metric_value, extra_info)
        VALUES (?, ?, ?, ?, ?);
    )SQL";

    Statement stmt(m_db, sql);
    if (!stmt.isValid()) {
        logError("logPerfMetric prepare");
        return false;
    }

    stmt.bindText(1, currentTimestamp());
    stmt.bindText(2, category);
    stmt.bindText(3, metricName);
    stmt.bindDouble(4, metricValue);

    if (extraInfo.empty()) {
        stmt.bindNull(5);
    } else {
        stmt.bindText(5, extraInfo);
    }

    int rc = stmt.step();
    return rc == SQLITE_DONE;
}

// ============================================================================
// 辅助
// ============================================================================

std::string DatabaseManager::currentTimestamp() {
    auto now  = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);

    std::tm tmBuf;
#ifdef _WIN32
    localtime_s(&tmBuf, &time);
#else
    localtime_r(&time, &tmBuf);
#endif

    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", &tmBuf);
    return std::string(buf);
}

void DatabaseManager::logError(const char* context) {
    if (DatabaseManager::getInstance().m_db != nullptr) {
        const char* msg = sqlite3_errmsg(
            DatabaseManager::getInstance().m_db);
        std::fprintf(stderr, "[DB] %s: %s\n", context,
                     msg ? msg : "unknown error");
    } else {
        std::fprintf(stderr, "[DB] %s: no connection\n", context);
    }
}
