#include "data/Dao.h"
#include "data/DbConnection.h"

#include <QDateTime>
#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStringList>
#include <QUuid>
#include <QVariant>

namespace ads {

namespace {

QString nowTs()
{
    return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
}

QString newUuid()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

// 查询结果的一行转成 QVariantMap（键名即列名）。
QVariantMap rowToMap(const QSqlQuery &query)
{
    QVariantMap map;
    const QSqlRecord rec = query.record();
    for (int i = 0; i < rec.count(); ++i) {
        map.insert(rec.fieldName(i), query.value(i));
    }
    return map;
}

// 绑定参数：QVariant() 绑定为 SQL NULL。
void bindValue(QSqlQuery &query, const QLatin1String &placeholder, const QVariant &value)
{
    if (!value.isValid() || value.isNull()) {
        query.bindValue(placeholder, QVariant());
    } else {
        query.bindValue(placeholder, value);
    }
}

// LIKE 关键词转义：把 \ % _ 变成字面量，配合 ESCAPE '\' 使用。
QString escapeLike(const QString &keyword)
{
    QString escaped = keyword;
    escaped.replace(QLatin1String("\\"), QLatin1String("\\\\"));
    escaped.replace(QLatin1String("%"), QLatin1String("\\%"));
    escaped.replace(QLatin1String("_"), QLatin1String("\\_"));
    return escaped;
}

// 统一的前置检查：数据库必须已打开，否则 DAO 的失败原因含义会很含糊。
bool ensureOpen(QString *err)
{
    if (DbConnection::instance().isOpen()) {
        return true;
    }
    if (err) {
        *err = QStringLiteral("数据库未打开，请先调用 DbConnection::open()。");
    }
    return false;
}

// 失败原因统一走 err 回传，不在这里打日志：
// "未找到"属于正常业务结果，调用方多数不关心，避免自测/运行时刷屏。
void setErr(QString *err, const QString &message)
{
    if (err) {
        *err = message;
    }
}

// 必填字段检查，缺失时给出字段中文名，便于界面直接展示。
bool requireFields(const QVariantMap &record, const QStringList &keys,
                   const QStringList &labels, QString *err)
{
    for (int i = 0; i < keys.size(); ++i) {
        const QVariant v = record.value(keys.at(i));
        if (!v.isValid() || v.isNull() || (v.typeId() == QMetaType::QString && v.toString().trimmed().isEmpty())) {
            setErr(err, QStringLiteral("缺少必填字段：%1").arg(labels.value(i, keys.at(i))));
            return false;
        }
    }
    return true;
}

// 某患者的下一个随访序号（基线=1，之后依次递增）。
int nextVisitSeq(int patientId)
{
    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral("SELECT MAX(visit_seq) FROM t_visit WHERE patient_id=:pid"));
    query.bindValue(QLatin1String(":pid"), patientId);
    if (!query.exec() || !query.next()) {
        return 1;
    }
    const QVariant maxSeq = query.value(0);
    return (maxSeq.isNull() ? 0 : maxSeq.toInt()) + 1;
}

} // namespace

// =============================================================================
// HospitalDao
// =============================================================================
bool HospitalDao::insert(QVariantMap &record, QString *err)
{
    if (!ensureOpen(err)) {
        return false;
    }
    if (!requireFields(record, {QStringLiteral("hospital_code"), QStringLiteral("hospital_name")},
                       {QStringLiteral("医院编码"), QStringLiteral("医院名称")}, err)) {
        return false;
    }

    const QString ts = nowTs();
    record[QStringLiteral("hospital_uuid")] = newUuid();
    record[QStringLiteral("row_version")] = 1;
    record[QStringLiteral("sync_status")] = 0;
    record[QStringLiteral("created_at")] = ts;
    record[QStringLiteral("updated_at")] = ts;

    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "INSERT INTO t_hospital "
        "(hospital_uuid, hospital_code, hospital_name, address, contact_person, contact_phone, "
        " row_version, sync_status, created_at, updated_at) "
        "VALUES "
        "(:hospital_uuid, :hospital_code, :hospital_name, :address, :contact_person, :contact_phone, "
        " :row_version, :sync_status, :created_at, :updated_at)"));

    bindValue(query, QLatin1String(":hospital_uuid"), record.value(QStringLiteral("hospital_uuid")));
    bindValue(query, QLatin1String(":hospital_code"), record.value(QStringLiteral("hospital_code")));
    bindValue(query, QLatin1String(":hospital_name"), record.value(QStringLiteral("hospital_name")));
    bindValue(query, QLatin1String(":address"), record.value(QStringLiteral("address")));
    bindValue(query, QLatin1String(":contact_person"), record.value(QStringLiteral("contact_person")));
    bindValue(query, QLatin1String(":contact_phone"), record.value(QStringLiteral("contact_phone")));
    bindValue(query, QLatin1String(":row_version"), record.value(QStringLiteral("row_version")));
    bindValue(query, QLatin1String(":sync_status"), record.value(QStringLiteral("sync_status")));
    bindValue(query, QLatin1String(":created_at"), record.value(QStringLiteral("created_at")));
    bindValue(query, QLatin1String(":updated_at"), record.value(QStringLiteral("updated_at")));

    if (!query.exec()) {
        const QString raw = query.lastError().text();
        setErr(err, raw.contains(QLatin1String("UNIQUE"))
                        ? QStringLiteral("医院编码已存在：%1").arg(record.value(QStringLiteral("hospital_code")).toString())
                        : QStringLiteral("新增医院失败：%1").arg(raw));
        return false;
    }

    record[QStringLiteral("hospital_id")] = query.lastInsertId().toInt();
    if (err) {
        err->clear();
    }
    return true;
}

bool HospitalDao::update(const QVariantMap &record, QString *err)
{
    if (!ensureOpen(err)) {
        return false;
    }
    if (!requireFields(record, {QStringLiteral("hospital_id"), QStringLiteral("hospital_code"),
                                QStringLiteral("hospital_name")},
                       {QStringLiteral("医院主键"), QStringLiteral("医院编码"), QStringLiteral("医院名称")}, err)) {
        return false;
    }

    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "UPDATE t_hospital SET hospital_code=:hospital_code, hospital_name=:hospital_name, "
        "address=:address, contact_person=:contact_person, contact_phone=:contact_phone, "
        "row_version=row_version+1, updated_at=:updated_at WHERE hospital_id=:hospital_id"));

    bindValue(query, QLatin1String(":hospital_code"), record.value(QStringLiteral("hospital_code")));
    bindValue(query, QLatin1String(":hospital_name"), record.value(QStringLiteral("hospital_name")));
    bindValue(query, QLatin1String(":address"), record.value(QStringLiteral("address")));
    bindValue(query, QLatin1String(":contact_person"), record.value(QStringLiteral("contact_person")));
    bindValue(query, QLatin1String(":contact_phone"), record.value(QStringLiteral("contact_phone")));
    bindValue(query, QLatin1String(":updated_at"), nowTs());
    bindValue(query, QLatin1String(":hospital_id"), record.value(QStringLiteral("hospital_id")));

    if (!query.exec()) {
        const QString raw = query.lastError().text();
        setErr(err, raw.contains(QLatin1String("UNIQUE"))
                        ? QStringLiteral("医院编码与已有记录重复。")
                        : QStringLiteral("更新医院失败：%1").arg(raw));
        return false;
    }
    if (query.numRowsAffected() == 0) {
        setErr(err, QStringLiteral("未找到要更新的医院（hospital_id=%1）。")
                        .arg(record.value(QStringLiteral("hospital_id")).toInt()));
        return false;
    }
    if (err) {
        err->clear();
    }
    return true;
}


QVariantMap HospitalDao::getById(int hospitalId, QString *err)
{
    if (!ensureOpen(err)) {
        return {};
    }
    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral("SELECT * FROM t_hospital WHERE hospital_id=:id"));
    query.bindValue(QLatin1String(":id"), hospitalId);
    if (!query.exec()) {
        setErr(err, QStringLiteral("查询医院失败：%1").arg(query.lastError().text()));
        return {};
    }
    if (query.next()) {
        if (err) {
            err->clear();
        }
        return rowToMap(query);
    }
    setErr(err, QStringLiteral("未找到该医院。"));
    return {};
}



QList<QVariantMap> HospitalDao::listAll(QString *err)
{
    QList<QVariantMap> list;
    if (!ensureOpen(err)) {
        return list;
    }
    QSqlQuery query(DbConnection::instance().database());
    if (!query.exec(QStringLiteral("SELECT * FROM t_hospital ORDER BY hospital_code"))) {
        setErr(err, QStringLiteral("查询医院列表失败：%1").arg(query.lastError().text()));
        return list;
    }
    while (query.next()) {
        list.append(rowToMap(query));
    }
    if (err) {
        err->clear();
    }
    return list;
}


// =============================================================================
// PatientDao
// =============================================================================
bool PatientDao::insert(QVariantMap &record, QString *err)
{
    if (!ensureOpen(err)) {
        return false;
    }
    if (!requireFields(record, {QStringLiteral("hospital_id"), QStringLiteral("name")},
                       {QStringLiteral("建档医院"), QStringLiteral("姓名")}, err)) {
        return false;
    }

    const QString ts = nowTs();
    record[QStringLiteral("patient_uuid")] = newUuid();
    record[QStringLiteral("row_version")] = 1;
    record[QStringLiteral("sync_status")] = 0;
    record[QStringLiteral("is_deleted")] = 0;
    record[QStringLiteral("created_at")] = ts;
    record[QStringLiteral("updated_at")] = ts;

    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "INSERT INTO t_patient "
        "(patient_uuid, hospital_id, patient_no, name, id_card, gender, birth_date, "
        " education_years, occupation, occupation_type, marital_status, phone1, phone2, "
        " wechat, address, case_source, consent_signed, consent_date, researcher_name, "
        " diagnosis, remark, is_deleted, row_version, sync_status, created_at, updated_at) "
        "VALUES "
        "(:patient_uuid, :hospital_id, :patient_no, :name, :id_card, :gender, :birth_date, "
        " :education_years, :occupation, :occupation_type, :marital_status, :phone1, :phone2, "
        " :wechat, :address, :case_source, :consent_signed, :consent_date, :researcher_name, "
        " :diagnosis, :remark, :is_deleted, :row_version, :sync_status, :created_at, :updated_at)"));

    bindValue(query, QLatin1String(":patient_uuid"), record.value(QStringLiteral("patient_uuid")));
    bindValue(query, QLatin1String(":hospital_id"), record.value(QStringLiteral("hospital_id")));
    bindValue(query, QLatin1String(":patient_no"), record.value(QStringLiteral("patient_no")));
    bindValue(query, QLatin1String(":name"), record.value(QStringLiteral("name")));
    bindValue(query, QLatin1String(":id_card"), record.value(QStringLiteral("id_card")));
    bindValue(query, QLatin1String(":gender"), record.value(QStringLiteral("gender")));
    bindValue(query, QLatin1String(":birth_date"), record.value(QStringLiteral("birth_date")));
    bindValue(query, QLatin1String(":education_years"), record.value(QStringLiteral("education_years")));
    bindValue(query, QLatin1String(":occupation"), record.value(QStringLiteral("occupation")));
    bindValue(query, QLatin1String(":occupation_type"), record.value(QStringLiteral("occupation_type")));
    bindValue(query, QLatin1String(":marital_status"), record.value(QStringLiteral("marital_status")));
    bindValue(query, QLatin1String(":phone1"), record.value(QStringLiteral("phone1")));
    bindValue(query, QLatin1String(":phone2"), record.value(QStringLiteral("phone2")));
    bindValue(query, QLatin1String(":wechat"), record.value(QStringLiteral("wechat")));
    bindValue(query, QLatin1String(":address"), record.value(QStringLiteral("address")));
    bindValue(query, QLatin1String(":case_source"), record.value(QStringLiteral("case_source")));
    bindValue(query, QLatin1String(":consent_signed"), record.value(QStringLiteral("consent_signed")));
    bindValue(query, QLatin1String(":consent_date"), record.value(QStringLiteral("consent_date")));
    bindValue(query, QLatin1String(":researcher_name"), record.value(QStringLiteral("researcher_name")));
    bindValue(query, QLatin1String(":diagnosis"), record.value(QStringLiteral("diagnosis")));
    bindValue(query, QLatin1String(":remark"), record.value(QStringLiteral("remark")));
    bindValue(query, QLatin1String(":is_deleted"), record.value(QStringLiteral("is_deleted")));
    bindValue(query, QLatin1String(":row_version"), record.value(QStringLiteral("row_version")));
    bindValue(query, QLatin1String(":sync_status"), record.value(QStringLiteral("sync_status")));
    bindValue(query, QLatin1String(":created_at"), record.value(QStringLiteral("created_at")));
    bindValue(query, QLatin1String(":updated_at"), record.value(QStringLiteral("updated_at")));

    if (!query.exec()) {
        const QString raw = query.lastError().text();
        QString message;
        if (raw.contains(QLatin1String("uq_patient_local_code")) || raw.contains(QLatin1String("UNIQUE"))) {
            message = QStringLiteral("院内编号在该医院内已存在：%1")
                          .arg(record.value(QStringLiteral("patient_no")).toString());
        } else if (raw.contains(QLatin1String("FOREIGN KEY"))) {
            message = QStringLiteral("建档医院不存在（hospital_id=%1）。")
                          .arg(record.value(QStringLiteral("hospital_id")).toInt());
        } else {
            message = QStringLiteral("新增患者失败：%1").arg(raw);
        }
        setErr(err, message);
        return false;
    }

    record[QStringLiteral("patient_id")] = query.lastInsertId().toInt();
    if (err) {
        err->clear();
    }
    return true;
}

bool PatientDao::update(const QVariantMap &record, QString *err)
{
    if (!ensureOpen(err)) {
        return false;
    }
    if (!requireFields(record, {QStringLiteral("patient_id"), QStringLiteral("hospital_id"),
                                QStringLiteral("name")},
                       {QStringLiteral("患者主键"), QStringLiteral("建档医院"), QStringLiteral("姓名")}, err)) {
        return false;
    }

    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "UPDATE t_patient SET hospital_id=:hospital_id, patient_no=:patient_no, name=:name, "
        "id_card=:id_card, gender=:gender, birth_date=:birth_date, education_years=:education_years, "
        "occupation=:occupation, occupation_type=:occupation_type, marital_status=:marital_status, "
        "phone1=:phone1, phone2=:phone2, wechat=:wechat, address=:address, case_source=:case_source, "
        "consent_signed=:consent_signed, consent_date=:consent_date, researcher_name=:researcher_name, "
        "diagnosis=:diagnosis, remark=:remark, row_version=row_version+1, updated_at=:updated_at "
        "WHERE patient_id=:patient_id AND is_deleted=0"));

    bindValue(query, QLatin1String(":hospital_id"), record.value(QStringLiteral("hospital_id")));
    bindValue(query, QLatin1String(":patient_no"), record.value(QStringLiteral("patient_no")));
    bindValue(query, QLatin1String(":name"), record.value(QStringLiteral("name")));
    bindValue(query, QLatin1String(":id_card"), record.value(QStringLiteral("id_card")));
    bindValue(query, QLatin1String(":gender"), record.value(QStringLiteral("gender")));
    bindValue(query, QLatin1String(":birth_date"), record.value(QStringLiteral("birth_date")));
    bindValue(query, QLatin1String(":education_years"), record.value(QStringLiteral("education_years")));
    bindValue(query, QLatin1String(":occupation"), record.value(QStringLiteral("occupation")));
    bindValue(query, QLatin1String(":occupation_type"), record.value(QStringLiteral("occupation_type")));
    bindValue(query, QLatin1String(":marital_status"), record.value(QStringLiteral("marital_status")));
    bindValue(query, QLatin1String(":phone1"), record.value(QStringLiteral("phone1")));
    bindValue(query, QLatin1String(":phone2"), record.value(QStringLiteral("phone2")));
    bindValue(query, QLatin1String(":wechat"), record.value(QStringLiteral("wechat")));
    bindValue(query, QLatin1String(":address"), record.value(QStringLiteral("address")));
    bindValue(query, QLatin1String(":case_source"), record.value(QStringLiteral("case_source")));
    bindValue(query, QLatin1String(":consent_signed"), record.value(QStringLiteral("consent_signed")));
    bindValue(query, QLatin1String(":consent_date"), record.value(QStringLiteral("consent_date")));
    bindValue(query, QLatin1String(":researcher_name"), record.value(QStringLiteral("researcher_name")));
    bindValue(query, QLatin1String(":diagnosis"), record.value(QStringLiteral("diagnosis")));
    bindValue(query, QLatin1String(":remark"), record.value(QStringLiteral("remark")));
    bindValue(query, QLatin1String(":updated_at"), nowTs());
    bindValue(query, QLatin1String(":patient_id"), record.value(QStringLiteral("patient_id")));

    if (!query.exec()) {
        const QString raw = query.lastError().text();
        QString message;
        if (raw.contains(QLatin1String("uq_patient_local_code")) || raw.contains(QLatin1String("UNIQUE"))) {
            message = QStringLiteral("院内编号在该医院内已存在：%1")
                          .arg(record.value(QStringLiteral("patient_no")).toString());
        } else if (raw.contains(QLatin1String("FOREIGN KEY"))) {
            message = QStringLiteral("建档医院不存在（hospital_id=%1）。")
                          .arg(record.value(QStringLiteral("hospital_id")).toInt());
        } else {
            message = QStringLiteral("更新患者失败：%1").arg(raw);
        }
        setErr(err, message);
        return false;
    }
    if (query.numRowsAffected() == 0) {
        setErr(err, QStringLiteral("未找到要更新的患者（patient_id=%1），可能已被删除。")
                        .arg(record.value(QStringLiteral("patient_id")).toInt()));
        return false;
    }
    if (err) {
        err->clear();
    }
    return true;
}

bool PatientDao::softDelete(int patientId, QString *err)
{
    if (!ensureOpen(err)) {
        return false;
    }
    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "UPDATE t_patient SET is_deleted=1, row_version=row_version+1, updated_at=:updated_at "
        "WHERE patient_id=:id AND is_deleted=0"));
    query.bindValue(QLatin1String(":updated_at"), nowTs());
    query.bindValue(QLatin1String(":id"), patientId);

    if (!query.exec()) {
        setErr(err, QStringLiteral("删除患者失败：%1").arg(query.lastError().text()));
        return false;
    }
    if (query.numRowsAffected() == 0) {
        setErr(err, QStringLiteral("未找到要删除的患者（patient_id=%1），可能已删除。").arg(patientId));
        return false;
    }
    if (err) {
        err->clear();
    }
    return true;
}

QVariantMap PatientDao::getById(int patientId, QString *err)
{
    if (!ensureOpen(err)) {
        return {};
    }
    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral("SELECT * FROM t_patient WHERE patient_id=:id AND is_deleted=0"));
    query.bindValue(QLatin1String(":id"), patientId);
    if (!query.exec()) {
        setErr(err, QStringLiteral("查询患者失败：%1").arg(query.lastError().text()));
        return {};
    }
    if (query.next()) {
        if (err) {
            err->clear();
        }
        return rowToMap(query);
    }
    setErr(err, QStringLiteral("未找到该患者。"));
    return {};
}

QVariantMap PatientDao::getByUuid(const QString &uuid, QString *err)
{
    if (!ensureOpen(err)) {
        return {};
    }
    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral("SELECT * FROM t_patient WHERE patient_uuid=:uuid AND is_deleted=0"));
    query.bindValue(QLatin1String(":uuid"), uuid);
    if (!query.exec()) {
        setErr(err, QStringLiteral("查询患者失败：%1").arg(query.lastError().text()));
        return {};
    }
    if (query.next()) {
        if (err) {
            err->clear();
        }
        return rowToMap(query);
    }
    setErr(err, QStringLiteral("未找到该患者（uuid=%1）。").arg(uuid));
    return {};
}

QList<QVariantMap> PatientDao::search(const QString &keyword, int hospitalId, QString *err)
{
    QList<QVariantMap> list;
    if (!ensureOpen(err)) {
        return list;
    }

    const QString kw = keyword.trimmed();
    QString sql = QStringLiteral("SELECT * FROM t_patient WHERE is_deleted=0");
    if (hospitalId > 0) {
        sql += QStringLiteral(" AND hospital_id=:hospital_id");
    }
    if (!kw.isEmpty()) {
        // ESCAPE '\' 保证用户输入的 % _ \ 按字面量匹配，不会把 "%" 当成"全表匹配"。
        sql += QStringLiteral(
            " AND (name LIKE :kw ESCAPE '\\' OR patient_no LIKE :kw ESCAPE '\\'"
            " OR id_card LIKE :kw ESCAPE '\\' OR phone1 LIKE :kw ESCAPE '\\'"
            " OR phone2 LIKE :kw ESCAPE '\\' OR wechat LIKE :kw ESCAPE '\\')");
    }
    sql += QStringLiteral(" ORDER BY updated_at DESC, patient_id DESC");

    QSqlQuery query(DbConnection::instance().database());
    query.prepare(sql);
    if (hospitalId > 0) {
        query.bindValue(QLatin1String(":hospital_id"), hospitalId);
    }
    if (!kw.isEmpty()) {
        query.bindValue(QLatin1String(":kw"), QStringLiteral("%%1%").arg(escapeLike(kw)));
    }

    if (!query.exec()) {
        setErr(err, QStringLiteral("查询患者列表失败：%1").arg(query.lastError().text()));
        return list;
    }
    while (query.next()) {
        list.append(rowToMap(query));
    }
    if (err) {
        err->clear();
    }
    return list;
}



// =============================================================================
// VisitDao
// =============================================================================
bool VisitDao::insert(QVariantMap &record, QString *err)
{
    if (!ensureOpen(err)) {
        return false;
    }
    if (!requireFields(record, {QStringLiteral("patient_id"), QStringLiteral("visit_date")},
                       {QStringLiteral("患者主键"), QStringLiteral("就诊日期")}, err)) {
        return false;
    }

    const int patientId = record.value(QStringLiteral("patient_id")).toInt();

    // hospital_id 是必填列；界面只填患者时，按患者所属医院补齐，避免界面重复录入。
    if (!record.value(QStringLiteral("hospital_id")).isValid()
        || record.value(QStringLiteral("hospital_id")).isNull()) {
        const QVariantMap patient = PatientDao().getById(patientId, err);
        if (patient.isEmpty()) {
            return false; // 患者不存在，err 里已是"未找到该患者"
        }
        record[QStringLiteral("hospital_id")] = patient.value(QStringLiteral("hospital_id"));
    }

    const QString ts = nowTs();
    record[QStringLiteral("visit_uuid")] = newUuid();
    record[QStringLiteral("row_version")] = 1;
    record[QStringLiteral("sync_status")] = 0;
    record[QStringLiteral("created_at")] = ts;
    record[QStringLiteral("updated_at")] = ts;

    // 未指定随访序号时，自动接在该患者已有随访之后。
    if (!record.value(QStringLiteral("visit_seq")).isValid()
        || record.value(QStringLiteral("visit_seq")).toInt() <= 0) {
        record[QStringLiteral("visit_seq")] = nextVisitSeq(patientId);
    }
    if (!record.value(QStringLiteral("visit_type")).isValid()) {
        record[QStringLiteral("visit_type")] = 1; // 1 基线
    }
    if (!record.value(QStringLiteral("status")).isValid()) {
        record[QStringLiteral("status")] = 1; // 1 进行中
    }

    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "INSERT INTO t_visit "
        "(visit_uuid, patient_id, hospital_id, visit_seq, visit_type, visit_date, "
        " researcher_name, informant_present, informant_relation, planned_next_visit, "
        " diagnosis, status, remark, row_version, sync_status, created_at, updated_at) "
        "VALUES "
        "(:visit_uuid, :patient_id, :hospital_id, :visit_seq, :visit_type, :visit_date, "
        " :researcher_name, :informant_present, :informant_relation, :planned_next_visit, "
        " :diagnosis, :status, :remark, :row_version, :sync_status, :created_at, :updated_at)"));

    bindValue(query, QLatin1String(":visit_uuid"), record.value(QStringLiteral("visit_uuid")));
    bindValue(query, QLatin1String(":patient_id"), record.value(QStringLiteral("patient_id")));
    bindValue(query, QLatin1String(":hospital_id"), record.value(QStringLiteral("hospital_id")));
    bindValue(query, QLatin1String(":visit_seq"), record.value(QStringLiteral("visit_seq")));
    bindValue(query, QLatin1String(":visit_type"), record.value(QStringLiteral("visit_type")));
    bindValue(query, QLatin1String(":visit_date"), record.value(QStringLiteral("visit_date")));
    bindValue(query, QLatin1String(":researcher_name"), record.value(QStringLiteral("researcher_name")));
    bindValue(query, QLatin1String(":informant_present"), record.value(QStringLiteral("informant_present")));
    bindValue(query, QLatin1String(":informant_relation"), record.value(QStringLiteral("informant_relation")));
    bindValue(query, QLatin1String(":planned_next_visit"), record.value(QStringLiteral("planned_next_visit")));
    bindValue(query, QLatin1String(":diagnosis"), record.value(QStringLiteral("diagnosis")));
    bindValue(query, QLatin1String(":status"), record.value(QStringLiteral("status")));
    bindValue(query, QLatin1String(":remark"), record.value(QStringLiteral("remark")));
    bindValue(query, QLatin1String(":row_version"), record.value(QStringLiteral("row_version")));
    bindValue(query, QLatin1String(":sync_status"), record.value(QStringLiteral("sync_status")));
    bindValue(query, QLatin1String(":created_at"), record.value(QStringLiteral("created_at")));
    bindValue(query, QLatin1String(":updated_at"), record.value(QStringLiteral("updated_at")));

    if (!query.exec()) {
        const QString raw = query.lastError().text();
        setErr(err, raw.contains(QLatin1String("FOREIGN KEY"))
                        ? QStringLiteral("患者或医院不存在（patient_id=%1）。").arg(patientId)
                        : QStringLiteral("新增随访失败：%1").arg(raw));
        return false;
    }

    record[QStringLiteral("visit_id")] = query.lastInsertId().toInt();
    if (err) {
        err->clear();
    }
    return true;
}

bool VisitDao::update(const QVariantMap &record, QString *err)
{
    if (!ensureOpen(err)) {
        return false;
    }
    if (!requireFields(record, {QStringLiteral("visit_id")}, {QStringLiteral("随访主键")}, err)) {
        return false;
    }

    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "UPDATE t_visit SET visit_seq=:visit_seq, visit_type=:visit_type, visit_date=:visit_date, "
        "researcher_name=:researcher_name, informant_present=:informant_present, "
        "informant_relation=:informant_relation, planned_next_visit=:planned_next_visit, "
        "diagnosis=:diagnosis, status=:status, remark=:remark, "
        "row_version=row_version+1, updated_at=:updated_at WHERE visit_id=:visit_id"));

    bindValue(query, QLatin1String(":visit_seq"), record.value(QStringLiteral("visit_seq")));
    bindValue(query, QLatin1String(":visit_type"), record.value(QStringLiteral("visit_type")));
    bindValue(query, QLatin1String(":visit_date"), record.value(QStringLiteral("visit_date")));
    bindValue(query, QLatin1String(":researcher_name"), record.value(QStringLiteral("researcher_name")));
    bindValue(query, QLatin1String(":informant_present"), record.value(QStringLiteral("informant_present")));
    bindValue(query, QLatin1String(":informant_relation"), record.value(QStringLiteral("informant_relation")));
    bindValue(query, QLatin1String(":planned_next_visit"), record.value(QStringLiteral("planned_next_visit")));
    bindValue(query, QLatin1String(":diagnosis"), record.value(QStringLiteral("diagnosis")));
    bindValue(query, QLatin1String(":status"), record.value(QStringLiteral("status")));
    bindValue(query, QLatin1String(":remark"), record.value(QStringLiteral("remark")));
    bindValue(query, QLatin1String(":updated_at"), nowTs());
    bindValue(query, QLatin1String(":visit_id"), record.value(QStringLiteral("visit_id")));

    if (!query.exec()) {
        setErr(err, QStringLiteral("更新随访失败：%1").arg(query.lastError().text()));
        return false;
    }
    if (query.numRowsAffected() == 0) {
        setErr(err, QStringLiteral("未找到要更新的随访（visit_id=%1）。")
                        .arg(record.value(QStringLiteral("visit_id")).toInt()));
        return false;
    }
    if (err) {
        err->clear();
    }
    return true;
}


QVariantMap VisitDao::getById(int visitId, QString *err)
{
    if (!ensureOpen(err)) {
        return {};
    }
    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral("SELECT * FROM t_visit WHERE visit_id=:id"));
    query.bindValue(QLatin1String(":id"), visitId);
    if (!query.exec()) {
        setErr(err, QStringLiteral("查询随访失败：%1").arg(query.lastError().text()));
        return {};
    }
    if (query.next()) {
        if (err) {
            err->clear();
        }
        return rowToMap(query);
    }
    setErr(err, QStringLiteral("未找到该随访。"));
    return {};
}

QList<QVariantMap> VisitDao::listByPatient(int patientId, QString *err)
{
    QList<QVariantMap> list;
    if (!ensureOpen(err)) {
        return list;
    }
    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "SELECT * FROM t_visit WHERE patient_id=:pid ORDER BY visit_date DESC, visit_id DESC"));
    query.bindValue(QLatin1String(":pid"), patientId);
    if (!query.exec()) {
        setErr(err, QStringLiteral("查询随访列表失败：%1").arg(query.lastError().text()));
        return list;
    }
    while (query.next()) {
        list.append(rowToMap(query));
    }
    if (err) {
        err->clear();
    }
    return list;
}

QList<QVariantMap> VisitDao::listByHospital(int hospitalId, QString *err)
{
    QList<QVariantMap> list;
    if (!ensureOpen(err)) {
        return list;
    }
    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "SELECT * FROM t_visit WHERE hospital_id=:hid ORDER BY visit_date DESC, visit_id DESC"));
    query.bindValue(QLatin1String(":hid"), hospitalId);
    if (!query.exec()) {
        setErr(err, QStringLiteral("查询随访列表失败：%1").arg(query.lastError().text()));
        return list;
    }
    while (query.next()) {
        list.append(rowToMap(query));
    }
    if (err) {
        err->clear();
    }
    return list;
}


QVariantMap VisitDao::latestByPatient(int patientId, QString *err)
{
    if (!ensureOpen(err)) {
        return {};
    }
    QSqlQuery query(DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "SELECT * FROM t_visit WHERE patient_id=:pid ORDER BY visit_date DESC, visit_id DESC LIMIT 1"));
    query.bindValue(QLatin1String(":pid"), patientId);
    if (!query.exec()) {
        setErr(err, QStringLiteral("查询最近随访失败：%1").arg(query.lastError().text()));
        return {};
    }
    if (query.next()) {
        if (err) {
            err->clear();
        }
        return rowToMap(query);
    }
    setErr(err, QStringLiteral("该患者尚无随访记录。"));
    return {};
}


} // namespace ads
