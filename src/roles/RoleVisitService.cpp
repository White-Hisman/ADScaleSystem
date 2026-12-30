#include "RoleVisitService.h"

#include "data/DbConnection.h"
#include "data/Dao.h"
#include "services/SqlPatientService.h"

#include <QDate>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariantMap>

namespace ads {

namespace {

constexpr int kBaselineType = 1;
constexpr int kFollowUpType = 2;
constexpr int kStatusActive = 1;
constexpr int kStatusDone = 2;

int visitIdForUuid(const QString &uuid, QString *err = nullptr)
{
    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral("SELECT visit_id FROM t_visit WHERE visit_uuid = ?"));
    query.addBindValue(uuid);
    if (!query.exec()) {
        if (err) *err = QStringLiteral("查询随访失败：%1").arg(query.lastError().text());
        return 0;
    }
    if (!query.next()) {
        if (err) *err = QStringLiteral("未找到该随访。");
        return 0;
    }
    return query.value(0).toInt();
}

} // namespace

RoleVisitService::RoleVisitService(QObject *parent)
    : IVisitService(parent)
{
}

QVector<VisitRecord> RoleVisitService::listVisits(const QString &patientUuid) const
{
    QVector<VisitRecord> result;
    if (!DbConnection::instance().isOpen())
        return result;

    QSqlQuery query(DbConnection::instance().database());
    QString sql = QStringLiteral(
        "SELECT v.visit_uuid, p.patient_uuid, v.visit_type, v.visit_date, v.status, v.remark "
        "FROM t_visit v JOIN t_patient p ON p.patient_id = v.patient_id ");
    if (!patientUuid.isEmpty())
        sql += QStringLiteral("WHERE p.patient_uuid = ? ");
    sql += QStringLiteral("ORDER BY v.visit_date, v.visit_id");
    query.prepare(sql);
    if (!patientUuid.isEmpty())
        query.addBindValue(patientUuid);
    if (!query.exec())
        return result;

    while (query.next()) {
        VisitRecord record;
        record.uuid = query.value(0).toString();
        record.patientUuid = query.value(1).toString();
        record.type = query.value(2).toInt() == kBaselineType
                          ? VisitType::Baseline : VisitType::FollowUp;
        record.date = QDate::fromString(query.value(3).toString(),
                                        QStringLiteral("yyyy-MM-dd"));
        record.status = query.value(4).toInt() == kStatusDone
                            ? QStringLiteral("已完成") : QStringLiteral("进行中");
        record.note = query.value(5).toString();
        result.append(record);
    }
    return result;
}

ServiceResult RoleVisitService::addVisit(const VisitRecord &visit)
{
    if (visit.patientUuid.isEmpty())
        return ServiceResult::failure(QStringLiteral("随访必须关联患者"));
    if (!visit.date.isValid())
        return ServiceResult::failure(QStringLiteral("随访日期不能为空"));

    QString err;
    const int patientId = SqlPatientService::patientIdForUuid(visit.patientUuid, &err);
    if (patientId <= 0)
        return ServiceResult::failure(err.isEmpty()
                                          ? QStringLiteral("找不到该患者，无法新增随访。")
                                          : err);

    QVariantMap row;
    row.insert(QStringLiteral("patient_id"), patientId);
    row.insert(QStringLiteral("visit_date"),
               visit.date.toString(QStringLiteral("yyyy-MM-dd")));
    row.insert(QStringLiteral("visit_type"),
               visit.type == VisitType::Baseline ? kBaselineType : kFollowUpType);
    row.insert(QStringLiteral("status"), kStatusActive);
    row.insert(QStringLiteral("remark"), visit.note);

    VisitDao dao;
    if (!dao.insert(row, &err))
        return ServiceResult::failure(err);
    return ServiceResult::success(row.value(QStringLiteral("visit_uuid")).toString(),
                                  QStringLiteral("已添加随访"));
}

ServiceResult RoleVisitService::updateVisit(const VisitRecord &visit)
{
    if (visit.uuid.isEmpty())
        return ServiceResult::failure(QStringLiteral("缺少随访标识"));
    if (!visit.date.isValid())
        return ServiceResult::failure(QStringLiteral("随访日期不能为空"));

    QString err;
    const int visitId = visitIdForUuid(visit.uuid, &err);
    if (visitId <= 0)
        return ServiceResult::failure(err);

    // VisitDao::update 会重写全部可编辑列，先取回原行，避免清空研究者等既有字段。
    VisitDao dao;
    QVariantMap row = dao.getById(visitId, &err);
    if (row.isEmpty())
        return ServiceResult::failure(err.isEmpty() ? QStringLiteral("未找到该随访。") : err);

    row.insert(QStringLiteral("visit_date"),
               visit.date.toString(QStringLiteral("yyyy-MM-dd")));
    row.insert(QStringLiteral("visit_type"),
               visit.type == VisitType::Baseline ? kBaselineType : kFollowUpType);
    row.insert(QStringLiteral("status"),
               visit.status == QStringLiteral("已完成") ? kStatusDone : kStatusActive);
    row.insert(QStringLiteral("remark"), visit.note);

    if (!dao.update(row, &err))
        return ServiceResult::failure(err);
    return ServiceResult::success(visit.uuid, QStringLiteral("已更新随访"));
}

ServiceResult RoleVisitService::removeVisit(const QString &uuid)
{
    if (uuid.isEmpty())
        return ServiceResult::failure(QStringLiteral("缺少随访标识"));

    const int visitId = visitIdForUuid(uuid);
    if (visitId <= 0)
        return ServiceResult::failure(QStringLiteral("未找到该随访。"));

    // 已分配待填任务的随访不允许删除，避免留下孤儿任务。
    QSqlQuery check(DbConnection::instance().database());
    check.prepare(QStringLiteral("SELECT COUNT(*) FROM t_fill_code WHERE visit_uuid = ?"));
    check.addBindValue(uuid);
    if (check.exec() && check.next() && check.value(0).toInt() > 0)
        return ServiceResult::failure(QStringLiteral("该随访已有关联的待填任务，不能删除。"));

    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral("DELETE FROM t_visit WHERE visit_uuid = ?"));
    query.addBindValue(uuid);
    if (!query.exec())
        return ServiceResult::failure(QStringLiteral("删除随访失败：%1")
                                          .arg(query.lastError().text()));
    if (query.numRowsAffected() == 0)
        return ServiceResult::failure(QStringLiteral("未找到该随访。"));
    return ServiceResult::success(uuid, QStringLiteral("已删除随访"));
}

} // namespace ads
