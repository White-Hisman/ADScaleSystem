#include "DbConnection.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QFile>
#include <QTextStream>
#include <QVariant>
#include <QDebug>

static const QString CONNECTION_NAME = "ad_scale_db";

DbConnection &DbConnection::instance()
{
    static DbConnection inst;
    return inst;
}

DbConnection::DbConnection() : m_isOpen(false)
{
}

DbConnection::~DbConnection()
{
    close();
}

bool DbConnection::open(const QString &dbFilePath, const QString &schemaSqlPath)
{
    if (m_isOpen) {
        return true;
    }

    // 若已有同名连接先移除，避免重复打开
    if (QSqlDatabase::contains(CONNECTION_NAME)) {
        QSqlDatabase::removeDatabase(CONNECTION_NAME);
    }

    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", CONNECTION_NAME);
    db.setDatabaseName(dbFilePath);

    if (!db.open()) {
        m_lastError = db.lastError().text();
        return false;
    }

    // 开启外键约束（SQLite 默认关闭，必须显式打开）
    QSqlQuery query(db);
    query.exec("PRAGMA foreign_keys = ON;");

    // 首次建库：执行初始化脚本
    if (!executeSchemaFile(schemaSqlPath)) {
        db.close();
        return false;
    }

    m_isOpen = true;
    m_lastError.clear();
    return true;
}

bool DbConnection::executeSchemaFile(const QString &schemaSqlPath)
{
    QFile file(schemaSqlPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        m_lastError = QString("无法打开建库脚本：%1").arg(schemaSqlPath);
        return false;
    }

    QTextStream in(&file);
    QString sql = in.readAll();
    file.close();

    QSqlDatabase db = database();
    QSqlQuery query(db);

    // SQLite 可一次执行多条语句；逐段按分号执行更利于定位错误
    const QStringList statements = sql.split(";", Qt::SkipEmptyParts);
    for (const QString &stmt : statements) {
        QString trimmed = stmt.trimmed();
        if (trimmed.isEmpty()) {
            continue;
        }
        if (!query.exec(trimmed)) {
            m_lastError = QString("建库脚本执行失败：%1\nSQL：%2")
                              .arg(query.lastError().text(), trimmed.left(120));
            return false;
        }
    }
    return true;
}

void DbConnection::close()
{
    if (QSqlDatabase::contains(CONNECTION_NAME)) {
        QSqlDatabase db = QSqlDatabase::database(CONNECTION_NAME);
        if (db.isOpen()) {
            db.close();
        }
        QSqlDatabase::removeDatabase(CONNECTION_NAME);
    }
    m_isOpen = false;
}

bool DbConnection::isOpen() const
{
    return m_isOpen;
}

bool DbConnection::beginTransaction()
{
    return database().transaction();
}

bool DbConnection::commit()
{
    return database().commit();
}

bool DbConnection::rollback()
{
    return database().rollback();
}

QString DbConnection::lastError() const
{
    return m_lastError;
}

QSqlDatabase DbConnection::database() const
{
    return QSqlDatabase::database(CONNECTION_NAME);
}
