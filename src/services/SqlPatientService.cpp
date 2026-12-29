#include "services/SqlPatientService.h"

#include "data/Dao.h"
#include "data/DbConnection.h"

#include <QDate>
#include <QDateTime>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QVariant>
#include <QVector>

namespace ads {

namespace {

// 学历文本与年限的对应表（界面用文本，t_patient 存年限）。
struct EducationStep
{
    const char *text;
    int years;
};

const EducationStep kEducationSteps[] = {
    {"未上学", 0},     {"小学", 6},      {"初中", 9},       {"高中/中专", 12},
    {"大专", 15},      {"本科", 16},     {"硕士及以上", 19}
};

QString nowText()
{
    return QDateTime::currentDateTime().toString(Qt::ISODate);
}

// 统一结果表未安装时，listPatients 仍要能用：先探测表是否存在。
bool unifiedTablesReady()
{
    QSqlQuery q(DbConnection::instance().database());
    if (!q.exec(QStringLiteral(
            "SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name='scale_response'"))) {
        return false;
    }
    return q.next() && q.value(0).toInt() > 0;
}

} // namespace

// -----------------------------------------------------------------------------
// 构造
// -----------------------------------------------------------------------------
SqlPatientService::SqlPatientService(QObject *parent)
    : IPatientService(parent)
{
}

// -----------------------------------------------------------------------------
// 静态辅助：标识解析与格式校验
// -----------------------------------------------------------------------------
bool SqlPatientService::isValidPatientId(const QString &patientUuid, QString *error)
{
    const QString id = patientUuid.trimmed();
    if (id.isEmpty()) {
        if (error) {
            *error = QStringLiteral("患者标识为空，无法写入统一结果库。");
        }
        return false;
    }
    if (id.size() > 128) {
        if (error) {
            *error = QStringLiteral("患者标识超过 128 个字符，不符合统一库口径。");
        }
        return false;
    }
    // 纯数字说明调用方把自增主键直接当成了患者标识，必须在服务层拦住。
    bool allDigits = true;
    for (const QChar &ch : id) {
        if (!ch.isDigit()) {
            allDigits = false;
            break;
        }
    }
    if (allDigits) {
        if (error) {
            *error = QStringLiteral("患者标识不能是纯数字的自增主键，请使用脱敏 UUID（t_patient.patient_uuid）。");
        }
        return false;
    }
    return true;
}

int SqlPatientService::hospitalIdForCode(const QString &hospitalCodeOrUuid, QString *err)
{
    const QString key = hospitalCodeOrUuid.trimmed();
    if (key.isEmpty()) {
        if (err) {
            *err = QStringLiteral("医院编码为空，无法定位建档医院。");
        }
        return 0;
    }
    QSqlDatabase db = DbConnection::instance().database();
    if (!db.isOpen()) {
        if (err) {
            *err = QStringLiteral("数据库未打开，无法解析医院编码。");
        }
        return 0;
    }
    // 兼容三种入参：医院编码、医院 UUID、数字主键字符串。
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT hospital_id FROM t_hospital"
        " WHERE hospital_code=:key OR hospital_uuid=:key OR CAST(hospital_id AS TEXT)=:key"
        " ORDER BY hospital_id LIMIT 1"));
    q.bindValue(QStringLiteral(":key"), key);
    if (!q.exec()) {
        if (err) {
            *err = QStringLiteral("解析医院编码失败：%1").arg(q.lastError().text());
        }
        return 0;
    }
    if (!q.next()) {
        if (err) {
            *err = QStringLiteral("未找到医院“%1”，请先在医院管理中建档。").arg(key);
        }
        return 0;
    }
    if (err) {
        err->clear();
    }
    return q.value(0).toInt();
}

int SqlPatientService::patientIdForUuid(const QString &patientUuid, QString *err)
{
    const QString uuid = patientUuid.trimmed();
    if (!isValidPatientId(uuid, err)) {
        return 0;
    }
    QSqlDatabase db = DbConnection::instance().database();
    if (!db.isOpen()) {
        if (err) {
            *err = QStringLiteral("数据库未打开，无法定位患者记录。");
        }
        return 0;
    }
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT patient_id FROM t_patient WHERE patient_uuid=:uuid AND is_deleted=0"));
    q.bindValue(QStringLiteral(":uuid"), uuid);
    if (!q.exec()) {
        if (err) {
            *err = QStringLiteral("查询患者主键失败：%1").arg(q.lastError().text());
        }
        return 0;
    }
    if (!q.next()) {
        if (err) {
            *err = QStringLiteral("未找到患者（uuid=%1），可能已被删除。").arg(uuid);
        }
        return 0;
    }
    if (err) {
        err->clear();
    }
    return q.value(0).toInt();
}

// -----------------------------------------------------------------------------
// 字典折算
// -----------------------------------------------------------------------------
QString SqlPatientService::educationText(int years)
{
    if (years <= 0) {
        return QStringLiteral("未上学");
    }
    QString best = QStringLiteral("小学");
    int bestYears = 6;
    for (const auto &step : kEducationSteps) {
        if (years >= step.years) {
            best = QString::fromUtf8(step.text);
            bestYears = step.years;
        }
    }
    // 学历文本是离散取值，年限落在两档之间时取较低的已完成学历。
    Q_UNUSED(bestYears)
    return best;
}

int SqlPatientService::educationYears(const QString &text)
{
    const QString value = text.trimmed();
    if (value.isEmpty()) {
        return -1; // 未填写，写 NULL
    }
    for (const auto &step : kEducationSteps) {
        if (value == QString::fromUtf8(step.text)) {
            return step.years;
        }
    }
    // 允许直接填数字（如“9”表示九年）。
    bool ok = false;
    const int parsed = value.toInt(&ok);
    return ok ? parsed : -1;
}

QString SqlPatientService::genderText(int code)
{
    if (code == 1) {
        return QStringLiteral("男");
    }
    if (code == 2) {
        return QStringLiteral("女");
    }
    return QString();
}

int SqlPatientService::genderCode(const QString &text)
{
    const QString value = text.trimmed();
    if (value == QStringLiteral("男") || value == QStringLiteral("1")) {
        return 1;
    }
    if (value == QStringLiteral("女") || value == QStringLiteral("2")) {
        return 2;
    }
    return -1; // 未填写，写 NULL
}

// -----------------------------------------------------------------------------
// 行 → 领域记录
// -----------------------------------------------------------------------------
PatientRecord SqlPatientService::toRecord(const QVariantMap &row)
{
    PatientRecord p;
    p.uuid = row.value(QStringLiteral("patient_uuid")).toString();
    // 统一库使用的医院标识是医院编码；编码缺失时退回 UUID，绝不回退成自增整数。
    p.hospitalId = row.value(QStringLiteral("hospital_code")).toString();
    if (p.hospitalId.isEmpty()) {
        p.hospitalId = row.value(QStringLiteral("hospital_uuid")).toString();
    }
    p.hospitalName = row.value(QStringLiteral("hospital_name")).toString();
    p.localCode = row.value(QStringLiteral("patient_no")).toString();
    p.name = row.value(QStringLiteral("name")).toString();
    p.gender = genderText(row.value(QStringLiteral("gender")).toInt());
    p.birth = QDate::fromString(row.value(QStringLiteral("birth_date")).toString(), Qt::ISODate);
    p.idCard = row.value(QStringLiteral("id_card")).toString();
    p.phone = row.value(QStringLiteral("phone1")).toString();
    p.education = educationText(row.value(QStringLiteral("education_years")).toInt());
    p.occupation = row.value(QStringLiteral("occupation")).toString();
    p.address = row.value(QStringLiteral("address")).toString();
    p.contactName = row.value(QStringLiteral("contact_name")).toString();
    p.contactRelation = row.value(QStringLiteral("contact_relation")).toString();
    p.contactPhone = row.value(QStringLiteral("contact_phone")).toString();
    p.status = row.value(QStringLiteral("status")).toString();
    if (p.status.isEmpty()) {
        p.status = QStringLiteral("在访");
    }
    p.note = row.value(QStringLiteral("remark")).toString();
    p.createdAt = QDate::fromString(row.value(QStringLiteral("created_at")).toString().left(10), Qt::ISODate);
    p.lastVisit = QDateTime::fromString(row.value(QStringLiteral("last_visit_date")).toString(), Qt::ISODate);
    p.scaleDone = row.value(QStringLiteral("scale_done")).toInt();
    p.scaleTotal = row.value(QStringLiteral("plan_scale_total")).toInt();
    return p;
}

// -----------------------------------------------------------------------------
// 领域记录 → 列映射
// -----------------------------------------------------------------------------
QVariantMap SqlPatientService::toColumns(const PatientRecord &patient, int hospitalId, bool forInsert)
{
    QVariantMap row;
    row[QStringLiteral("hospital_id")] = hospitalId;
    row[QStringLiteral("patient_no")] = patient.localCode.trimmed();
    row[QStringLiteral("name")] = patient.name.trimmed();
    row[QStringLiteral("id_card")] = patient.idCard.trimmed();
    const int gender = genderCode(patient.gender);
    row[QStringLiteral("gender")] = gender < 0 ? QVariant() : QVariant(gender);
    row[QStringLiteral("birth_date")] =
        patient.birth.isValid() ? QVariant(patient.birth.toString(Qt::ISODate)) : QVariant();
    const int years = educationYears(patient.education);
    if (forInsert && !patient.education.trimmed().isEmpty() && years < 0) {
        // 文字学历无法识别时不写脏数据，但保留原值到备注，避免用户输入丢失。
        row[QStringLiteral("remark")] = patient.note.trimmed().isEmpty()
            ? QStringLiteral("学历：%1").arg(patient.education.trimmed())
            : QStringLiteral("%1；学历：%2").arg(patient.note.trimmed(), patient.education.trimmed());
    } else {
        row[QStringLiteral("education_years")] = years < 0 ? QVariant() : QVariant(years);
        row[QStringLiteral("remark")] = patient.note.trimmed();
    }
    row[QStringLiteral("occupation")] = patient.occupation.trimmed();
    row[QStringLiteral("address")] = patient.address.trimmed();
    row[QStringLiteral("phone1")] = patient.phone.trimmed();
    if (forInsert) {
        row[QStringLiteral("consent_signed")] = 0;
    }
    return row;
}

// -----------------------------------------------------------------------------
// 查询
// -----------------------------------------------------------------------------
QVector<PatientRecord> SqlPatientService::listPatients() const
{
    QVector<PatientRecord> out;
    QSqlDatabase db = DbConnection::instance().database();
    if (!db.isOpen()) {
        return out;
    }

    const bool unified = unifiedTablesReady();
    QString sql = QStringLiteral(
        "SELECT p.*, h.hospital_code, h.hospital_uuid, h.hospital_name,"
        "       pr.contact_name, pr.contact_relation, pr.contact_phone, pr.status,"
        "       pr.plan_scale_total,");
    sql += unified
        ? QStringLiteral(" (SELECT COUNT(*) FROM scale_response sr WHERE sr.patient_id = p.patient_uuid) AS scale_done,")
        : QStringLiteral(" 0 AS scale_done,");
    sql += QStringLiteral(
        " (SELECT MAX(v.visit_date) FROM t_visit v WHERE v.patient_id = p.patient_id) AS last_visit_date"
        " FROM t_patient p"
        " LEFT JOIN t_hospital h ON h.hospital_id = p.hospital_id"
        " LEFT JOIN t_patient_profile pr ON pr.patient_uuid = p.patient_uuid"
        " WHERE p.is_deleted = 0"
        " ORDER BY p.updated_at DESC, p.patient_id DESC");

    QSqlQuery q(db);
    if (!q.exec(sql)) {
        return out;
    }
    while (q.next()) {
        QVariantMap row;
        const QSqlRecord rec = q.record();
        for (int i = 0; i < rec.count(); ++i) {
            row.insert(rec.fieldName(i), q.value(i));
        }
        out.append(toRecord(row));
    }
    return out;
}

// -----------------------------------------------------------------------------
// 新增
// -----------------------------------------------------------------------------
ServiceResult SqlPatientService::addPatient(const PatientRecord &patient)
{
    if (patient.name.trimmed().isEmpty()) {
        return ServiceResult::failure(QStringLiteral("患者姓名不能为空"));
    }
    if (!DbConnection::instance().isOpen()) {
        return ServiceResult::failure(QStringLiteral("数据库未打开，无法新增患者"));
    }

    QString err;
    const int hospitalId = hospitalIdForCode(patient.hospitalId, &err);
    if (hospitalId <= 0) {
        return ServiceResult::failure(err);
    }

    DbConnection &db = DbConnection::instance();
    if (!db.beginTransaction()) {
        return ServiceResult::failure(db.lastError());
    }

    QVariantMap row = toColumns(patient, hospitalId, true);
    if (!PatientDao().insert(row, &err)) {
        db.rollback();
        return ServiceResult::failure(err);
    }
    const QString uuid = row.value(QStringLiteral("patient_uuid")).toString();

    // 联系人 / 状态写扩展表；失败则整体回滚，避免出现“有患者没联系人”的半截记录。
    if (!patient.contactName.trimmed().isEmpty() || !patient.contactRelation.trimmed().isEmpty()
        || !patient.contactPhone.trimmed().isEmpty()
        || (!patient.status.trimmed().isEmpty() && patient.status != QStringLiteral("在访"))
        || patient.scaleTotal > 0) {
        QSqlQuery q(db.database());
        q.prepare(QStringLiteral(
            "INSERT INTO t_patient_profile"
            " (patient_uuid, contact_name, contact_relation, contact_phone, status,"
            "  plan_scale_total, updated_at)"
            " VALUES (:uuid, :contact_name, :contact_relation, :contact_phone, :status,"
            "  :total, :updated_at)"));
        q.bindValue(QStringLiteral(":uuid"), uuid);
        q.bindValue(QStringLiteral(":contact_name"), patient.contactName.trimmed());
        q.bindValue(QStringLiteral(":contact_relation"), patient.contactRelation.trimmed());
        q.bindValue(QStringLiteral(":contact_phone"), patient.contactPhone.trimmed());
        q.bindValue(QStringLiteral(":status"),
                    patient.status.trimmed().isEmpty() ? QStringLiteral("在访") : patient.status.trimmed());
        q.bindValue(QStringLiteral(":total"), patient.scaleTotal);
        q.bindValue(QStringLiteral(":updated_at"), nowText());
        if (!q.exec()) {
            db.rollback();
            return ServiceResult::failure(
                QStringLiteral("写入患者联系人信息失败：%1").arg(q.lastError().text()));
        }
    }

    if (!db.commit()) {
        db.rollback();
        return ServiceResult::failure(db.lastError());
    }
    return ServiceResult::success(uuid, QStringLiteral("已新增患者"));
}

// -----------------------------------------------------------------------------
// 修改
// -----------------------------------------------------------------------------
ServiceResult SqlPatientService::updatePatient(const PatientRecord &patient)
{
    QString err;
    const int patientId = patientIdForUuid(patient.uuid, &err);
    if (patientId <= 0) {
        return ServiceResult::failure(err);
    }
    if (patient.name.trimmed().isEmpty()) {
        return ServiceResult::failure(QStringLiteral("患者姓名不能为空"));
    }

    const int hospitalId = hospitalIdForCode(patient.hospitalId, &err);
    if (hospitalId <= 0) {
        return ServiceResult::failure(err);
    }

    DbConnection &db = DbConnection::instance();
    if (!db.beginTransaction()) {
        return ServiceResult::failure(db.lastError());
    }

    // 先取回库中现有行作为底稿，再把本服务负责的列覆盖上去。
    // 原因：PatientDao::update 会把 t_patient 全部列一起写回（含 consent_signed、
    // researcher_name 等 NOT NULL 列），若只带部分列会把这些列写成 NULL 触发约束失败。
    QVariantMap row = PatientDao().getById(patientId, &err);
    if (row.isEmpty()) {
        db.rollback();
        return ServiceResult::failure(err.isEmpty() ? QStringLiteral("未找到要更新的患者") : err);
    }
    const QVariantMap changes = toColumns(patient, hospitalId, false);
    for (auto it = changes.constBegin(); it != changes.constEnd(); ++it) {
        row.insert(it.key(), it.value());
    }
    row[QStringLiteral("patient_id")] = patientId;
    if (!PatientDao().update(row, &err)) {
        db.rollback();
        return ServiceResult::failure(err);
    }

    QSqlQuery q(db.database());
    q.prepare(QStringLiteral(
        "INSERT INTO t_patient_profile"
        " (patient_uuid, contact_name, contact_relation, contact_phone, status,"
        "  plan_scale_total, updated_at)"
        " VALUES (:uuid, :contact_name, :contact_relation, :contact_phone, :status, :total, :updated_at)"
        " ON CONFLICT(patient_uuid) DO UPDATE SET"
        "  contact_name=excluded.contact_name,"
        "  contact_relation=excluded.contact_relation,"
        "  contact_phone=excluded.contact_phone,"
        "  status=excluded.status,"
        "  plan_scale_total=excluded.plan_scale_total,"
        "  updated_at=excluded.updated_at"));
    q.bindValue(QStringLiteral(":uuid"), patient.uuid.trimmed());
    q.bindValue(QStringLiteral(":contact_name"), patient.contactName.trimmed());
    q.bindValue(QStringLiteral(":contact_relation"), patient.contactRelation.trimmed());
    q.bindValue(QStringLiteral(":contact_phone"), patient.contactPhone.trimmed());
    q.bindValue(QStringLiteral(":status"),
                patient.status.trimmed().isEmpty() ? QStringLiteral("在访") : patient.status.trimmed());
    q.bindValue(QStringLiteral(":total"), patient.scaleTotal);
    q.bindValue(QStringLiteral(":updated_at"), nowText());
    if (!q.exec()) {
        db.rollback();
        return ServiceResult::failure(
            QStringLiteral("更新患者联系人信息失败：%1").arg(q.lastError().text()));
    }

    if (!db.commit()) {
        db.rollback();
        return ServiceResult::failure(db.lastError());
    }
    return ServiceResult::success(patient.uuid, QStringLiteral("已更新患者"));
}

// -----------------------------------------------------------------------------
// 删除（软删除，保留患者历史，避免误删后无法追溯）
// -----------------------------------------------------------------------------
ServiceResult SqlPatientService::removePatient(const QString &uuid)
{
    QString err;
    const int patientId = patientIdForUuid(uuid, &err);
    if (patientId <= 0) {
        return ServiceResult::failure(err);
    }
    if (!PatientDao().softDelete(patientId, &err)) {
        return ServiceResult::failure(err);
    }
    return ServiceResult::success(uuid, QStringLiteral("已删除患者（软删除，可在数据库中追溯）"));
}

} // namespace ads
