#ifndef ADS_DBCONNECTION_H
#define ADS_DBCONNECTION_H

#include <QSqlDatabase>
#include <QString>
#include <QStringList>

namespace ads {

// SQLite 数据库连接与初始化（第三阶段，C 负责）。
//
// 职责：
//   1. 打开/关闭本地 SQLite 库文件（离线单文件，位于用户数据目录）；
//   2. 首次启动以及每次启动都执行 schema.sql，完成建表与字典初始化；
//   3. 提供事务开关与最近错误信息，供数据访问类（DAO）调用。
//
// 设计要点：
//   - 进程内单例，连接名固定，避免 Qt 重复注册同名连接；
//   - 建库脚本必须是幂等的，脚本本身用 CREATE TABLE IF NOT EXISTS /
//     INSERT OR IGNORE 保证重复执行不报错、不产生重复数据；
//   - 所有 SQL 执行失败都通过 lastError() 暴露，不抛异常，便于界面提示。
class DbConnection
{
public:
    // 建库脚本默认从 Qt 资源读取（编译进可执行文件，与工作目录无关）。
    static constexpr const char *kDefaultSchemaSource = ":/db/schema.sql";

    static DbConnection &instance();

    // Qt 连接名，仅调试与测试用。
    static QString connectionName();

    /**
     * @brief 打开数据库
     * @param dbFilePath   库文件完整路径；传 ":memory:" 建立内存库（自测用）
     * @param schemaSource 建库脚本来源：":/db/schema.sql" 走资源，
     *                     其他值按文件系统路径打开，便于临时覆盖
     * @return 是否成功
     *
     * 重复调用说明：同一路径已打开时直接返回 true；路径变化时先关闭再重开。
     */
    bool open(const QString &dbFilePath, const QString &schemaSource = QString::fromLatin1(kDefaultSchemaSource));

    void close();
    bool isOpen() const;

    // 事务控制；失败时写入 lastError()。
    bool beginTransaction();
    bool commit();
    bool rollback();

    // 最近一次错误信息（成功时清空）。
    QString lastError() const;

    // 当前打开的文件路径（内存库返回 ":memory:"）。
    QString databasePath() const;

    // 底层数据库对象（DAO 取连接用）。未打开时返回无效对象，可用 isValid() 判断。
    QSqlDatabase database() const;

private:
    DbConnection();
    ~DbConnection();
    DbConnection(const DbConnection &) = delete;
    DbConnection &operator=(const DbConnection &) = delete;

    // 读取建库脚本文本：资源或文件系统。
    bool readSchemaScript(const QString &schemaSource, QString *sql);

    // 在一个事务里逐条执行建库语句；任一条失败则整体回滚。
    bool applySchema(const QString &sql);

    // 把脚本切成单条语句（跳过 -- 注释，忽略字符串字面量里的分号）。
    static QStringList splitStatements(const QString &script);

    // 执行 PRAGMA 并检查结果。
    bool execPragma(const QString &pragma);

    QString m_lastError;
    QString m_databasePath;
    bool    m_isOpen;
};

} // namespace ads

#endif // ADS_DBCONNECTION_H