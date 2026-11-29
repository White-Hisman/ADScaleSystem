#ifndef DAO_H
#define DAO_H

#include <QVariantMap>
#include <QList>
#include <QString>

class QSqlQuery;

/**
 * @brief 数据访问层（第三阶段：医院 / 患者 / 随访）
 *
 * 设计说明：
 *  - 每个 Dao 只负责一张表的增删改查；
 *  - 入参/出参统一用 QVariantMap，字段名与 schema.sql 列名一致；
 *  - 新增记录由 Dao 生成 UUID、时间戳与版本号；
 *  - 患者删除为软删除（is_deleted=1），不物理删行；
 *  - 查询默认过滤已软删除记录。
 */

// -----------------------------------------------------------------------------
// 医院 Dao
// -----------------------------------------------------------------------------
class HospitalDao
{
public:
    bool insert(QVariantMap &record, QString *err = nullptr);
    bool update(const QVariantMap &record, QString *err = nullptr);
    QVariantMap getById(int hospitalId, QString *err = nullptr);
    QList<QVariantMap> listAll(QString *err = nullptr);
};

// -----------------------------------------------------------------------------
// 患者 Dao
// -----------------------------------------------------------------------------
class PatientDao
{
public:
    bool insert(QVariantMap &record, QString *err = nullptr);
    bool update(const QVariantMap &record, QString *err = nullptr);
    bool softDelete(int patientId, QString *err = nullptr);

    QVariantMap getById(int patientId, QString *err = nullptr);
    QVariantMap getByUuid(const QString &uuid, QString *err = nullptr);

    /**
     * @brief 多条件查询患者
     * @param keyword 姓名/证件号/手机号模糊关键词（可空）
     * @param hospitalId 医院过滤（可传 -1 表示不过滤）
     */
    QList<QVariantMap> search(const QString &keyword, int hospitalId, QString *err = nullptr);
};

// -----------------------------------------------------------------------------
// 随访 Dao
// -----------------------------------------------------------------------------
class VisitDao
{
public:
    bool insert(QVariantMap &record, QString *err = nullptr);
    bool update(const QVariantMap &record, QString *err = nullptr);

    QVariantMap getById(int visitId, QString *err = nullptr);
    QList<QVariantMap> listByPatient(int patientId, QString *err = nullptr);
    QList<QVariantMap> listByHospital(int hospitalId, QString *err = nullptr);

    // 取某患者最新一次随访（按 visit_date、visit_id 倒序）
    QVariantMap latestByPatient(int patientId, QString *err = nullptr);
};

#endif // DAO_H
