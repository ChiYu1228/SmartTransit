#include "Ports/TransitStore.h"
#include "Infrastructure/File/Snapshot.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <sql.h>
#include <sqlext.h>

#include <cstdint>
#include <vector>
#endif

namespace smarttransit {
namespace {

#ifdef _WIN32
// 只有显式选择 MySQL 模式才打开 ODBC 连接。所有图算法仍使用内存表。
class MySqlStore final : public TransitStore {
public:
    ~MySqlStore() override
    {
        if (statement_) SQLFreeHandle(SQL_HANDLE_STMT, statement_);
        if (connection_) {
            SQLDisconnect(connection_);
            SQLFreeHandle(SQL_HANDLE_DBC, connection_);
        }
        if (environment_) SQLFreeHandle(SQL_HANDLE_ENV, environment_);
    }

    std::string load(TransitTables& draft, bool& found) override
    {
        auto error = connect();
        if (!error.empty()) return error;
        std::string text;
        error = read(revision_, text);
        found = revision_ != 0;
        if (error.empty() && found) error = readSnapshot(text, draft);
        return finish(error);
    }

    std::string save(const TransitTables& draft) override
    {
        std::string text = writeSnapshot(draft);
        if (!ready_) return "MySQL 连接状态已变化，请重新打开";
        if (text.size() > maxSnapshotBytes || text.find('\0') != std::string::npos) return "存档大小或内容无效";

        // 版本条件和写入在同一条语句中完成。其他进程先写入时受影响行数为 0。
        std::string sql = "INSERT INTO smarttransit_snapshot (slot, revision, payload) VALUES (1, 1, ?)";
        if (revision_ != 0) {
            sql = "UPDATE smarttransit_snapshot SET payload=?, revision=revision+1 "
                  "WHERE slot=1 AND revision=" + std::to_string(revision_);
        }
        SQLLEN size = static_cast<SQLLEN>(text.size());
        SQLLEN affected = 0;
        bool ok = SQL_SUCCEEDED(SQLPrepareA(statement_, reinterpret_cast<SQLCHAR*>(sql.data()), SQL_NTS)) &&
            SQL_SUCCEEDED(SQLBindParameter(statement_, 1, SQL_PARAM_INPUT, SQL_C_BINARY, SQL_LONGVARBINARY,
                                           text.size(), 0, text.data(), size, &size)) &&
            SQL_SUCCEEDED(SQLExecute(statement_)) && SQL_SUCCEEDED(SQLRowCount(statement_, &affected));
        SQLFreeStmt(statement_, SQL_CLOSE);
        SQLFreeStmt(statement_, SQL_RESET_PARAMS);
        if (!ok || affected != 1) return finish("MySQL 写入失败或数据版本已变化，请重新打开");

        std::string check;
        std::int64_t next = 0;
        auto error = read(next, check);
        if (!error.empty() || next != revision_ + 1 || text != check) return finish("MySQL 回读核对失败");
        error = finish({});
        if (error.empty()) revision_ = next;
        return error;
    }

private:
    SQLHENV environment_ = SQL_NULL_HENV;
    SQLHDBC connection_ = SQL_NULL_HDBC;
    SQLHSTMT statement_ = SQL_NULL_HSTMT;
    std::int64_t revision_ = 0;
    bool ready_ = false;

    bool execute(std::string sql)
    {
        return SQL_SUCCEEDED(SQLExecDirectA(statement_, reinterpret_cast<SQLCHAR*>(sql.data()), SQL_NTS));
    }

    std::string connect()
    {
        char settings[2048] = {};
        const DWORD n = GetEnvironmentVariableA("SMARTTRANSIT_MYSQL", settings, sizeof(settings));
        if (!n || n >= sizeof(settings)) return "请先设置 SMARTTRANSIT_MYSQL，指定本机 MySQL ODBC 数据源";
        if (!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &environment_)) ||
            !SQL_SUCCEEDED(SQLSetEnvAttr(environment_, SQL_ATTR_ODBC_VERSION,
                                         reinterpret_cast<SQLPOINTER>(SQL_OV_ODBC3), 0)) ||
            !SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_DBC, environment_, &connection_))) return "无法初始化 ODBC";
        SQLSetConnectAttr(connection_, SQL_ATTR_LOGIN_TIMEOUT, reinterpret_cast<SQLPOINTER>(5), 0);
        const auto connected = SQLDriverConnectA(connection_, nullptr, reinterpret_cast<SQLCHAR*>(settings),
                                                  SQL_NTS, nullptr, 0, nullptr, SQL_DRIVER_NOPROMPT);
        SecureZeroMemory(settings, sizeof(settings));
        if (!SQL_SUCCEEDED(connected)) return "MySQL 连接失败，请检查驱动、数据库和连接配置";
        SQLCHAR name[128] = {};
        if (!SQL_SUCCEEDED(SQLGetInfoA(connection_, SQL_DBMS_NAME, name, sizeof(name), nullptr))) {
            return "无法核对数据库类型";
        }
        const std::string dbms(reinterpret_cast<char*>(name));
        if (dbms.find("MySQL") == std::string::npos && dbms.find("MariaDB") == std::string::npos) {
            return "请使用 MySQL 类型的数据源";
        }
        if (!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_STMT, connection_, &statement_)) ||
            !execute("CREATE TABLE IF NOT EXISTS smarttransit_snapshot (slot TINYINT PRIMARY KEY, "
                     "revision BIGINT NOT NULL, payload LONGBLOB NOT NULL) ENGINE=InnoDB")) {
            return "无法打开 MySQL 存档表";
        }
        SQLFreeStmt(statement_, SQL_CLOSE);
        ready_ = SQL_SUCCEEDED(SQLSetConnectAttr(connection_, SQL_ATTR_AUTOCOMMIT,
                                                  reinterpret_cast<SQLPOINTER>(SQL_AUTOCOMMIT_OFF), 0));
        return ready_ ? "" : "无法启用 MySQL 事务";
    }

    std::string read(std::int64_t& revision, std::string& text)
    {
        revision = 0;
        if (!execute("SELECT revision, payload FROM smarttransit_snapshot WHERE slot=1")) {
            return "读取 MySQL 存档失败";
        }
        const auto fetched = SQLFetch(statement_);
        if (fetched == SQL_NO_DATA) {
            SQLFreeStmt(statement_, SQL_CLOSE);
            return {};
        }
        SQLLEN length = 0;
        std::vector<char> buffer(maxSnapshotBytes);
        bool ok = SQL_SUCCEEDED(fetched) &&
            SQL_SUCCEEDED(SQLGetData(statement_, 1, SQL_C_SBIGINT, &revision, sizeof(revision), &length)) &&
            length != SQL_NULL_DATA && revision > 0 &&
            SQLGetData(statement_, 2, SQL_C_BINARY, buffer.data(), static_cast<SQLLEN>(buffer.size()),
                       &length) == SQL_SUCCESS && length > 0 && length <= static_cast<SQLLEN>(buffer.size());
        SQLFreeStmt(statement_, SQL_CLOSE);
        if (!ok) return "MySQL 存档为空、过大或格式无效";
        text.assign(buffer.data(), static_cast<std::size_t>(length));
        return {};
    }

    std::string finish(const std::string& error)
    {
        if (!SQL_SUCCEEDED(SQLEndTran(SQL_HANDLE_DBC, connection_, error.empty() ? SQL_COMMIT : SQL_ROLLBACK))) {
            ready_ = false;
            return "无法确认 MySQL 事务状态，请重新打开";
        }
        return error;
    }
};
#else
class MySqlStore final : public TransitStore {
public:
    std::string load(TransitTables&, bool&) override { return "MySQL 适配器需要 Windows ODBC"; }
    std::string save(const TransitTables&) override { return "MySQL 适配器需要 Windows ODBC"; }
};
#endif

} // namespace

std::unique_ptr<TransitStore> mysqlStore()
{
    return std::make_unique<MySqlStore>();
}

} // namespace smarttransit
