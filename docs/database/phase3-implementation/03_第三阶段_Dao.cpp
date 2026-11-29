#include "Dao.h"
#include "DbConnection.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QSqlRecord>
#include <QUuid>
#include <QDateTime>
#include <QStringList>

namespace {

// 当前时间戳 YYYY-MM-DD HH:MM:SS
QString nowTs()
{
    return QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
}

// 生成全局唯一 UUID（跨设备合并用，不带大括号）
QString newUuid()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

// 把查询结果一行转成 QVariantMap
QVariantMap rowToMap(const QSqlQuery &query)
{
    QVariantMap map;
    QSqlRecord rec = query.record();
    for (int i = 0; i < rec.count(); ++i) {
        map.insert(rec.fieldName(i), query.value(i));
    }
    return map;
}

// 绑定字段值：NULL 用 QVariant() 绑定
void bindValue(QSqlQuery &query, const QString &placeholder, const QVariant &value)
{
    if (value.isNull() || !value.isValid()) {
        query.bindValue(placeholder, QVariant());
    } else {
        query.bindValue(placeholder, value);
    }
}

} // namespace

// =============================================================================
// HospitalDao
// =============================================================================
bool HospitalDao::insert(QVariantMap &record, QString *err)
{
    if (!record.contains("hospital_uuid")) {
        record["hospital_uuid"] = newUuid();
    }
    record["row_version"] = 1;
    record["sync_status"] = 0;
    record["created_at"] = nowTs();
    record["updated_at"] = record["created_at"];

    QSqlQuery query(DbConnection::instance().database());
    query.prepare(
        "INSERT INTO t_hospital "
        "(hospital_uuid, hospital_code, hospital_name, address, contact_person, "
        " contact_phone, row_version, sync_status, created_at, updated_at) "
        "VALUES (:hospital_uuid, :hospital_code, :hospital_name, :address, "
        "        :contact_person, :contact_phone, :row_version, :sync_status, "
        "        :created_at, :updated_at)");

    bindValue(query, ":hospital_uuid", record["hospital_uuid"]);
    bindValue(query, ":hospital_code", record["hospital_code"]);
    bindValue(query, ":hospital_name", record["hospital_name"]);
    bindValue(query, ":address", record["address"]);
    bindValue(query, ":contact_person", record["contact_person"]);
    bindValue(query, ":contact_phone", record["contact_phone"]);
    bindValue(query, ":row_version", record["row_version"]);
    bindValue(query, ":sync_status", record["sync_status"]);
    bindValue(query, ":created_at", record["created_at"]);
    bindValue(query, ":updated_at", record["updated_at"]);

    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return false;
    }
    record["hospital_id"] = query.lastInsertId().toInt();
    return true;
}

bool HospitalDao::update(const QVariantMap &record, QString *err)
{
    QSqlQuery query(DbConnection::instance().database());
    query.prepare(
        "UPDATE t_hospital SET hospital_code=:hospital_code, hospital_name=:hospital_name, "
        "address=:address, contact_person=:contact_person, contact_phone=:contact_phone, "
        "row_version=row_version+1, updated_at=:updated_at "
        "WHERE hospital_id=:hospital_id");

    bindValue(query, ":hospital_code", record["hospital_code"]);
    bindValue(query, ":hospital_name", record["hospital_name"]);
    bindValue(query, ":address", record["address"]);
    bindValue(query, ":contact_person", record["contact_person"]);
    bindValue(query, ":contact_phone", record["contact_phone"]);
    bindValue(query, ":updated_at", nowTs());
    bindValue(query, ":hospital_id", record["hospital_id"]);

    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return false;
    }
    return true;
}

QVariantMap HospitalDao::getById(int hospitalId, QString *err)
{
    QSqlQuery query(DbConnection::instance().database());
    query.prepare("SELECT * FROM t_hospital WHERE hospital_id=:id");
    query.bindValue(":id", hospitalId);

    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return {};
    }
    if (query.next()) {
        return rowToMap(query);
    }
    return {};
}

QList<QVariantMap> HospitalDao::listAll(QString *err)
{
    QList<QVariantMap> list;
    QSqlQuery query(DbConnection::instance().database());
    if (!query.exec("SELECT * FROM t_hospital ORDER BY hospital_code")) {
        if (err) *err = query.lastError().text();
        return list;
    }
    while (query.next()) {
        list.append(rowToMap(query));
    }
    return list;
}

// =============================================================================
// PatientDao
// =============================================================================
bool PatientDao::insert(QVariantMap &record, QString *err)
{
    if (!record.contains("patient_uuid")) {
        record["patient_uuid"] = newUuid();
    }
    record["row_version"] = 1;
    record["sync_status"] = 0;
    record["is_deleted"] = 0;
    record["created_at"] = nowTs();
    record["updated_at"] = record["created_at"];

    QSqlQuery query(DbConnection::instance().database());
    query.prepare(
        "INSERT INTO t_patient "
        "(patient_uuid, hospital_id, patient_no, name, id_card, gender, birth_date, "
        " education_years, occupation, occupation_type, marital_status, phone1, phone2, "
        " wechat, address, case_source, consent_signed, consent_date, researcher_name, "
        " diagnosis, remark, is_deleted, row_version, sync_status, created_at, updated_at) "
        "VALUES "
        "(:patient_uuid, :hospital_id, :patient_no, :name, :id_card, :gender, :birth_date, "
        " :education_years, :occupation, :occupation_type, :marital_status, :phone1, :phone2, "
        " :wechat, :address, :case_source, :consent_signed, :consent_date, :researcher_name, "
        " :diagnosis, :remark, :is_deleted, :row_version, :sync_status, :created_at, :updated_at)");

    bindValue(query, ":patient_uuid", record["patient_uuid"]);
    bindValue(query, ":hospital_id", record["hospital_id"]);
    bindValue(query, ":patient_no", record["patient_no"]);
    bindValue(query, ":name", record["name"]);
    bindValue(query, ":id_card", record["id_card"]);
    bindValue(query, ":gender", record["gender"]);
    bindValue(query, ":birth_date", record["birth_date"]);
    bindValue(query, ":education_years", record["education_years"]);
    bindValue(query, ":occupation", record["occupation"]);
    bindValue(query, ":occupation_type", record["occupation_type"]);
    bindValue(query, ":marital_status", record["marital_status"]);
    bindValue(query, ":phone1", record["phone1"]);
    bindValue(query, ":phone2", record["phone2"]);
    bindValue(query, ":wechat", record["wechat"]);
    bindValue(query, ":address", record["address"]);
    bindValue(query, ":case_source", record["case_source"]);
    bindValue(query, ":consent_signed", record["consent_signed"]);
    bindValue(query, ":consent_date", record["consent_date"]);
    bindValue(query, ":researcher_name", record["researcher_name"]);
    bindValue(query, ":diagnosis", record["diagnosis"]);
    bindValue(query, ":remark", record["remark"]);
    bindValue(query, ":is_deleted", record["is_deleted"]);
    bindValue(query, ":row_version", record["row_version"]);
    bindValue(query, ":sync_status", record["sync_status"]);
    bindValue(query, ":created_at", record["created_at"]);
    bindValue(query, ":updated_at", record["updated_at"]);

    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return false;
    }
    record["patient_id"] = query.lastInsertId().toInt();
    return true;
}

bool PatientDao::update(const QVariantMap &record, QString *err)
{
    QSqlQuery query(DbConnection::instance().database());
    query.prepare(
        "UPDATE t_patient SET hospital_id=:hospital_id, patient_no=:patient_no, name=:name, "
        "id_card=:id_card, gender=:gender, birth_date=:birth_date, education_years=:education_years, "
        "occupation=:occupation, occupation_type=:occupation_type, marital_status=:marital_status, "
        "phone1=:phone1, phone2=:phone2, wechat=:wechat, address=:address, case_source=:case_source, "
        "consent_signed=:consent_signed, consent_date=:consent_date, researcher_name=:researcher_name, "
        "diagnosis=:diagnosis, remark=:remark, row_version=row_version+1, updated_at=:updated_at "
        "WHERE patient_id=:patient_id");

    bindValue(query, ":hospital_id", record["hospital_id"]);
    bindValue(query, ":patient_no", record["patient_no"]);
    bindValue(query, ":name", record["name"]);
    bindValue(query, ":id_card", record["id_card"]);
    bindValue(query, ":gender", record["gender"]);
    bindValue(query, ":birth_date", record["birth_date"]);
    bindValue(query, ":education_years", record["education_years"]);
    bindValue(query, ":occupation", record["occupation"]);
    bindValue(query, ":occupation_type", record["occupation_type"]);
    bindValue(query, ":marital_status", record["marital_status"]);
    bindValue(query, ":phone1", record["phone1"]);
    bindValue(query, ":phone2", record["phone2"]);
    bindValue(query, ":wechat", record["wechat"]);
    bindValue(query, ":address", record["address"]);
    bindValue(query, ":case_source", record["case_source"]);
    bindValue(query, ":consent_signed", record["consent_signed"]);
    bindValue(query, ":consent_date", record["consent_date"]);
    bindValue(query, ":researcher_name", record["researcher_name"]);
    bindValue(query, ":diagnosis", record["diagnosis"]);
    bindValue(query, ":remark", record["remark"]);
    bindValue(query, ":updated_at", nowTs());
    bindValue(query, ":patient_id", record["patient_id"]);

    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return false;
    }
    return true;
}

bool PatientDao::softDelete(int patientId, QString *err)
{
    QSqlQuery query(DbConnection::instance().database());
    query.prepare("UPDATE t_patient SET is_deleted=1, row_version=row_version+1, "
                   "updated_at=:updated_at WHERE patient_id=:id");
    query.bindValue(":updated_at", nowTs());
    query.bindValue(":id", patientId);

    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return false;
    }
    return true;
}

QVariantMap PatientDao::getById(int patientId, QString *err)
{
    QSqlQuery query(DbConnection::instance().database());
    query.prepare("SELECT * FROM t_patient WHERE patient_id=:id AND is_deleted=0");
    query.bindValue(":id", patientId);

    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return {};
    }
    if (query.next()) {
        return rowToMap(query);
    }
    return {};
}

QVariantMap PatientDao::getByUuid(const QString &uuid, QString *err)
{
    QSqlQuery query(DbConnection::instance().database());
    query.prepare("SELECT * FROM t_patient WHERE patient_uuid=:uuid AND is_deleted=0");
    query.bindValue(":uuid", uuid);

    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return {};
    }
    if (query.next()) {
        return rowToMap(query);
    }
    return {};
}

QList<QVariantMap> PatientDao::search(const QString &keyword, int hospitalId, QString *err)
{
    QList<QVariantMap> list;
    QString sql = "SELECT * FROM t_patient WHERE is_deleted=0";
    QSqlQuery query(DbConnection::instance().database());

    if (hospitalId > 0) {
        sql += " AND hospital_id=:hospital_id";
    }
    if (!keyword.trimmed().isEmpty()) {
        sql += " AND (name LIKE :kw OR id_card LIKE :kw OR phone1 LIKE :kw OR phone2 LIKE :kw)";
    }
    sql += " ORDER BY updated_at DESC";

    query.prepare(sql);
    if (hospitalId > 0) {
        query.bindValue(":hospital_id", hospitalId);
    }
    if (!keyword.trimmed().isEmpty()) {
        query.bindValue(":kw", "%" + keyword.trimmed() + "%");
    }

    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return list;
    }
    while (query.next()) {
        list.append(rowToMap(query));
    }
    return list;
}

// =============================================================================
// VisitDao
// =============================================================================
bool VisitDao::insert(QVariantMap &record, QString *err)
{
    if (!record.contains("visit_uuid")) {
        record["visit_uuid"] = newUuid();
    }
    record["row_version"] = 1;
    record["sync_status"] = 0;
    record["created_at"] = nowTs();
    record["updated_at"] = record["created_at"];

    QSqlQuery query(DbConnection::instance().database());
    query.prepare(
        "INSERT INTO t_visit "
        "(visit_uuid, patient_id, hospital_id, visit_seq, visit_type, visit_date, "
        " researcher_name, informant_present, informant_relation, planned_next_visit, "
        " diagnosis, status, remark, row_version, sync_status, created_at, updated_at) "
        "VALUES "
        "(:visit_uuid, :patient_id, :hospital_id, :visit_seq, :visit_type, :visit_date, "
        " :researcher_name, :informant_present, :informant_relation, :planned_next_visit, "
        " :diagnosis, :status, :remark, :row_version, :sync_status, :created_at, :updated_at)");

    bindValue(query, ":visit_uuid", record["visit_uuid"]);
    bindValue(query, ":patient_id", record["patient_id"]);
    bindValue(query, ":hospital_id", record["hospital_id"]);
    bindValue(query, ":visit_seq", record["visit_seq"]);
    bindValue(query, ":visit_type", record["visit_type"]);
    bindValue(query, ":visit_date", record["visit_date"]);
    bindValue(query, ":researcher_name", record["researcher_name"]);
    bindValue(query, ":informant_present", record["informant_present"]);
    bindValue(query, ":informant_relation", record["informant_relation"]);
    bindValue(query, ":planned_next_visit", record["planned_next_visit"]);
    bindValue(query, ":diagnosis", record["diagnosis"]);
    bindValue(query, ":status", record["status"]);
    bindValue(query, ":remark", record["remark"]);
    bindValue(query, ":row_version", record["row_version"]);
    bindValue(query, ":sync_status", record["sync_status"]);
    bindValue(query, ":created_at", record["created_at"]);
    bindValue(query, ":updated_at", record["updated_at"]);

    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return false;
    }
    record["visit_id"] = query.lastInsertId().toInt();
    return true;
}

bool VisitDao::update(const QVariantMap &record, QString *err)
{
    QSqlQuery query(DbConnection::instance().database());
    query.prepare(
        "UPDATE t_visit SET visit_seq=:visit_seq, visit_type=:visit_type, visit_date=:visit_date, "
        "researcher_name=:researcher_name, informant_present=:informant_present, "
        "informant_relation=:informant_relation, planned_next_visit=:planned_next_visit, "
        "diagnosis=:diagnosis, status=:status, remark=:remark, "
        "row_version=row_version+1, updated_at=:updated_at WHERE visit_id=:visit_id");

    bindValue(query, ":visit_seq", record["visit_seq"]);
    bindValue(query, ":visit_type", record["visit_type"]);
    bindValue(query, ":visit_date", record["visit_date"]);
    bindValue(query, ":researcher_name", record["researcher_name"]);
    bindValue(query, ":informant_present", record["informant_present"]);
    bindValue(query, ":informant_relation", record["informant_relation"]);
    bindValue(query, ":planned_next_visit", record["planned_next_visit"]);
    bindValue(query, ":diagnosis", record["diagnosis"]);
    bindValue(query, ":status", record["status"]);
    bindValue(query, ":remark", record["remark"]);
    bindValue(query, ":updated_at", nowTs());
    bindValue(query, ":visit_id", record["visit_id"]);

    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return false;
    }
    return true;
}

QVariantMap VisitDao::getById(int visitId, QString *err)
{
    QSqlQuery query(DbConnection::instance().database());
    query.prepare("SELECT * FROM t_visit WHERE visit_id=:id");
    query.bindValue(":id", visitId);

    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return {};
    }
    if (query.next()) {
        return rowToMap(query);
    }
    return {};
}

QList<QVariantMap> VisitDao::listByPatient(int patientId, QString *err)
{
    QList<QVariantMap> list;
    QSqlQuery query(DbConnection::instance().database());
    query.prepare("SELECT * FROM t_visit WHERE patient_id=:pid ORDER BY visit_date DESC, visit_id DESC");
    query.bindValue(":pid", patientId);

    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return list;
    }
    while (query.next()) {
        list.append(rowToMap(query));
    }
    return list;
}

QList<QVariantMap> VisitDao::listByHospital(int hospitalId, QString *err)
{
    QList<QVariantMap> list;
    QSqlQuery query(DbConnection::instance().database());
    query.prepare("SELECT * FROM t_visit WHERE hospital_id=:hid ORDER BY visit_date DESC");
    query.bindValue(":hid", hospitalId);

    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return list;
    }
    while (query.next()) {
        list.append(rowToMap(query));
    }
    return list;
}

QVariantMap VisitDao::latestByPatient(int patientId, QString *err)
{
    QSqlQuery query(DbConnection::instance().database());
    query.prepare("SELECT * FROM t_visit WHERE patient_id=:pid "
                  "ORDER BY visit_date DESC, visit_id DESC LIMIT 1");
    query.bindValue(":pid", patientId);

    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return {};
    }
    if (query.next()) {
        return rowToMap(query);
    }
    return {};
}
