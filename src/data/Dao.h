#ifndef ADS_DAO_H
#define ADS_DAO_H

#include <QList>
#include <QString>
#include <QVariantMap>

namespace ads {

// 数据访问层（第三阶段：医院 / 患者 / 随访），C 负责。
//
// 设计说明：
//  - 每个 Dao 只负责一张表的增删改查，SQL 只出现在 Dao.cpp；
//  - 入参/出参统一用 QVariantMap，键名与 schema.sql 列名完全一致，
//    便于后续各模块的界面直接搬运控件值，不必为每张表另建结构体；
//  - 新增记录由 Dao 生成 UUID、时间戳、版本号，调用方不必关心；
//  - 患者删除为软删除（is_deleted=1），不物理删行；
//  - 查询默认过滤已软删除记录；
//  - 所有失败都通过 err 回传出中文原因，不抛异常。
//
// 约定：返回空 QVariantMap 表示"没有找到"；err 区分"未找到"与"出错"。

// -----------------------------------------------------------------------------
// 医院 Dao
// -----------------------------------------------------------------------------
class HospitalDao
{
public:
    // 必填：hospital_code、hospital_name。成功后把 hospital_id / hospital_uuid 写回 record。
    bool insert(QVariantMap &record, QString *err = nullptr);
    // 必填：hospital_id。row_version 自增。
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
    // 必填：hospital_id、name。
    bool insert(QVariantMap &record, QString *err = nullptr);
    // 必填：patient_id。
    bool update(const QVariantMap &record, QString *err = nullptr);
    bool softDelete(int patientId, QString *err = nullptr);

    QVariantMap getById(int patientId, QString *err = nullptr);
    QVariantMap getByUuid(const QString &uuid, QString *err = nullptr);

    /**
     * @brief 多条件查询患者（医院 + 关键词）
     * @param keyword    姓名/院内编号/证件号/手机号/微信号 模糊关键词，可空
     * @param hospitalId 医院过滤，<=0 表示不过滤
     * @param err        错误信息
     * @note 关键词中的 % _ \ 会被转义，按字面量匹配。
     */
    QList<QVariantMap> search(const QString &keyword, int hospitalId, QString *err = nullptr);
};

// -----------------------------------------------------------------------------
// 随访 Dao
// -----------------------------------------------------------------------------
class VisitDao
{
public:
    // 必填：patient_id、visit_date。hospital_id 缺省时按患者所属医院补齐；
    // visit_seq 缺省时自动接在该患者已有随访之后。
    bool insert(QVariantMap &record, QString *err = nullptr);
    // 必填：visit_id。
    bool update(const QVariantMap &record, QString *err = nullptr);

    QVariantMap getById(int visitId, QString *err = nullptr);
    QList<QVariantMap> listByPatient(int patientId, QString *err = nullptr);
    QList<QVariantMap> listByHospital(int hospitalId, QString *err = nullptr);

    // 取某患者最新一次随访（按 visit_date、visit_id 倒序）。
    QVariantMap latestByPatient(int patientId, QString *err = nullptr);
};

} // namespace ads

#endif // ADS_DAO_H