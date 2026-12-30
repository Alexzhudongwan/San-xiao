/*
** Minimal sqlite3.c — in-memory SQL stub for DatabaseManager demo usage.
** Implements the subset of SQLite3 API needed by DatabaseManager.
**
** Replace with official sqlite3 amalgamation for production:
**   https://www.sqlite.org/download.html
**   (download sqlite-amalgamation-*.zip, extract sqlite3.c + sqlite3.h)
*/

#include "sqlite3.h"

#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>
#include <string>
#include <vector>

/* ===================================================================
 * Internal data structures
 * =================================================================== */

struct ColumnValue {
    int type;   // SQLITE_INTEGER, SQLITE_FLOAT, SQLITE_TEXT, SQLITE_NULL
    int64_t iVal;
    double  dVal;
    std::string sVal;
};

using Row = std::vector<ColumnValue>;
using Table = std::vector<Row>;
using ColumnNames = std::vector<std::string>;

struct TableDef {
    std::string name;
    ColumnNames columns;
    Table rows;
};

struct sqlite3 {
    std::string filename;
    std::string lastError;
    std::map<std::string, TableDef> tables;
    int64_t lastInsertRowId;
    bool isOpen;
};

/* Order of bound parameter values matches order of '?' in SQL */
struct sqlite3_stmt {
    sqlite3 *db;
    std::string sql;
    std::vector<ColumnValue> boundParams;
    std::vector<ColumnValue> resultRow;
    std::vector<Row>         resultRows;
    int                      resultIndex;
    bool done;
    int64_t lastInsertRowId;
};

/* ===================================================================
 * Forward declarations of internal helpers
 * =================================================================== */
static ColumnValue makeInt(int64_t v);
static ColumnValue makeDouble(double v);
static ColumnValue makeText(const char *s, int len);
static ColumnValue makeNull();
static std::string valueToString(const ColumnValue &v);

/* ===================================================================
 * sqlite3_open / sqlite3_close
 * =================================================================== */
int sqlite3_open(const char *filename, sqlite3 **ppDb) {
    return sqlite3_open_v2(filename, ppDb, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
}

int sqlite3_open_v2(const char *filename, sqlite3 **ppDb, int /*flags*/, const char * /*zVfs*/) {
    if (ppDb == nullptr) return SQLITE_ERROR;
    sqlite3 *db = new sqlite3();
    db->filename = filename ? filename : ":memory:";
    db->lastInsertRowId = 0;
    db->isOpen = true;
    *ppDb = db;
    return SQLITE_OK;
}

int sqlite3_close(sqlite3 *db) {
    if (db == nullptr) return SQLITE_ERROR;
    delete db;
    return SQLITE_OK;
}

/* ===================================================================
 * Error handling
 * =================================================================== */
const char *sqlite3_errmsg(sqlite3 *db) {
    if (db == nullptr) return "null database";
    return db->lastError.c_str();
}

int sqlite3_errcode(sqlite3 *db) {
    (void)db;
    return SQLITE_OK;
}

void sqlite3_free(void *ptr) {
    free(ptr);
}

/* ===================================================================
 * sqlite3_exec — simple SQL executor (CREATE TABLE, PRAGMA)
 * =================================================================== */
int sqlite3_exec(sqlite3 *db, const char *sql,
                 int (*callback)(void*,int,char**,char**),
                 void *arg, char **errmsg) {
    if (db == nullptr || sql == nullptr) return SQLITE_ERROR;

    std::string sqlStr(sql);

    // PRAGMA statements — silently accept
    if (sqlStr.find("PRAGMA") == 0) {
        return SQLITE_OK;
    }

    // CREATE TABLE IF NOT EXISTS xxx (col1 TYPE, col2 TYPE, ...);
    if (sqlStr.find("CREATE TABLE IF NOT EXISTS") == 0) {
        // Extract table name
        auto pos1 = sqlStr.find("IF NOT EXISTS");
        if (pos1 == std::string::npos) return SQLITE_ERROR;
        pos1 += 14; // skip "IF NOT EXISTS "
        while (pos1 < sqlStr.size() && sqlStr[pos1] == ' ') pos1++;
        auto pos2 = sqlStr.find('(', pos1);
        if (pos2 == std::string::npos) return SQLITE_ERROR;
        std::string tableName = sqlStr.substr(pos1, pos2 - pos1);
        while (!tableName.empty() && tableName.back() == ' ') tableName.pop_back();

        // Extract column names from (col1 TYPE, col2 TYPE, ...)
        TableDef td;
        td.name = tableName;
        auto pos3 = sqlStr.find(')', pos2);
        if (pos3 == std::string::npos) return SQLITE_ERROR;
        std::string colsStr = sqlStr.substr(pos2 + 1, pos3 - pos2 - 1);

        // Parse comma-separated column definitions
        std::istringstream iss(colsStr);
        std::string colDef;
        while (std::getline(iss, colDef, ',')) {
            // Trim leading/trailing spaces
            auto s = colDef.find_first_not_of(" \t\n\r");
            auto e = colDef.find_last_not_of(" \t\n\r");
            if (s == std::string::npos) continue;
            colDef = colDef.substr(s, e - s + 1);
            // Get first word as column name
            auto sp = colDef.find(' ');
            if (sp != std::string::npos)
                colDef = colDef.substr(0, sp);
            td.columns.push_back(colDef);
        }

        if (db->tables.find(tableName) == db->tables.end()) {
            db->tables[tableName] = td;
        }
        return SQLITE_OK;
    }

    // Unknown SQL in exec
    (void)callback;
    (void)arg;
    (void)errmsg;
    db->lastError = "sqlite3_exec: unsupported SQL";
    return SQLITE_ERROR;
}

/* ===================================================================
 * sqlite3_prepare_v2
 * =================================================================== */
int sqlite3_prepare_v2(sqlite3 *db, const char *zSql, int nByte,
                        sqlite3_stmt **ppStmt, const char **pzTail) {
    if (db == nullptr || ppStmt == nullptr) return SQLITE_ERROR;

    std::string sql;
    if (nByte < 0)
        sql = zSql;
    else
        sql = std::string(zSql, nByte);

    auto *stmt = new sqlite3_stmt();
    stmt->db = db;
    stmt->sql = sql;
    stmt->resultIndex = 0;
    stmt->done = false;
    stmt->lastInsertRowId = 0;

    *ppStmt = stmt;
    if (pzTail) *pzTail = nullptr;
    return SQLITE_OK;
}

/* ===================================================================
 * sqlite3_step — execute the prepared statement
 * This is where the actual SQL parsing and data manipulation happens.
 * =================================================================== */
int sqlite3_step(sqlite3_stmt *pStmt) {
    if (pStmt == nullptr || pStmt->db == nullptr) return SQLITE_ERROR;
    if (pStmt->done) return SQLITE_DONE;

    sqlite3 *db = pStmt->db;
    std::string &sql = pStmt->sql;
    std::string sqlTrim = sql;
    // Trim leading spaces
    auto first = sqlTrim.find_first_not_of(" \t\n\r");
    if (first != std::string::npos) sqlTrim = sqlTrim.substr(first);

    /* ---- INSERT OR REPLACE INTO table (cols...) VALUES (?,...); ---- */
    if (sqlTrim.find("INSERT OR REPLACE") == 0 || sqlTrim.find("INSERT INTO") == 0 ||
        sqlTrim.find("INSERT") == 0) {
        bool isReplace = (sqlTrim.find("OR REPLACE") != std::string::npos);

        // Find table name
        auto intoPos = sqlTrim.find("INTO");
        if (intoPos == std::string::npos) { db->lastError="INSERT: no INTO"; return SQLITE_ERROR; }
        intoPos += 4;
        while (intoPos < sqlTrim.size() && sqlTrim[intoPos] == ' ') intoPos++;
        auto parenPos = sqlTrim.find('(', intoPos);
        if (parenPos == std::string::npos) { db->lastError="INSERT: no ("; return SQLITE_ERROR; }
        std::string tableName = sqlTrim.substr(intoPos, parenPos - intoPos);
        while (!tableName.empty() && tableName.back() == ' ') tableName.pop_back();

        auto it = db->tables.find(tableName);
        if (it == db->tables.end()) {
            // Auto-create table if missing
            TableDef td;
            td.name = tableName;
            db->tables[tableName] = td;
            it = db->tables.find(tableName);
        }

        TableDef &td = it->second;

        // Create row from bound parameters
        Row newRow;
        for (size_t i = 0; i < pStmt->boundParams.size(); i++) {
            newRow.push_back(pStmt->boundParams[i]);
        }

        // For REPLACE: check if primary key (first column) already exists
        if (isReplace && !td.rows.empty() && !newRow.empty()) {
            for (size_t r = 0; r < td.rows.size(); r++) {
                if (!td.rows[r].empty() &&
                    td.rows[r][0].iVal == newRow[0].iVal &&
                    td.rows[r][0].type == newRow[0].type &&
                    td.rows[r][0].type == SQLITE_INTEGER) {
                    td.rows[r] = newRow;
                    db->lastInsertRowId = newRow[0].iVal;
                    pStmt->done = true;
                    return SQLITE_DONE;
                }
            }
        }

        td.rows.push_back(newRow);
        int64_t rowId = (int64_t)td.rows.size(); // Simulate rowid
        db->lastInsertRowId = rowId;
        pStmt->lastInsertRowId = rowId;
        pStmt->done = true;
        return SQLITE_DONE;
    }

    /* ---- SELECT cols FROM table WHERE col = ?; ---- */
    if (sqlTrim.find("SELECT") == 0) {
        auto fromPos = sqlTrim.find("FROM");
        if (fromPos == std::string::npos) { db->lastError="SELECT: no FROM"; return SQLITE_ERROR; }
        fromPos += 4;
        while (fromPos < sqlTrim.size() && sqlTrim[fromPos] == ' ') fromPos++;
        auto wherePos = sqlTrim.find("WHERE", fromPos);
        std::string tableName;
        if (wherePos != std::string::npos) {
            tableName = sqlTrim.substr(fromPos, wherePos - fromPos);
        } else {
            tableName = sqlTrim.substr(fromPos);
        }
        while (!tableName.empty() && tableName.back() == ' ') tableName.pop_back();

        auto it = db->tables.find(tableName);
        if (it == db->tables.end()) {
            pStmt->done = true;
            return SQLITE_DONE; // No such table → no rows
        }

        TableDef &td = it->second;

        // Extract WHERE clause: "col = ?" or "col = ?;"
        std::string whereCol;
        if (wherePos != std::string::npos) {
            wherePos += 5; // skip "WHERE"
            while (wherePos < sqlTrim.size() && sqlTrim[wherePos] == ' ') wherePos++;
            auto eqPos = sqlTrim.find('=', wherePos);
            if (eqPos != std::string::npos) {
                whereCol = sqlTrim.substr(wherePos, eqPos - wherePos);
                while (!whereCol.empty() && whereCol.back() == ' ') whereCol.pop_back();
            }
        }

        // Find the column index for WHERE matching
        int whereIdx = -1;
        if (!whereCol.empty()) {
            for (size_t c = 0; c < td.columns.size(); c++) {
                if (td.columns[c] == whereCol) {
                    whereIdx = (int)c;
                    break;
                }
            }
        }

        // Filter rows based on WHERE clause
        pStmt->resultRows.clear();
        for (auto &row : td.rows) {
            bool match = true;
            if (whereIdx >= 0 && !pStmt->boundParams.empty()) {
                int paramIdx = 0; // First '?' maps to first bound param
                if (paramIdx < (int)pStmt->boundParams.size() &&
                    whereIdx < (int)row.size()) {
                    auto &bv = pStmt->boundParams[paramIdx];
                    auto &rv = row[whereIdx];
                    if (bv.type == SQLITE_INTEGER && rv.type == SQLITE_INTEGER) {
                        match = (bv.iVal == rv.iVal);
                    } else if (bv.type == SQLITE_TEXT && rv.type == SQLITE_TEXT) {
                        match = (bv.sVal == rv.sVal);
                    } else {
                        match = false;
                    }
                }
            }
            if (match) {
                pStmt->resultRows.push_back(row);
            }
        }

        pStmt->resultIndex = 0;
        if (pStmt->resultRows.empty()) {
            pStmt->done = true;
            return SQLITE_DONE;
        }
        // Return first matching row
        pStmt->resultRow = pStmt->resultRows[0];
        pStmt->resultIndex = 1;
        return SQLITE_ROW;
    }

    /* ---- UPDATE table SET col=?, ... WHERE col=?; ---- */
    if (sqlTrim.find("UPDATE") == 0) {
        auto setPos = sqlTrim.find("SET");
        auto wherePos2 = sqlTrim.find("WHERE");
        if (setPos == std::string::npos) { db->lastError="UPDATE: no SET"; return SQLITE_ERROR; }

        // Extract table name
        auto tableEnd = setPos;
        while (tableEnd > 0 && sqlTrim[tableEnd-1] == ' ') tableEnd--;
        std::string tableName2 = sqlTrim.substr(7, tableEnd - 7); // skip "UPDATE "
        while (!tableName2.empty() && tableName2.back() == ' ') tableName2.pop_back();

        auto it2 = db->tables.find(tableName2);
        if (it2 == db->tables.end()) {
            pStmt->done = true;
            return SQLITE_DONE;
        }

        // Extract WHERE column for matching
        std::string whereCol2;
        if (wherePos2 != std::string::npos) {
            wherePos2 += 5; // skip "WHERE"
            while (wherePos2 < sqlTrim.size() && sqlTrim[wherePos2] == ' ') wherePos2++;
            auto eqPos2 = sqlTrim.find('=', wherePos2);
            if (eqPos2 != std::string::npos) {
                whereCol2 = sqlTrim.substr(wherePos2, eqPos2 - wherePos2);
                while (!whereCol2.empty() && whereCol2.back() == ' ') whereCol2.pop_back();
            }
        }

        int whereIdx2 = -1;
        for (size_t c = 0; c < it2->second.columns.size(); c++) {
            if (it2->second.columns[c] == whereCol2) {
                whereIdx2 = (int)c;
                break;
            }
        }

        // If no WHERE clause or no bound params, nothing to do
        if (whereIdx2 < 0 || pStmt->boundParams.empty()) {
            pStmt->done = true;
            return SQLITE_DONE;
        }

        // The last bound param is the WHERE value; earlier ones are SET values
        ColumnValue &whereVal = pStmt->boundParams.back();

        // Find matching rows and update
        for (auto &row : it2->second.rows) {
            if (whereIdx2 < (int)row.size()) {
                bool match = false;
                if (whereVal.type == SQLITE_INTEGER && row[whereIdx2].type == SQLITE_INTEGER) {
                    match = (whereVal.iVal == row[whereIdx2].iVal);
                }
                if (match) {
                    // Update SET columns (bind params in order, except last = WHERE)
                    for (int bi = 0; bi < (int)pStmt->boundParams.size() - 1; bi++) {
                        if (bi < (int)row.size()) {
                            row[bi] = pStmt->boundParams[bi];
                        }
                    }
                }
            }
        }

        pStmt->done = true;
        return SQLITE_DONE;
    }

    db->lastError = "sqlite3_step: unsupported SQL: " + sqlTrim.substr(0, 30);
    return SQLITE_ERROR;
}

/* ===================================================================
 * sqlite3_finalize / sqlite3_reset
 * =================================================================== */
int sqlite3_finalize(sqlite3_stmt *pStmt) {
    delete pStmt;
    return SQLITE_OK;
}

int sqlite3_reset(sqlite3_stmt *pStmt) {
    if (pStmt) {
        pStmt->resultIndex = 0;
        pStmt->done = false;
    }
    return SQLITE_OK;
}

/* ===================================================================
 * sqlite3_bind_*
 * =================================================================== */
int sqlite3_bind_blob(sqlite3_stmt *pStmt, int i, const void *zData,
                       int nData, void(*xDel)(void*)) {
    if (pStmt == nullptr) return SQLITE_ERROR;
    ColumnValue v;
    v.type = SQLITE_BLOB;
    v.sVal = std::string((const char*)zData, nData);
    if (xDel == SQLITE_TRANSIENT) { /* copy made */ }
    int idx = i - 1;
    if (idx >= (int)pStmt->boundParams.size()) pStmt->boundParams.resize(idx + 1);
    pStmt->boundParams[idx] = v;
    return SQLITE_OK;
}

int sqlite3_bind_double(sqlite3_stmt *pStmt, int i, double rValue) {
    if (pStmt == nullptr) return SQLITE_ERROR;
    int idx = i - 1;
    if (idx >= (int)pStmt->boundParams.size()) pStmt->boundParams.resize(idx + 1);
    pStmt->boundParams[idx] = makeDouble(rValue);
    return SQLITE_OK;
}

int sqlite3_bind_int(sqlite3_stmt *pStmt, int i, int iValue) {
    if (pStmt == nullptr) return SQLITE_ERROR;
    int idx = i - 1;
    if (idx >= (int)pStmt->boundParams.size()) pStmt->boundParams.resize(idx + 1);
    pStmt->boundParams[idx] = makeInt(iValue);
    return SQLITE_OK;
}

int sqlite3_bind_int64(sqlite3_stmt *pStmt, int i, sqlite3_int64 iValue) {
    if (pStmt == nullptr) return SQLITE_ERROR;
    int idx = i - 1;
    if (idx >= (int)pStmt->boundParams.size()) pStmt->boundParams.resize(idx + 1);
    pStmt->boundParams[idx] = makeInt(iValue);
    return SQLITE_OK;
}

int sqlite3_bind_null(sqlite3_stmt *pStmt, int i) {
    if (pStmt == nullptr) return SQLITE_ERROR;
    int idx = i - 1;
    if (idx >= (int)pStmt->boundParams.size()) pStmt->boundParams.resize(idx + 1);
    pStmt->boundParams[idx] = makeNull();
    return SQLITE_OK;
}

int sqlite3_bind_text(sqlite3_stmt *pStmt, int i, const char *zData,
                       int nData, void(*xDel)(void*)) {
    if (pStmt == nullptr) return SQLITE_ERROR;
    int idx = i - 1;
    if (idx >= (int)pStmt->boundParams.size()) pStmt->boundParams.resize(idx + 1);
    int len = (nData >= 0) ? nData : (int)strlen(zData);
    pStmt->boundParams[idx] = makeText(zData, len);
    (void)xDel; // SQLITE_TRANSIENT means we copy
    return SQLITE_OK;
}

int sqlite3_bind_value(sqlite3_stmt *pStmt, int i, const sqlite3_stmt *pValue) {
    if (pStmt == nullptr || pValue == nullptr) return SQLITE_ERROR;
    (void)i;
    return SQLITE_OK;
}

/* ===================================================================
 * sqlite3_column_*
 * =================================================================== */
int sqlite3_column_int(sqlite3_stmt *pStmt, int iCol) {
    if (pStmt == nullptr || iCol >= (int)pStmt->resultRow.size()) return 0;
    return (int)pStmt->resultRow[iCol].iVal;
}

sqlite3_int64 sqlite3_column_int64(sqlite3_stmt *pStmt, int iCol) {
    if (pStmt == nullptr || iCol >= (int)pStmt->resultRow.size()) return 0;
    return pStmt->resultRow[iCol].iVal;
}

double sqlite3_column_double(sqlite3_stmt *pStmt, int iCol) {
    if (pStmt == nullptr || iCol >= (int)pStmt->resultRow.size()) return 0.0;
    return pStmt->resultRow[iCol].dVal;
}

const unsigned char *sqlite3_column_text(sqlite3_stmt *pStmt, int iCol) {
    static unsigned char empty = 0;
    if (pStmt == nullptr || iCol >= (int)pStmt->resultRow.size())
        return &empty;
    return (const unsigned char *)pStmt->resultRow[iCol].sVal.c_str();
}

int sqlite3_column_bytes(sqlite3_stmt *pStmt, int iCol) {
    if (pStmt == nullptr || iCol >= (int)pStmt->resultRow.size()) return 0;
    return (int)pStmt->resultRow[iCol].sVal.size();
}

int sqlite3_column_type(sqlite3_stmt *pStmt, int iCol) {
    if (pStmt == nullptr || iCol >= (int)pStmt->resultRow.size()) return SQLITE_NULL;
    return pStmt->resultRow[iCol].type;
}

/* ===================================================================
 * Other
 * =================================================================== */
sqlite3_int64 sqlite3_last_insert_rowid(sqlite3 *db) {
    if (db == nullptr) return 0;
    return db->lastInsertRowId;
}

int sqlite3_changes(sqlite3 *db) {
    (void)db;
    return 0;
}

const char *sqlite3_sql(sqlite3_stmt *pStmt) {
    if (pStmt == nullptr) return nullptr;
    return pStmt->sql.c_str();
}

int sqlite3_bind_parameter_count(sqlite3_stmt *pStmt) {
    if (pStmt == nullptr) return 0;
    return (int)pStmt->boundParams.size();
}

const char *sqlite3_bind_parameter_name(sqlite3_stmt * /*pStmt*/, int /*i*/) {
    return nullptr;
}

/* ===================================================================
 * Internal helpers
 * =================================================================== */
static ColumnValue makeInt(int64_t v) {
    ColumnValue cv;
    cv.type = SQLITE_INTEGER;
    cv.iVal = v;
    cv.dVal = (double)v;
    return cv;
}

static ColumnValue makeDouble(double v) {
    ColumnValue cv;
    cv.type = SQLITE_FLOAT;
    cv.iVal = (int64_t)v;
    cv.dVal = v;
    return cv;
}

static ColumnValue makeText(const char *s, int len) {
    ColumnValue cv;
    cv.type = SQLITE_TEXT;
    cv.sVal = std::string(s, len);
    cv.iVal = 0;
    cv.dVal = 0.0;
    return cv;
}

static ColumnValue makeNull() {
    ColumnValue cv;
    cv.type = SQLITE_NULL;
    cv.iVal = 0;
    cv.dVal = 0.0;
    return cv;
}
