#ifndef DBCONNECTION_H
#define DBCONNECTION_H

#include <QString>
#include <QSqlDatabase>

/**
 * @brief SQLite 数据库连接与初始化类（第三阶段）
 *
 * 职责：
 *  1. 打开/关闭本地 SQLite 库文件；
 *  2. 首次启动执行 schema.sql 完成建库与字典初始化；
 *  3. 提供事务开关与最近错误信息，供数据访问类（DAO）调用。
 *
 * 说明：本类为进程内单例，连接名固定，避免 Qt 重复注册同名数据库连接。
 */
class DbConnection
{
public:
    // 获取单例
    static DbConnection &instance();

    /**
     * @brief 打开数据库
     * @param dbFilePath 库文件完整路径（离线本地文件）
     * @param schemaSqlPath 建库脚本路径（schema.sql），首次建库时执行
     * @return 是否成功
     */
    bool open(const QString &dbFilePath, const QString &schemaSqlPath);

    void close();
    bool isOpen() const;

    // 事务控制
    bool beginTransaction();
    bool commit();
    bool rollback();

    // 最近一次错误信息
    QString lastError() const;

    // 底层数据库对象引用（DAO 取连接用）
    QSqlDatabase database() const;

private:
    DbConnection();
    ~DbConnection();
    DbConnection(const DbConnection &) = delete;
    DbConnection &operator=(const DbConnection &) = delete;

    bool executeSchemaFile(const QString &schemaSqlPath);

    QString m_lastError;
    bool    m_isOpen;
};

#endif // DBCONNECTION_H
