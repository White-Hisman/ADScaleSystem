#include "data/DbConnection.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QVariant>

namespace ads {

namespace {
const char kConnectionName[] = "adscale_sqlite";
} // namespace

DbConnection &DbConnection::instance()
{
    // 刻意用 new 构造、不回收：单例的析构发生在 main() 返回之后的静态析构阶段，
    // 此时 QCoreApplication 已经销毁、Qt 的 SQL 插件也可能已卸载，
    // 再去 close()/removeDatabase() 会在退出瞬间崩溃（已实测 SIGSEGV）。
    // 进程退出时由操作系统回收，这是 Qt 单例的常见写法。
    static DbConnection *inst = new DbConnection();
    return *inst;
}

QString DbConnection::connectionName()
{
    return QString::fromLatin1(kConnectionName);
}

DbConnection::DbConnection()
    : m_isOpen(false)
{
}

DbConnection::~DbConnection()
{
    close();
}

bool DbConnection::open(const QString &dbFilePath, const QString &schemaSource)
{
    if (dbFilePath.trimmed().isEmpty()) {
        m_lastError = QStringLiteral("数据库路径为空，无法打开。");
        return false;
    }

    const bool isMemory = (dbFilePath == QStringLiteral(":memory:"));

    // 已打开且路径未变：直接复用，避免重复执行建库脚本。
    if (m_isOpen && m_databasePath == dbFilePath) {
        return true;
    }
    if (m_isOpen) {
        close();
    }
    m_lastError.clear();

    // 目标目录可能不存在（首次启动、用户清空数据目录后）。
    if (!isMemory) {
        const QString dir = QFileInfo(dbFilePath).absolutePath();
        if (!dir.isEmpty() && !QDir().mkpath(dir)) {
            m_lastError = QStringLiteral("无法创建数据库目录：%1").arg(dir);
            return false;
        }
    }

    // Qt6 的 SQLite 驱动作为插件提供；缺失时给出明确提示，而不是笼统的 "Driver not loaded"。
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        m_lastError = QStringLiteral(
            "Qt SQL 驱动 QSQLITE 不可用。请确认已安装 Qt6 Sql 模块"
            "（Windows 上为 Qt6Sql.dll 与 sqldrivers/qsqlite.dll）并已链接 Qt::Sql。");
        return false;
    }

    // 说明：下面用一层作用域包住局部 QSqlDatabase，保证失败清理时
    // 句柄已析构再 removeDatabase，避免 Qt 的 "still in use" 警告。
    bool succeeded = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                                    QString::fromLatin1(kConnectionName));
        db.setDatabaseName(dbFilePath);

        if (!db.open()) {
            m_lastError = QStringLiteral("打开数据库失败：%1").arg(db.lastError().text());
        } else {
            // 连接级设置：外键必须显式开启（SQLite 默认关闭）；
            // busy_timeout 缓解界面与后台任务同时写库时的 SQLITE_BUSY。
            succeeded = execPragma(QStringLiteral("PRAGMA foreign_keys = ON"));

            if (succeeded && !isMemory) {
                // 内存库不支持 WAL；文件库开启 WAL，读写并发更稳。失败不致命，只告警。
                if (!execPragma(QStringLiteral("PRAGMA journal_mode = WAL"))) {
                    qWarning() << "[db] 开启 WAL 失败（继续使用默认日志模式）：" << m_lastError;
                    m_lastError.clear();
                }
            }
            if (succeeded && !execPragma(QStringLiteral("PRAGMA busy_timeout = 5000"))) {
                qWarning() << "[db] 设置 busy_timeout 失败：" << m_lastError;
                m_lastError.clear();
            }

            // 建库 / 升级脚本。脚本幂等，因此每次启动都执行，可在不写迁移代码的前提下
            // 补齐后续阶段新增的表（新增表用 CREATE TABLE IF NOT EXISTS 追加即可）。
            QString script;
            if (succeeded) {
                succeeded = readSchemaScript(schemaSource, &script);
            }
            if (succeeded) {
                succeeded = applySchema(script);
            }
            if (!succeeded && db.isOpen()) {
                db.close();
            }
        }
    }

    if (!succeeded) {
        QSqlDatabase::removeDatabase(QString::fromLatin1(kConnectionName));
        return false;
    }

    m_databasePath = dbFilePath;
    m_isOpen = true;
    m_lastError.clear();
    return true;
}

bool DbConnection::readSchemaScript(const QString &schemaSource, QString *sql)
{
    QFile file(schemaSource);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        m_lastError = QStringLiteral("无法打开建库脚本：%1（%2）")
                          .arg(schemaSource, file.errorString());
        return false;
    }
    // 统一按 UTF-8 读取：脚本含中文表注释，不能依赖系统代码页。
    *sql = QString::fromUtf8(file.readAll());
    file.close();
    if (sql->trimmed().isEmpty()) {
        m_lastError = QStringLiteral("建库脚本内容为空：%1").arg(schemaSource);
        return false;
    }
    return true;
}

bool DbConnection::applySchema(const QString &sql)
{
    const QStringList statements = splitStatements(sql);
    if (statements.isEmpty()) {
        m_lastError = QStringLiteral("建库脚本未解析出可执行语句。");
        return false;
    }

    QSqlDatabase db = database();
    if (!db.isOpen()) {
        m_lastError = QStringLiteral("数据库未打开，无法执行建库脚本。");
        return false;
    }

    // 整体包在事务里：中途失败则回滚，避免留下"建了一半"的库。
    if (!db.transaction()) {
        m_lastError = QStringLiteral("建库事务开启失败：%1").arg(db.lastError().text());
        return false;
    }

    QSqlQuery query(db);
    int index = 0;
    for (const QString &stmt : statements) {
        ++index;
        if (!query.exec(stmt)) {
            m_lastError = QStringLiteral("建库脚本第 %1 条语句执行失败：%2\nSQL：%3")
                              .arg(index)
                              .arg(query.lastError().text(), stmt.left(160));
            db.rollback();
            return false;
        }
    }

    if (!db.commit()) {
        m_lastError = QStringLiteral("建库事务提交失败：%1").arg(db.lastError().text());
        db.rollback();
        return false;
    }
    return true;
}

QStringList DbConnection::splitStatements(const QString &script)
{
    QStringList statements;
    QString current;
    current.reserve(256);

    bool inSingleQuote = false;
    bool inDoubleQuote = false;
    bool inLineComment = false;

    const int n = script.size();
    for (int i = 0; i < n; ++i) {
        const QChar ch = script.at(i);

        if (inLineComment) {
            if (ch == QLatin1Char('\n')) {
                inLineComment = false;
                current.append(ch);
            }
            continue;
        }

        if (!inSingleQuote && !inDoubleQuote && ch == QLatin1Char('-')
            && i + 1 < n && script.at(i + 1) == QLatin1Char('-')) {
            inLineComment = true;
            ++i; // 跳过第二个 '-'
            continue;
        }

        if (ch == QLatin1Char('\'') && !inDoubleQuote) {
            inSingleQuote = !inSingleQuote;
        } else if (ch == QLatin1Char('"') && !inSingleQuote) {
            inDoubleQuote = !inDoubleQuote;
        }

        if (ch == QLatin1Char(';') && !inSingleQuote && !inDoubleQuote) {
            const QString stmt = current.trimmed();
            if (!stmt.isEmpty()) {
                statements.append(stmt);
            }
            current.clear();
            continue;
        }

        current.append(ch);
    }

    const QString tail = current.trimmed();
    if (!tail.isEmpty()) {
        statements.append(tail);
    }
    return statements;
}

bool DbConnection::execPragma(const QString &pragma)
{
    QSqlDatabase db = database();
    QSqlQuery query(db);
    if (!query.exec(pragma)) {
        m_lastError = QStringLiteral("执行 %1 失败：%2").arg(pragma, query.lastError().text());
        return false;
    }
    return true;
}

void DbConnection::close()
{
    if (!QSqlDatabase::contains(QString::fromLatin1(kConnectionName))) {
        m_isOpen = false;
        m_databasePath.clear();
        return;
    }

    // 先把本地句柄释放掉，再移除连接；否则 Qt 会警告
    // "connection is still in use, all queries will cease to work"。
    {
        QSqlDatabase db = QSqlDatabase::database(QString::fromLatin1(kConnectionName), false);
        if (db.isOpen()) {
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(QString::fromLatin1(kConnectionName));

    m_isOpen = false;
    m_databasePath.clear();
}

bool DbConnection::isOpen() const
{
    return m_isOpen && database().isOpen();
}

bool DbConnection::beginTransaction()
{
    QSqlDatabase db = database();
    if (!db.isOpen()) {
        m_lastError = QStringLiteral("数据库未打开，无法开启事务。");
        return false;
    }
    if (!db.transaction()) {
        m_lastError = QStringLiteral("开启事务失败：%1").arg(db.lastError().text());
        return false;
    }
    return true;
}

bool DbConnection::commit()
{
    QSqlDatabase db = database();
    if (!db.isOpen()) {
        m_lastError = QStringLiteral("数据库未打开，无法提交事务。");
        return false;
    }
    if (!db.commit()) {
        m_lastError = QStringLiteral("提交事务失败：%1").arg(db.lastError().text());
        return false;
    }
    return true;
}

bool DbConnection::rollback()
{
    QSqlDatabase db = database();
    if (!db.isOpen()) {
        m_lastError = QStringLiteral("数据库未打开，无法回滚事务。");
        return false;
    }
    if (!db.rollback()) {
        m_lastError = QStringLiteral("回滚事务失败：%1").arg(db.lastError().text());
        return false;
    }
    return true;
}

QString DbConnection::lastError() const
{
    return m_lastError;
}

QString DbConnection::databasePath() const
{
    return m_databasePath;
}

QSqlDatabase DbConnection::database() const
{
    return QSqlDatabase::database(QString::fromLatin1(kConnectionName), false);
}

} // namespace ads