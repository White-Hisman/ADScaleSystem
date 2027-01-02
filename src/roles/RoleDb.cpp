#include <QRegularExpression>
#include "scales/neuropsych/common/NeuropsychScoring.h"
#include <QJsonObject>
#include "RoleDb.h"

#include "data/Dao.h"
#include "data/DbConnection.h"
#include "data/ScaleStore.h"
#include "domain/domainmodels.h"
#include "services/SqlAssessmentService.h"
#include "services/SqlPatientService.h"

#include <QCryptographicHash>
#include <QDate>
#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryFile>
#include <QUuid>
#include <QScopeGuard>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QVariantMap>

namespace {

const int kPbkdf2Iterations = 120000;
const int kPbkdf2KeyLength = 32;

QString nowTs()
{
    return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
}

QString genderText(int code)
{
    return code == 1 ? QStringLiteral("男") : (code == 2 ? QStringLiteral("女") : QString());
}

int ageFrom(const QString &birthDate)
{
    const QDate birth = QDate::fromString(birthDate, QStringLiteral("yyyy-MM-dd"));
    if (!birth.isValid()) {
        return -1;
    }
    const QDate today = QDate::currentDate();
    int age = today.year() - birth.year();
    if (today.month() < birth.month()
        || (today.month() == birth.month() && today.day() < birth.day())) {
        --age;
    }
    return age;
}

QString respondentText(const QString &code)
{
    if (code == QStringLiteral("informant")) {
        return QStringLiteral("家属 / 知情者");
    }
    if (code == QStringLiteral("clinician")) {
        return QStringLiteral("医生评定");
    }
    return QStringLiteral("患者本人");
}

// ---- 身份证号（GB 11643-1999）----
// 前 17 位加权求和，模 11 后查表得到校验位。
QChar idCardCheckDigit(const QString &prefix17)
{
    static const int weights[17] = {7, 9, 10, 5, 8, 4, 2, 1, 6, 3, 7, 9, 10, 5, 8, 4, 2};
    static const char *table = "10X98765432";
    int sum = 0;
    for (int i = 0; i < 17; ++i) {
        sum += prefix17.at(i).digitValue() * weights[i];
    }
    return QLatin1Char(table[sum % 11]);
}

// HMAC-SHA256（RFC 2104），用于 PBKDF2 派生。
QByteArray hmacSha256(const QByteArray &key, const QByteArray &message)
{
    const int blockSize = 64;
    QByteArray paddedKey = key;
    if (paddedKey.size() > blockSize) {
        paddedKey = QCryptographicHash::hash(paddedKey, QCryptographicHash::Sha256);
    }
    paddedKey = paddedKey.leftJustified(blockSize, '\0');

    QByteArray innerPad(blockSize, char(0x36));
    QByteArray outerPad(blockSize, char(0x5c));
    for (int i = 0; i < blockSize; ++i) {
        innerPad[i] = innerPad[i] ^ paddedKey[i];
        outerPad[i] = outerPad[i] ^ paddedKey[i];
    }
    const QByteArray innerHash =
        QCryptographicHash::hash(innerPad + message, QCryptographicHash::Sha256);
    return QCryptographicHash::hash(outerPad + innerHash, QCryptographicHash::Sha256);
}

} // namespace

// ---------------------------------------------------------------------------
// 初始化与迁移
// ---------------------------------------------------------------------------

bool RoleDb::initialize(const QString &dbPath, QString *err)
{
    m_dbPath = dbPath;
    ads::DbConnection &db = ads::DbConnection::instance();
    if (!db.isOpen() && !db.open(dbPath)) {
        if (err) *err = db.lastError();
        return false;
    }

    // 统一结果表仍由 C 的 ScaleStore 负责安装（发布包结构，不在此重复建表）。
    ads::ScaleStore store;
    QString schemaErr;
    if (!store.installUnifiedSchema(&schemaErr)) {
        if (err) *err = QStringLiteral("统一结果表安装失败：%1").arg(schemaErr);
        return false;
    }

    if (!runMigrations(err)) {
        return false;
    }
    if (!m_dictionary.loadFromFile(":/dict/fields.csv", err)) return false;
    return ensureBootstrapAdmin(err);
}

// 首次启动时库里没有任何账号，而登录是强制的，因此必须建一个引导账号，
// 否则第一次打开会直接卡在登录页。引导账号只在 t_user 为空时创建一次。
bool RoleDb::ensureBootstrapAdmin(QString *err)
{
    ads::DbConnection &db = ads::DbConnection::instance();
    QSqlQuery count(db.database());
    if (count.exec(QStringLiteral("SELECT COUNT(*) FROM t_user")) && count.next()
        && count.value(0).toInt() > 0) {
        return true;
    }

    // 引导医院：库里还没有医院时建一家，避免账号无处归属。
    QString hospitalCode = QStringLiteral("HOSP-BOOTSTRAP");
    QString hospitalName = QStringLiteral("默认医院（请在「医院管理」中改名）");
    QSqlQuery firstHospital(db.database());
    if (firstHospital.exec(QStringLiteral(
            "SELECT hospital_code, hospital_name FROM t_hospital ORDER BY hospital_id LIMIT 1"))
        && firstHospital.next()) {
        hospitalCode = firstHospital.value(0).toString();
        hospitalName = firstHospital.value(1).toString();
    } else {
        ads::HospitalDao hospitalDao;
        QVariantMap record;
        record.insert(QStringLiteral("hospital_code"), hospitalCode);
        record.insert(QStringLiteral("hospital_name"), hospitalName);
        QString reason;
        if (!hospitalDao.insert(record, &reason)) {
            if (err) *err = QStringLiteral("创建引导医院失败：%1").arg(reason);
            return false;
        }
    }

    const QString account = QStringLiteral("admin");
    const QString password = QStringLiteral("admin123");
    QByteArray salt;
    for (int i = 0; i < 16; ++i) {
        salt.append(static_cast<char>(QRandomGenerator::global()->bounded(256)));
    }
    const QString hash = QString::fromLatin1(
        pbkdf2(password, salt, kPbkdf2Iterations).toHex());

    QSqlQuery insert(db.database());
    insert.prepare(QStringLiteral(
        "INSERT INTO t_user (hospital_code, account, display_name, role, password_algo,"
        " password_iterations, password_salt, password_hash, active, created_at)"
        " VALUES (?,?,?, 'admin', 'pbkdf2-sha256', ?, ?, ?, 1, ?)"));
    insert.addBindValue(hospitalCode);
    insert.addBindValue(account);
    insert.addBindValue(QStringLiteral("系统管理员"));
    insert.addBindValue(kPbkdf2Iterations);
    insert.addBindValue(QString::fromLatin1(salt.toHex()));
    insert.addBindValue(hash);
    insert.addBindValue(nowTs());
    if (!insert.exec()) {
        if (err) *err = QStringLiteral("创建引导账号失败：%1").arg(insert.lastError().text());
        return false;
    }

    m_bootstrapAccount = account;
    m_bootstrapPassword = password;
    m_bootstrapHospital = hospitalName;

    writeAudit(QStringLiteral("system"), QStringLiteral("bootstrap"), hospitalCode,
               QStringLiteral("bootstrap"), QStringLiteral("user"), account,
               QStringLiteral("首次启动创建引导管理员账号"));
    qInfo() << "[auth] 已创建引导账号：" << account << "/" << password
            << "（医院：" << hospitalName << "），请登录后尽快修改密码。";
    return true;
}

QStringList RoleDb::splitStatements(const QString &script)
{
    QStringList statements;
    QString current;
    bool inQuotes = false;
    const QStringList lines = script.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        if (!inQuotes && trimmed.startsWith(QStringLiteral("--"))) {
            continue;   // 整行注释
        }
        for (int i = 0; i < line.size(); ++i) {
            const QChar ch = line.at(i);
            if (ch == QLatin1Char('\'')) {
                inQuotes = !inQuotes;
                current.append(ch);
            } else if (ch == QLatin1Char(';') && !inQuotes) {
                if (!current.trimmed().isEmpty()) {
                    statements.append(current.trimmed());
                }
                current.clear();
            } else {
                current.append(ch);
            }
        }
        current.append(QLatin1Char('\n'));
    }
    if (!current.trimmed().isEmpty()) {
        statements.append(current.trimmed());
    }
    return statements;
}

QString RoleDb::sha256Hex(const QByteArray &data)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
}

QByteArray RoleDb::pbkdf2(const QString &password, const QByteArray &salt, int iterations)
{
    // PBKDF2-HMAC-SHA256，输出长度固定 32 字节（单块即可）。
    const QByteArray key = password.toUtf8();
    QByteArray block = salt + QByteArray::fromHex("00000001");   // INT(1) 大端
    QByteArray u = hmacSha256(key, block);
    QByteArray result = u;
    for (int i = 1; i < iterations; ++i) {
        u = hmacSha256(key, u);
        for (int j = 0; j < result.size(); ++j) {
            result[j] = result[j] ^ u[j];
        }
    }
    return result.left(kPbkdf2KeyLength);
}

bool RoleDb::runMigrations(QString *err)
{
    ads::DbConnection &db = ads::DbConnection::instance();
    QSqlQuery query(db.database());
    if (!query.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS t_schema_version ("
            "  version    INTEGER PRIMARY KEY,"
            "  name       TEXT NOT NULL,"
            "  checksum   TEXT NOT NULL,"
            "  applied_at TEXT NOT NULL)"))) {
        if (err) *err = QStringLiteral("建立迁移版本表失败：%1").arg(query.lastError().text());
        return false;
    }

    struct Migration {
        int version;
        const char *name;
        const char *resource;
    };
    const QVector<Migration> migrations = {
        {1, "001_auth_audit.sql", ":/auth-sql/001_auth_audit.sql"},
        {2, "002_fill_code_party.sql", ":/auth-sql/002_fill_code_party.sql"},
    };

    m_appliedMigrations.clear();
    for (const Migration &migration : migrations) {
        QSqlQuery check(db.database());
        check.prepare(QStringLiteral("SELECT checksum FROM t_schema_version WHERE version = ?"));
        check.addBindValue(migration.version);
        if (check.exec() && check.next()) {
            m_appliedMigrations.append(QStringLiteral("v%1 %2（已应用）")
                                           .arg(migration.version)
                                           .arg(QLatin1String(migration.name)));
            continue;
        }
        if (!applyMigration(migration.version, QLatin1String(migration.name),
                            QLatin1String(migration.resource), err)) {
            return false;
        }
        m_appliedMigrations.append(QStringLiteral("v%1 %2（本次应用）")
                                       .arg(migration.version)
                                       .arg(QLatin1String(migration.name)));
    }
    return true;
}

bool RoleDb::applyMigration(int version, const QString &name, const QString &resourcePath,
                            QString *err)
{
    QFile file(resourcePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (err) *err = QStringLiteral("读取迁移脚本失败：%1").arg(resourcePath);
        return false;
    }
    const QString script = QString::fromUtf8(file.readAll());
    file.close();

    ads::DbConnection &db = ads::DbConnection::instance();
    if (!db.beginTransaction()) {
        if (err) *err = db.lastError();
        return false;
    }

    const QStringList statements = splitStatements(script);
    for (const QString &statement : statements) {
        QSqlQuery query(db.database());
        if (!query.exec(statement)) {
            const QString reason = query.lastError().text();
            db.rollback();
            if (err) *err = QStringLiteral("迁移 %1 执行失败：%2\nSQL：%3")
                                .arg(name, reason, statement.left(120));
            return false;
        }
    }

    QSqlQuery record(db.database());
    record.prepare(QStringLiteral(
        "INSERT INTO t_schema_version (version, name, checksum, applied_at) VALUES (?, ?, ?, ?)"));
    record.addBindValue(version);
    record.addBindValue(name);
    record.addBindValue(sha256Hex(script.toUtf8()));
    record.addBindValue(nowTs());
    if (!record.exec()) {
        const QString reason = record.lastError().text();
        db.rollback();
        if (err) *err = QStringLiteral("记录迁移版本失败：%1").arg(reason);
        return false;
    }

    if (!db.commit()) {
        if (err) *err = db.lastError();
        return false;
    }
    qInfo() << "[migration] applied" << name;
    return true;
}

// ---------------------------------------------------------------------------
// 字典
// ---------------------------------------------------------------------------

QString RoleDb::scaleTitle(const QString &scaleCode) const
{
    const auto title = m_dictionary.scaleTitle(scaleCode);
    return title.isEmpty() ? scaleCode : title;
}

QVector<ads::PatientRecord> RoleDb::patients() const
{
    ads::SqlPatientService service;
    auto list = service.listPatients();
    list.removeIf([this](const auto &p) {
        return !isAdmin() && (m_user.role != "doctor" || p.hospitalId != m_user.hospitalCode);
    });
    return list;
}

bool RoleDb::canAccessPatient(const QString &uuid, const QString &hospital) const
{
    QSqlQuery q(ads::DbConnection::instance().database());
    q.prepare("SELECT h.hospital_code FROM t_patient p JOIN t_hospital h USING(hospital_id) "
              "WHERE p.patient_uuid=? AND p.is_deleted=0");
    q.addBindValue(uuid);
    if (!q.exec() || !q.next()) return false;
    const QString actual = q.value(0).toString();
    if (actual.isEmpty() || (!hospital.isEmpty() && actual != hospital)) return false;
    return isAdmin() || (m_user.role == "doctor" && m_user.hospitalCode == actual)
        || (m_patient.uuid == uuid && m_patient.hospitalCode == actual);
}

bool RoleDb::canAccessTask(const FillCode &fc, bool writing) const
{
    if (fc.hospitalCode.isEmpty() || !canAccessPatient(fc.patientUuid, fc.hospitalCode)) return false;
    QSqlQuery q(ads::DbConnection::instance().database());
    q.prepare("SELECT f.respondent_hint,f.status,f.expires_at,s.state FROM t_fill_code f "
              "JOIN t_patient p USING(patient_uuid) JOIN t_visit v ON v.visit_uuid=f.visit_uuid "
              "AND v.patient_id=p.patient_id AND v.hospital_id=p.hospital_id "
              "LEFT JOIN t_scale_session s ON s.hospital_id=f.hospital_code AND s.response_id=? "
              "WHERE f.code=? AND f.hospital_code=? AND f.patient_uuid=? AND f.visit_uuid=? AND f.scale_code=?");
    for (auto value : {responseIdFor(fc), fc.code, fc.hospitalCode, fc.patientUuid, fc.visitUuid, fc.scaleCode})
        q.addBindValue(value);
    if (!q.exec() || !q.next() || q.value(1) != "active" || q.value(3) == "voided") return false;
    if (!m_patient.uuid.isEmpty() && (q.value(0) == "clinician" || fc.scaleCode == "mmse")) return false;
    const auto expiry = QDate::fromString(q.value(2).toString(), Qt::ISODate);
    return q.value(3) == "submitted" ? !writing : !expiry.isValid() || expiry >= QDate::currentDate();
}

QString RoleDb::latestVisitUuid(const QString &patientUuid) const
{
    if (!canAccessPatient(patientUuid)) { return {}; }
    const int patientId = ads::SqlPatientService::patientIdForUuid(patientUuid);
    if (patientId <= 0) {
        return QString();
    }
    ads::VisitDao visitDao;
    QString err;
    const QVariantMap latest = visitDao.latestByPatient(patientId, &err);
    return latest.value(QStringLiteral("visit_uuid")).toString();
}

QVector<QPair<QString, QString>> RoleDb::hospitals() const
{
    QVector<QPair<QString, QString>> result;
    QSqlQuery query(ads::DbConnection::instance().database());
    if (query.exec(QStringLiteral(
            "SELECT hospital_code, hospital_name FROM t_hospital ORDER BY hospital_id"))) {
        while (query.next()) {
            result.append({query.value(0).toString(), query.value(1).toString()});
        }
    }
    return result;
}

bool RoleDb::authenticate(const QString &hospitalCode, const QString &account,
                          const QString &password, User *out, QString *err) const
{
    auto check = loginCheck(hospitalCode, account, password, out, err);
    if (!check) return false;
    if (check()) return true;
    if (out) *out = {};
    if (err) *err = "密码不正确。";
    return false;
}

std::function<bool()> RoleDb::loginCheck(const QString &hospitalCode, const QString &account,
                          const QString &password, User *out, QString *err) const
{
    QSqlQuery query(ads::DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "SELECT u.display_name, u.role, u.password_salt, u.password_hash, u.password_iterations,"
        "       u.active, h.hospital_name "
        "FROM t_user u LEFT JOIN t_hospital h ON h.hospital_code = u.hospital_code "
        "WHERE u.hospital_code = ? AND u.account = ?"));
    query.addBindValue(hospitalCode);
    query.addBindValue(account);
    if (!query.exec() || !query.next()) {
        if (err) *err = QStringLiteral("账号不存在或不属于所选医院。");
        return {};
    }
    if (query.value(5).toInt() != 1) {
        if (err) *err = QStringLiteral("该账号已停用，请联系医院管理员。");
        return {};
    }
    const QByteArray salt = QByteArray::fromHex(query.value(2).toString().toLatin1());
    const QString expected = query.value(3).toString();
    const int iterations = query.value(4).toInt();
    if (out) {
        out->hospitalCode = hospitalCode;
        out->hospitalName = query.value(6).toString();
        out->account = account;
        out->displayName = query.value(0).toString();
        out->role = query.value(1).toString();
    }
    return [password, salt, iterations, expected] {
        return QString::fromLatin1(pbkdf2(password, salt, iterations).toHex()) == expected;
    };
}

QVector<RoleDb::HospitalRow> RoleDb::hospitalRows() const
{
    if (!isAdmin()) { return {}; }
    QVector<HospitalRow> result;
    QSqlQuery query(ads::DbConnection::instance().database());
    if (query.exec(QStringLiteral(
            "SELECT h.hospital_code, h.hospital_name, COALESCE(h.address,''),"
            "       COALESCE(h.contact_person,''), COALESCE(h.contact_phone,''),"
            "       (SELECT COUNT(*) FROM t_user u WHERE u.hospital_code = h.hospital_code"
            "        AND u.active = 1),"
            "       (SELECT COUNT(*) FROM t_patient p WHERE p.hospital_id = h.hospital_id)"
            " FROM t_hospital h ORDER BY h.hospital_id"))) {
        while (query.next()) {
            HospitalRow row;
            row.code = query.value(0).toString();
            row.name = query.value(1).toString();
            row.address = query.value(2).toString();
            row.contactPerson = query.value(3).toString();
            row.contactPhone = query.value(4).toString();
            row.doctorCount = query.value(5).toInt();
            row.patientCount = query.value(6).toInt();
            result.append(row);
        }
    }
    return result;
}

QVector<RoleDb::User> RoleDb::users() const
{
    if (!isAdmin()) { return {}; }
    QVector<User> result;
    QSqlQuery query(ads::DbConnection::instance().database());
    if (query.exec(QStringLiteral(
            "SELECT u.hospital_code, COALESCE(h.hospital_name,''), u.account, u.display_name,"
            "       u.role, u.active, u.created_at "
            "FROM t_user u LEFT JOIN t_hospital h ON h.hospital_code = u.hospital_code "
            "ORDER BY u.user_id"))) {
        while (query.next()) {
            User user;
            user.hospitalCode = query.value(0).toString();
            user.hospitalName = query.value(1).toString();
            user.account = query.value(2).toString();
            user.displayName = query.value(3).toString();
            user.role = query.value(4).toString();
            user.active = query.value(5).toInt() == 1;
            user.createdAt = query.value(6).toString();
            result.append(user);
        }
    }
    return result;
}

namespace {

bool validAccount(const QString &account)
{
    if (account.size() < 2 || account.size() > 32) {
        return false;
    }
    for (const QChar ch : account) {
        const ushort u = ch.unicode();
        const bool ok = (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z')
                        || (u >= '0' && u <= '9') || ch == QLatin1Char('_')
                        || ch == QLatin1Char('-');
        if (!ok) {
            return false;
        }
    }
    return true;
}

QByteArray randomSalt()
{
    QByteArray salt;
    for (int i = 0; i < 16; ++i) {
        salt.append(static_cast<char>(QRandomGenerator::global()->bounded(256)));
    }
    return salt;
}

int activeAdminCount()
{
    QSqlQuery query(ads::DbConnection::instance().database());
    if (query.exec(QStringLiteral(
            "SELECT COUNT(*) FROM t_user WHERE role = 'admin' AND active = 1"))
        && query.next()) {
        return query.value(0).toInt();
    }
    return 0;
}

} // namespace

bool RoleDb::updateHospital(const QString &code, const QString &name, const QString &address,
                            const QString &contactPerson, const QString &contactPhone,
                            QString *err) const
{
    if (!isAdmin()) { if (err) *err = "当前身份无权执行此操作。"; return false; }
    if (code.trimmed().isEmpty() || name.trimmed().isEmpty()) {
        if (err) *err = QStringLiteral("医院编码与名称不能为空。");
        return false;
    }
    QSqlQuery query(ads::DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "UPDATE t_hospital SET hospital_name = ?, address = ?, contact_person = ?,"
        " contact_phone = ?, row_version = row_version + 1, updated_at = ?"
        " WHERE hospital_code = ?"));
    query.addBindValue(name.trimmed());
    query.addBindValue(address.trimmed());
    query.addBindValue(contactPerson.trimmed());
    query.addBindValue(contactPhone.trimmed());
    query.addBindValue(nowTs());
    query.addBindValue(code.trimmed());
    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return false;
    }
    if (query.numRowsAffected() == 0) {
        if (err) *err = QStringLiteral("未找到医院 %1。").arg(code.trimmed());
        return false;
    }
    return true;
}

bool RoleDb::deleteHospital(const QString &code, QString *err) const
{
    if (!isAdmin()) { if (err) *err = "当前身份无权执行此操作。"; return false; }
    if (code.trimmed().isEmpty()) {
        if (err) *err = QStringLiteral("医院编码不能为空。");
        return false;
    }
    QSqlQuery count(ads::DbConnection::instance().database());
    count.prepare(QStringLiteral(
        "SELECT (SELECT COUNT(*) FROM t_user WHERE hospital_code = ?)"
        " + (SELECT COUNT(*) FROM t_patient p JOIN t_hospital h"
        "     ON h.hospital_id = p.hospital_id WHERE h.hospital_code = ?)"));
    count.addBindValue(code.trimmed());
    count.addBindValue(code.trimmed());
    if (count.exec() && count.next() && count.value(0).toInt() > 0) {
        if (err) *err = QStringLiteral("该医院下仍有医生账号或患者记录，不能删除；请先迁移数据或停用账号。");
        return false;
    }
    QSqlQuery del(ads::DbConnection::instance().database());
    del.prepare(QStringLiteral("DELETE FROM t_hospital WHERE hospital_code = ?"));
    del.addBindValue(code.trimmed());
    if (!del.exec()) {
        if (err) *err = del.lastError().text();
        return false;
    }
    if (del.numRowsAffected() == 0) {
        if (err) *err = QStringLiteral("未找到医院 %1。").arg(code.trimmed());
        return false;
    }
    return true;
}

bool RoleDb::createUser(const QString &hospitalCode, const QString &account,
                        const QString &displayName, const QString &password,
                        const QString &role, QString *err) const
{
    if (!isAdmin()) { if (err) *err = "当前身份无权执行此操作。"; return false; }
    const QString hc = hospitalCode.trimmed();
    const QString acc = account.trimmed();
    const QString name = displayName.trimmed();
    const QString r = role == QStringLiteral("admin") ? QStringLiteral("admin")
                                                      : QStringLiteral("doctor");
    if (hc.isEmpty() || !validAccount(acc) || name.isEmpty()) {
        if (err) *err = QStringLiteral("医院、账号（2~32 位字母数字/_/-）与姓名均不能为空。");
        return false;
    }
    if (password.size() < 6) {
        if (err) *err = QStringLiteral("密码至少 6 位。");
        return false;
    }
    QSqlQuery exist(ads::DbConnection::instance().database());
    exist.prepare(QStringLiteral("SELECT COUNT(*) FROM t_hospital WHERE hospital_code = ?"));
    exist.addBindValue(hc);
    if (!exist.exec() || !exist.next() || exist.value(0).toInt() == 0) {
        if (err) *err = QStringLiteral("医院编码 %1 不存在。").arg(hc);
        return false;
    }

    const QByteArray salt = randomSalt();
    const QString hash = QString::fromLatin1(pbkdf2(password, salt, kPbkdf2Iterations).toHex());
    QSqlQuery insert(ads::DbConnection::instance().database());
    insert.prepare(QStringLiteral(
        "INSERT INTO t_user (hospital_code, account, display_name, role, password_algo,"
        " password_iterations, password_salt, password_hash, active, created_at)"
        " VALUES (?,?,?,?, 'pbkdf2-sha256', ?, ?, ?, 1, ?)"));
    insert.addBindValue(hc);
    insert.addBindValue(acc);
    insert.addBindValue(name);
    insert.addBindValue(r);
    insert.addBindValue(kPbkdf2Iterations);
    insert.addBindValue(QString::fromLatin1(salt.toHex()));
    insert.addBindValue(hash);
    insert.addBindValue(nowTs());
    if (!insert.exec()) {
        if (err) *err = insert.lastError().text().contains(QStringLiteral("UNIQUE"))
                            ? QStringLiteral("该医院下已存在账号 %1。").arg(acc)
                            : insert.lastError().text();
        return false;
    }
    return true;
}

bool RoleDb::updateUser(const QString &hospitalCode, const QString &account,
                        const QString &displayName, const QString &role, QString *err) const
{
    if (!isAdmin()) { if (err) *err = "当前身份无权执行此操作。"; return false; }
    const QString hc = hospitalCode.trimmed();
    const QString acc = account.trimmed();
    const QString name = displayName.trimmed();
    const QString r = role == QStringLiteral("admin") ? QStringLiteral("admin")
                                                      : QStringLiteral("doctor");
    if (name.isEmpty()) {
        if (err) *err = QStringLiteral("姓名不能为空。");
        return false;
    }
    if (r == QStringLiteral("doctor") && activeAdminCount() <= 1) {
        QSqlQuery cur(ads::DbConnection::instance().database());
        cur.prepare(QStringLiteral(
            "SELECT role, active FROM t_user WHERE hospital_code = ? AND account = ?"));
        cur.addBindValue(hc);
        cur.addBindValue(acc);
        if (cur.exec() && cur.next() && cur.value(0).toString() == QStringLiteral("admin")
            && cur.value(1).toInt() == 1) {
            if (err) *err = QStringLiteral("系统至少保留一名启用状态的管理员，不能降级最后一个管理员。");
            return false;
        }
    }
    QSqlQuery update(ads::DbConnection::instance().database());
    update.prepare(QStringLiteral(
        "UPDATE t_user SET display_name = ?, role = ? WHERE hospital_code = ? AND account = ?"));
    update.addBindValue(name);
    update.addBindValue(r);
    update.addBindValue(hc);
    update.addBindValue(acc);
    if (!update.exec()) {
        if (err) *err = update.lastError().text();
        return false;
    }
    if (update.numRowsAffected() == 0) {
        if (err) *err = QStringLiteral("未找到账号 %1。").arg(acc);
        return false;
    }
    return true;
}

bool RoleDb::setUserPassword(const QString &hospitalCode, const QString &account,
                             const QString &password, QString *err) const
{
    if (!isAdmin()) { if (err) *err = "当前身份无权执行此操作。"; return false; }
    if (password.size() < 6) {
        if (err) *err = QStringLiteral("密码至少 6 位。");
        return false;
    }
    const QByteArray salt = randomSalt();
    const QString hash = QString::fromLatin1(pbkdf2(password, salt, kPbkdf2Iterations).toHex());
    QSqlQuery update(ads::DbConnection::instance().database());
    update.prepare(QStringLiteral(
        "UPDATE t_user SET password_salt = ?, password_hash = ?,"
        " password_algo = 'pbkdf2-sha256', password_iterations = ?"
        " WHERE hospital_code = ? AND account = ?"));
    update.addBindValue(QString::fromLatin1(salt.toHex()));
    update.addBindValue(hash);
    update.addBindValue(kPbkdf2Iterations);
    update.addBindValue(hospitalCode.trimmed());
    update.addBindValue(account.trimmed());
    if (!update.exec()) {
        if (err) *err = update.lastError().text();
        return false;
    }
    if (update.numRowsAffected() == 0) {
        if (err) *err = QStringLiteral("未找到账号 %1。").arg(account.trimmed());
        return false;
    }
    return true;
}

bool RoleDb::setUserActive(const QString &hospitalCode, const QString &account,
                           bool active, QString *err) const
{
    if (!isAdmin()) { if (err) *err = "当前身份无权执行此操作。"; return false; }
    if (!active && activeAdminCount() <= 1) {
        QSqlQuery cur(ads::DbConnection::instance().database());
        cur.prepare(QStringLiteral(
            "SELECT role, active FROM t_user WHERE hospital_code = ? AND account = ?"));
        cur.addBindValue(hospitalCode.trimmed());
        cur.addBindValue(account.trimmed());
        if (cur.exec() && cur.next() && cur.value(0).toString() == QStringLiteral("admin")
            && cur.value(1).toInt() == 1) {
            if (err) *err = QStringLiteral("系统至少保留一名启用状态的管理员，不能停用该账号。");
            return false;
        }
    }
    QSqlQuery update(ads::DbConnection::instance().database());
    update.prepare(QStringLiteral(
        "UPDATE t_user SET active = ? WHERE hospital_code = ? AND account = ?"));
    update.addBindValue(active ? 1 : 0);
    update.addBindValue(hospitalCode.trimmed());
    update.addBindValue(account.trimmed());
    if (!update.exec()) {
        if (err) *err = update.lastError().text();
        return false;
    }
    if (update.numRowsAffected() == 0) {
        if (err) *err = QStringLiteral("未找到账号 %1。").arg(account.trimmed());
        return false;
    }
    return true;
}

bool RoleDb::deleteUser(const QString &hospitalCode, const QString &account, QString *err) const
{
    if (!isAdmin()) { if (err) *err = "当前身份无权执行此操作。"; return false; }
    QSqlQuery cur(ads::DbConnection::instance().database());
    cur.prepare(QStringLiteral(
        "SELECT role, active FROM t_user WHERE hospital_code = ? AND account = ?"));
    cur.addBindValue(hospitalCode.trimmed());
    cur.addBindValue(account.trimmed());
    if (!cur.exec() || !cur.next()) {
        if (err) *err = QStringLiteral("未找到账号 %1。").arg(account.trimmed());
        return false;
    }
    if (cur.value(0).toString() == QStringLiteral("admin") && cur.value(1).toInt() == 1
        && activeAdminCount() <= 1) {
        if (err) *err = QStringLiteral("不能删除最后一个启用状态的管理员账号。");
        return false;
    }
    QSqlQuery del(ads::DbConnection::instance().database());
    del.prepare(QStringLiteral("DELETE FROM t_user WHERE hospital_code = ? AND account = ?"));
    del.addBindValue(hospitalCode.trimmed());
    del.addBindValue(account.trimmed());
    if (!del.exec()) {
        if (err) *err = del.lastError().text();
        return false;
    }
    return true;
}

bool RoleDb::writeAudit(const QString &actorType, const QString &actorId,
                        const QString &hospitalCode, const QString &action,
                        const QString &targetType, const QString &targetId,
                        const QString &detail) const
{
    QSqlDatabase db = ads::DbConnection::instance().database();
    QString prevHash = QStringLiteral("GENESIS");
    QSqlQuery last(db);
    if (last.exec(QStringLiteral("SELECT row_hash FROM t_audit_log ORDER BY log_id DESC LIMIT 1"))
        && last.next()) {
        prevHash = last.value(0).toString();
    }

    const QString at = nowTs();
    const QString payload = QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8")
                                .arg(prevHash, at, actorType, actorId, hospitalCode,
                                     action, targetType, targetId);
    const QString rowHash = sha256Hex(payload.toUtf8());

    QSqlQuery insert(db);
    insert.prepare(QStringLiteral(
        "INSERT INTO t_audit_log (logged_at, actor_type, actor_id, hospital_code, action,"
        " target_type, target_id, detail, prev_hash, row_hash) VALUES (?,?,?,?,?,?,?,?,?,?)"));
    insert.addBindValue(at);
    insert.addBindValue(actorType);
    insert.addBindValue(actorId);
    insert.addBindValue(hospitalCode);
    insert.addBindValue(action);
    insert.addBindValue(targetType);
    insert.addBindValue(targetId);
    insert.addBindValue(detail);
    insert.addBindValue(prevHash);
    insert.addBindValue(rowHash);
    if (!insert.exec()) {
        qWarning() << "[audit] 写入失败：" << insert.lastError().text();
        return false;
    }
    return true;
}

QVector<RoleDb::AuditRow> RoleDb::auditRows(int limit) const
{
    if (!isAdmin()) { return {}; }
    QVector<AuditRow> rows;
    QSqlQuery query(ads::DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "SELECT logged_at, actor_type || ' ' || actor_id, action,"
        "       COALESCE(target_type,'') || ':' || COALESCE(target_id,''),"
        "       COALESCE(detail,''), row_hash "
        "FROM t_audit_log ORDER BY log_id DESC LIMIT ?"));
    query.addBindValue(limit);
    if (query.exec()) {
        while (query.next()) {
            AuditRow row;
            row.at = query.value(0).toString();
            row.actor = query.value(1).toString();
            // 早期失败日志可能直接使用了证件号。
            static const QRegularExpression idNumber("(?<![0-9])[0-9]{17}[0-9Xx](?![0-9])");
            row.actor.replace(idNumber, "已隐藏证件号");
            row.action = query.value(2).toString();
            row.target = query.value(3).toString();
            row.detail = query.value(4).toString();
            row.detail.replace(idNumber, "已隐藏证件号");
            row.rowHash = query.value(5).toString().left(12) + QStringLiteral("…");
            rows.append(row);
        }
    }
    return rows;
}

// ---------------------------------------------------------------------------
// 填写码与待办
// ---------------------------------------------------------------------------

QString RoleDb::responseIdFor(const FillCode &fc)
{
    return QStringLiteral("RC-%1-%2").arg(fc.code, fc.scaleCode);
}

QVector<RoleDb::FillCode> RoleDb::fillCodes() const
{
    QVector<FillCode> result;
    QSqlQuery query(ads::DbConnection::instance().database());
    query.prepare(QStringLiteral(
            "SELECT f.code, f.hospital_code, f.patient_uuid, COALESCE(p.name,''),"
            "       COALESCE(p.gender,0), COALESCE(p.birth_date,''), f.visit_uuid,"
            "       COALESCE(v.visit_seq,1), COALESCE(v.visit_date,''), f.scale_code,"
            "       f.respondent_hint, f.status,"
            "       COALESCE(f.created_by,''), COALESCE(f.created_at,''), COALESCE(f.expires_at,''), s.state "
            "FROM t_fill_code f "
            "LEFT JOIN t_patient p ON p.patient_uuid = f.patient_uuid "
            "LEFT JOIN t_visit v   ON v.visit_uuid   = f.visit_uuid "
            "LEFT JOIN t_hospital h ON p.hospital_id=h.hospital_id "
            "LEFT JOIN t_scale_session s ON s.hospital_id=f.hospital_code AND s.response_id='RC-'||f.code||'-'||f.scale_code "
            "WHERE h.hospital_code=f.hospital_code AND p.is_deleted=0 AND v.patient_id=p.patient_id AND v.hospital_id=p.hospital_id "
            "AND (? OR (h.hospital_code=? AND ?='doctor') OR "
            "(f.patient_uuid=? AND f.hospital_code=? AND f.respondent_hint!='clinician' AND f.scale_code!='mmse')) "
            "ORDER BY f.patient_uuid, f.code"));
    query.addBindValue(isAdmin());
    query.addBindValue(m_user.hospitalCode);
    query.addBindValue(m_user.role);
    query.addBindValue(m_patient.uuid);
    query.addBindValue(m_patient.hospitalCode);
    if (!query.exec()) return result;
    while (query.next()) {
        FillCode fc;
        fc.code = query.value(0).toString();
        fc.hospitalCode = query.value(1).toString();
        fc.patientUuid = query.value(2).toString();
        fc.patientName = query.value(3).toString();
        const QString gender = genderText(query.value(4).toInt());
        const int age = ageFrom(query.value(5).toString());
        fc.patientInfo = QStringLiteral("%1 %2岁").arg(gender).arg(age < 0 ? QStringLiteral("—") : QString::number(age));
        fc.visitUuid = query.value(6).toString();
        const int seq = query.value(7).toInt();
        fc.visitLabel = (seq <= 1 ? QStringLiteral("基线（第1次）")
                                  : QStringLiteral("第%1次随访").arg(seq))
                        + QStringLiteral(" · ") + query.value(8).toString();
        fc.scaleCode = query.value(9).toString();
        fc.scaleTitle = scaleTitle(fc.scaleCode);
        fc.respondentHint = query.value(10).toString();
        fc.status = query.value(11).toString();
        fc.createdBy = query.value(12).toString();
        fc.createdAt = query.value(13).toString();
        fc.expiresAt = query.value(14).toString();

        fc.sessionState = query.value(15).toString();
        const auto expiry = QDate::fromString(fc.expiresAt, Qt::ISODate);
        if (expiry.isValid() && expiry < QDate::currentDate() && fc.sessionState != "submitted")
            fc.status = "expired";
        result.append(fc);
    }
    return result;
}

QVector<RoleDb::FillCode> RoleDb::tasksForPatient(const QString &patientUuid) const
{
    QVector<FillCode> result;
    for (const FillCode &fc : fillCodes()) {
        if (fc.patientUuid == patientUuid && fc.status == "active" && fc.respondentHint != "clinician" && fc.scaleCode != "mmse" && fc.sessionState != "voided") {
            result.append(fc);
        }
    }
    return result;
}

bool RoleDb::revokeFillCode(const QString &code, QString *err) const
{
    if (!isAdmin()) { if (err) *err = "当前身份无权执行此操作。"; return false; }
    QSqlQuery query(ads::DbConnection::instance().database());
    query.prepare(QStringLiteral("UPDATE t_fill_code SET status = 'revoked' WHERE code = ?"));
    query.addBindValue(code);
    if (!query.exec()) {
        if (err) *err = QStringLiteral("作废失败：%1").arg(query.lastError().text());
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// 身份证登录
// ---------------------------------------------------------------------------

bool RoleDb::isValidIdCard(const QString &idCard, QString *err)
{
    const QString id = idCard.trimmed().toUpper();
    if (id.size() != 18) {
        if (err) *err = QStringLiteral("身份证号应为 18 位，请核对后重新输入。");
        return false;
    }
    for (int i = 0; i < 17; ++i) {
        if (!id.at(i).isDigit()) {
            if (err) *err = QStringLiteral("身份证号前 17 位应为数字，请核对后重新输入。");
            return false;
        }
    }
    const QDate birth = QDate::fromString(id.mid(6, 8), QStringLiteral("yyyyMMdd"));
    if (!birth.isValid()) {
        if (err) *err = QStringLiteral("身份证号中的出生日期无效，请核对后重新输入。");
        return false;
    }
    if (id.at(17) != idCardCheckDigit(id.left(17))) {
        if (err) *err = QStringLiteral("身份证号校验位不正确，请核对后重新输入。");
        return false;
    }
    return true;
}

RoleDb::PatientInfo RoleDb::patientInfo(const QString &patientUuid) const
{
    return canAccessPatient(patientUuid) ? lookupPatient(patientUuid) : PatientInfo{};
}

RoleDb::PatientInfo RoleDb::lookupPatient(const QString &patientUuid) const
{
    PatientInfo info;
    QSqlQuery query(ads::DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "SELECT p.patient_uuid, p.name, COALESCE(p.id_card,''), COALESCE(p.gender,0),"
        "       COALESCE(p.birth_date,''), COALESCE(p.patient_no,''), COALESCE(p.phone1,''),"
        "       COALESCE(p.address,''), COALESCE(h.hospital_code,''), COALESCE(h.hospital_name,''),"
        "       (SELECT MAX(v.visit_date) FROM t_visit v WHERE v.patient_id = p.patient_id),"
        " COALESCE((SELECT status FROM t_patient_profile WHERE patient_uuid=p.patient_uuid),'在访')"
        " FROM t_patient p LEFT JOIN t_hospital h ON h.hospital_id = p.hospital_id"
        " WHERE p.patient_uuid = ? AND p.is_deleted = 0"));
    query.addBindValue(patientUuid);
    if (!query.exec() || !query.next()) {
        return info;
    }
    info.uuid = query.value(0).toString();
    info.name = query.value(1).toString();
    info.idCard = query.value(2).toString();
    info.gender = genderText(query.value(3).toInt());
    info.birthDate = query.value(4).toString();
    info.age = ageFrom(info.birthDate);
    info.localCode = query.value(5).toString();
    info.phone = query.value(6).toString();
    info.address = query.value(7).toString();
    info.hospitalCode = query.value(8).toString();
    info.hospitalName = query.value(9).toString();
    info.lastVisit = query.value(10).toString();
    info.status = query.value(11).toString();
    return info;
}

bool RoleDb::verifyIdCard(const QString &idCard, PatientInfo *out, QString *err) const
{
    if (!isValidIdCard(idCard, err)) {
        return false;
    }
    const QString id = idCard.trimmed().toUpper();
    QSqlQuery query(ads::DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "SELECT patient_uuid FROM t_patient WHERE UPPER(TRIM(id_card)) = ? AND is_deleted = 0"));
    query.addBindValue(id);
    if (!query.exec() || !query.next()) {
        if (err) *err = QStringLiteral("本院没有该身份证号的档案，请联系医生确认是否已建档。");
        return false;
    }
    const auto uuid = query.value(0).toString();
    if (query.next()) {
        if (err) *err = "该证件对应多份档案，请联系医院核对后再登录。";
        return false;
    }
    if (out) {
        *out = lookupPatient(uuid);
        if (out->uuid.isEmpty()) return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// 随访
// ---------------------------------------------------------------------------

QVector<RoleDb::VisitRow> RoleDb::visits() const
{
    QVector<VisitRow> rows;
    QSqlQuery query(ads::DbConnection::instance().database());
    query.prepare(QStringLiteral(
            "SELECT v.visit_uuid, p.patient_uuid, COALESCE(p.name,''), COALESCE(v.visit_seq,1),"
            "       COALESCE(v.visit_type,1), COALESCE(v.visit_date,''),"
            "       COALESCE(v.researcher_name,''), COALESCE(v.status,1) "
            "FROM t_visit v JOIN t_patient p ON p.patient_id = v.patient_id "
            "JOIN t_hospital h ON h.hospital_id=p.hospital_id AND h.hospital_id=v.hospital_id "
            "WHERE p.is_deleted=0 AND (? OR h.hospital_code=?) ORDER BY p.patient_id, v.visit_date DESC"));
    query.addBindValue(isAdmin());
    query.addBindValue(m_user.hospitalCode);
    if (!query.exec()) {
        return rows;
    }
    while (query.next()) {
        VisitRow row;
        row.uuid = query.value(0).toString();
        row.patientUuid = query.value(1).toString();
        row.patientName = query.value(2).toString();
        row.seq = query.value(3).toInt();
        row.type = query.value(4).toInt() == 1 ? QStringLiteral("基线") : QStringLiteral("随访");
        row.date = query.value(5).toString();
        row.researcher = query.value(6).toString();
        row.status = query.value(7).toInt() == 2 ? QStringLiteral("已完成") : QStringLiteral("进行中");
        rows.append(row);
    }
    return rows;
}

bool RoleDb::addPatient(const ads::PatientRecord &record, QString *err) const
{
    if (!isAdmin() && (m_user.role != "doctor" || record.hospitalId != m_user.hospitalCode)) { if (err) *err = "当前身份无权执行此操作。"; return false; }
    ads::SqlPatientService service;
    const ads::ServiceResult result = service.addPatient(record);
    if (!result.ok) {
        if (err) *err = result.message;
        return false;
    }
    return true;
}

bool RoleDb::addVisit(const QString &patientUuid, const QDate &date, int visitType,
                      const QString &researcher, QString *err) const
{
    if ((!isAdmin() && m_user.role != "doctor") || !canAccessPatient(patientUuid)) { if (err) *err = "当前身份无权执行此操作。"; return false; }
    const int patientId = ads::SqlPatientService::patientIdForUuid(patientUuid);
    if (patientId <= 0) {
        if (err) *err = QStringLiteral("找不到该患者，无法新增随访。");
        return false;
    }
    QVariantMap visit;
    visit.insert(QStringLiteral("patient_id"), patientId);
    visit.insert(QStringLiteral("visit_date"), date.toString(QStringLiteral("yyyy-MM-dd")));
    visit.insert(QStringLiteral("visit_type"), visitType);
    visit.insert(QStringLiteral("researcher_name"), researcher);
    visit.insert(QStringLiteral("informant_present"), 1);
    ads::VisitDao dao;
    QString reason;
    if (!dao.insert(visit, &reason)) {
        if (err) *err = reason;
        return false;
    }
    return true;
}

bool RoleDb::addHospital(const QString &code, const QString &name, const QString &address,
                         QString *err) const
{
    if (!isAdmin()) { if (err) *err = "当前身份无权执行此操作。"; return false; }
    if (code.trimmed().isEmpty() || name.trimmed().isEmpty()) {
        if (err) *err = QStringLiteral("医院编码与名称不能为空。");
        return false;
    }
    QVariantMap record;
    record.insert(QStringLiteral("hospital_code"), code.trimmed());
    record.insert(QStringLiteral("hospital_name"), name.trimmed());
    record.insert(QStringLiteral("address"), address.trimmed());
    ads::HospitalDao dao;
    QString reason;
    if (!dao.insert(record, &reason)) {
        if (err) *err = reason;
        return false;
    }
    return true;
}

namespace {
bool checkSnapshot(QSqlDatabase db, const QString &schema, QString *err)
{
    QSqlQuery q(db);
    if (!q.exec("PRAGMA " + schema + ".integrity_check") || !q.next() || q.value(0) != "ok"
        || !q.exec("PRAGMA " + schema + ".foreign_key_check") || q.next()
        || !q.exec("SELECT 1 FROM " + schema + ".t_user WHERE role='admin' AND active=1 LIMIT 1")
        || !q.next()) {
        if (err) *err = "数据库损坏、关联不完整或缺少启用的管理员。";
        return false;
    }
    return true;
}

bool attachSnapshot(QSqlDatabase db, const QString &file, QString *err)
{
    QSqlQuery q(db);
    q.prepare("ATTACH DATABASE ? AS snapshot");
    q.addBindValue(file);
    if (q.exec()) return true;
    if (err) *err = "无法打开备份文件：" + q.lastError().text();
    return false;
}
}

bool RoleDb::backupDatabase(const QString &target, QString *err) const
{
    if (!isAdmin() || target.isEmpty() || QFileInfo::exists(target)) {
        if (err) *err = "仅管理员可备份，请选择一个尚不存在的文件。";
        return false;
    }
    // VACUUM INTO 读取包含已提交 WAL 内容的一致快照。校验后才发布文件。
    QTemporaryFile temp(target + ".XXXXXX");
    if (!temp.open()) {
        if (err) *err = temp.errorString();
        return false;
    }
    temp.close();
    auto db = ads::DbConnection::instance().database();
    QSqlQuery q(db);
    q.prepare("VACUUM main INTO ?");
    q.addBindValue(temp.fileName());
    if (!q.exec()) {
        if (err) *err = q.lastError().text();
        return false;
    }
    q.finish();
    if (!attachSnapshot(db, temp.fileName(), err)) return false;
    const bool valid = checkSnapshot(db, "snapshot", err);
    if (!q.exec("DETACH DATABASE snapshot") || !valid || !temp.rename(target)) {
        if (err && valid) *err = "无法保存备份，请检查目标路径。";
        return false;
    }
    temp.setAutoRemove(false);
    return true;
}

bool RoleDb::restoreDatabase(const QString &source, QString *safetyCopy, QString *err) const
{
    if (!isAdmin() || !QFileInfo(source).isFile() || QFileInfo(source) == QFileInfo(m_dbPath)) {
        if (err) *err = "仅管理员可恢复，请选择独立备份文件。";
        return false;
    }
    // 在独立副本上检查备份，原文件始终保持不变。
    QTemporaryFile temp(m_dbPath + ".restore-XXXXXX");
    QFile input(source);
    if (QFileInfo::exists(source + "-wal") || !input.open(QIODevice::ReadOnly) || !temp.open()) {
        if (err) *err = "请选择已关闭的独立数据库快照。";
        return false;
    }
    while (!input.atEnd()) {
        const auto bytes = input.read(1024 * 1024);
        if (bytes.isEmpty() || temp.write(bytes) != bytes.size()) {
            if (err) *err = "无法读取备份或磁盘空间不足。";
            return false;
        }
    }
    temp.close();
    const QString backup = m_dbPath + ".before-restore-" + QUuid::createUuid().toString(QUuid::Id128) + ".sqlite";
    if (!backupDatabase(backup, err)) return false;
    if (safetyCopy) *safetyCopy = backup;
    auto db = ads::DbConnection::instance().database();
    if (!attachSnapshot(db, temp.fileName(), err)) return false;
    auto detach = qScopeGuard([db] { QSqlQuery(db).exec("DETACH DATABASE snapshot"); });
    QSqlQuery q(db);
    if (!checkSnapshot(db, "snapshot", err)) return false;
    // 保留当前库的表、约束、索引和连接。只接受同版本完整快照。
    const QString schema = "SELECT type,name,sql FROM %1.sqlite_schema WHERE name NOT GLOB 'sqlite_*'";
    for (const auto &pair : {QStringList{"main","snapshot"}, QStringList{"snapshot","main"}}) {
        if (!q.exec(schema.arg(pair[0]) + " EXCEPT " + schema.arg(pair[1])) || q.next()
            || !q.exec("SELECT version,checksum FROM " + pair[0] + ".t_schema_version EXCEPT "
                       "SELECT version,checksum FROM " + pair[1] + ".t_schema_version") || q.next()) {
            if (err) *err = "备份结构或迁移版本不匹配，已取消恢复。";
            return false;
        }
    }
    QStringList tables;
    if (!q.exec("SELECT name FROM main.sqlite_schema WHERE type='table' AND name NOT GLOB 'sqlite_*' ORDER BY rowid")) {
        if (err) *err = q.lastError().text();
        return false;
    }
    while (q.next()) tables << '"' + q.value(0).toString().replace("\"", "\"\"") + '"';
    q.finish();
    if (!db.transaction()) {
        if (err) *err = db.lastError().text();
        return false;
    }
    auto rollback = qScopeGuard([&] { db.rollback(); });
    auto execute = [&](const QString &sql) {
        if (q.exec(sql)) return true;
        if (err) *err = "恢复失败，已取消更改：" + q.lastError().text();
        return false;
    };
    if (!execute("PRAGMA defer_foreign_keys=ON")) return false;
    for (auto it = tables.crbegin(); it != tables.crend(); ++it)
        if (!execute("DELETE FROM main." + *it)) return false;
    for (const auto &table : tables)
        if (!execute("INSERT INTO main." + table + " SELECT * FROM snapshot." + table)) return false;
    if (!checkSnapshot(db, "main", err)) return false;
    if (!db.commit()) {
        if (err) *err = db.lastError().text();
        return false;
    }
    rollback.dismiss();
    return true;
}

QVector<QPair<QString, int>> RoleDb::respondentStats() const
{
    QVector<QPair<QString, int>> rows;
    QSqlQuery query(ads::DbConnection::instance().database());
    query.prepare("SELECT respondent_type, COUNT(*) FROM t_response_party WHERE (? OR hospital_id=?) "
                  "GROUP BY respondent_type ORDER BY COUNT(*) DESC");
    query.addBindValue(isAdmin());
    query.addBindValue(m_user.hospitalCode);
    if (query.exec()) {
        while (query.next()) {
            rows.append({query.value(0).toString(), query.value(1).toInt()});
        }
    }
    return rows;
}

bool RoleDb::createFillCode(const QString &hospitalCode, const QString &patientUuid,
                            const QString &visitUuid, const QString &scaleCode,
                            const QString &respondentHint, const QString &createdBy,
                            QString *codeOut, QString *err) const
{
    if ((!isAdmin() && m_user.role != "doctor") || !canAccessPatient(patientUuid, hospitalCode)) { if (err) *err = "当前身份无权执行此操作。"; return false; }
    QSqlQuery visit(ads::DbConnection::instance().database());
    visit.prepare("SELECT 1 FROM t_visit v JOIN t_patient p USING(patient_id) "
                  "WHERE v.visit_uuid=? AND p.patient_uuid=? AND v.hospital_id=p.hospital_id");
    visit.addBindValue(visitUuid);
    visit.addBindValue(patientUuid);
    if (!visit.exec() || !visit.next() || (scaleCode == "mmse" && respondentHint != "clinician")) {
        if (err) *err = "随访不属于该患者或量表填写身份不匹配。";
        return false;
    }
    QString code;
    for (int attempt = 0; attempt < 20; ++attempt) {
        code = QString::number(QRandomGenerator::global()->bounded(100000, 999999));
        QSqlQuery exists(ads::DbConnection::instance().database());
        exists.prepare(QStringLiteral("SELECT 1 FROM t_fill_code WHERE code = ?"));
        exists.addBindValue(code);
        if (exists.exec() && !exists.next()) {
            break;
        }
        code.clear();
    }
    if (code.isEmpty()) {
        if (err) *err = QStringLiteral("生成填写码失败，请重试。");
        return false;
    }

    QSqlQuery insert(ads::DbConnection::instance().database());
    insert.prepare(QStringLiteral(
        "INSERT INTO t_fill_code (code, hospital_code, patient_uuid, visit_uuid, scale_code,"
        " respondent_hint, status, expires_at, used_count, created_by, created_at)"
        " VALUES (?,?,?,?,?,?, 'active', ?, 0, ?, ?)"));
    insert.addBindValue(code);
    insert.addBindValue(hospitalCode);
    insert.addBindValue(patientUuid);
    insert.addBindValue(visitUuid);
    insert.addBindValue(scaleCode);
    insert.addBindValue(respondentHint);
    insert.addBindValue(QDate::currentDate().addDays(7).toString(QStringLiteral("yyyy-MM-dd")));
    insert.addBindValue(createdBy);
    insert.addBindValue(nowTs());
    if (!insert.exec()) {
        if (err) *err = QStringLiteral("写入填写码失败：%1").arg(insert.lastError().text());
        return false;
    }
    if (codeOut) *codeOut = code;
    return true;
}

// ---------------------------------------------------------------------------
// 答卷读写
// ---------------------------------------------------------------------------

bool RoleDb::saveTask(const FillCode &fc, ScaleAnswerSheet sheet, const QString &respondent,
                      const QString &relation, bool submit, QString *err) const
{
    auto fail = [err](const QString &message) {
        if (err) *err = message;
        return false;
    };
    if (!canAccessTask(fc, true)) return fail("任务已失效、已提交或无权填写。");
    const bool staff = m_patient.uuid.isEmpty();
    const bool family = respondent == "informant";
    if (respondent != "patient" && !family && !(staff && respondent == "clinician"))
        return fail("请选择实际答案提供者。");
    if (family && relation.trimmed().isEmpty()) return fail("请注明知情者与患者的关系。");
    if (fc.scaleCode == "mmse" && (!staff || respondent != "clinician"))
        return fail("MMSE 须由医务人员评定。");

    const QString id = responseIdFor(fc);
    ads::ScaleStore store;
    auto session = store.loadSession(fc.hospitalCode, id);
    if (!session.responseId.isEmpty() && (session.state != "draft" || session.patientId != fc.patientUuid
                                         || session.scaleCode != fc.scaleCode))
        return fail("答卷已锁定或患者不匹配。");
    if (session.responseId.isEmpty()) {
        session.hospitalId = fc.hospitalCode;
        session.responseId = id;
        session.patientId = fc.patientUuid;
        session.scaleCode = fc.scaleCode;
        session.assessmentDate = QDate::currentDate().toString(Qt::ISODate);
        session.scaleVersion = "v1.0.0";
        session.createdAtMs = QDateTime::currentMSecsSinceEpoch();
    }
    session.state = submit ? "submitted" : "draft";
    session.updatedAtMs = QDateTime::currentMSecsSinceEpoch();
    const QString actor = staff ? "doctor" : family ? "family" : "patient";
    session.submitterId = staff ? m_user.account : fc.patientUuid;
    session.evaluatorId = respondent == "clinician" ? m_user.account : QString();
    session.notes = QJsonDocument(QJsonObject{{"visit", fc.visitUuid}}).toJson(QJsonDocument::Compact);
    if (fc.scaleCode == "mmse") {
        sheet.clearAnswerAt(sheet.indexOf("total"));
        ads::neuropsych::recalculateDerived(fc.scaleCode, &sheet, nullptr);
    }
    bool core = false;
    for (int i = 0; i < sheet.count(); ++i) {
        const auto &spec = sheet.specAt(i);
        const auto *field = m_dictionary.field(fc.scaleCode, spec.fieldCode);
        if (!field || spec.scaleCode != fc.scaleCode || spec.purpose != field->purpose
            || spec.valueType != field->valueType) return fail("量表字段不匹配。");
        if (!sheet.isCollected(i)) continue;
        if (!staff && field->purpose != "response") return fail("评定字段仅由医务人员填写。");
        const auto check = validateAnswer(*field, sheet.answerAt(i));
        if (!check.ok) return fail(field->label + "：" + check.message);
        core |= field->core;
    }
    if (submit && !core) return fail("请至少完成一项标有「核心」的题目。");
    QVector<ads::ScaleResultRecord> rows;
    for (const auto &r : sheet.resultRows({fc.hospitalCode, id, fc.patientUuid, fc.scaleCode,
                                           session.assessmentDate, 1}))
        rows.append(ads::ScaleResultRecord{r.hospitalId,r.responseId,r.fieldCode,r.occurrenceKey,
                                            r.purpose,r.valueType,r.valueJson,r.answerState,r.optionCode});
    auto metadata = [&] {
        QSqlQuery q(ads::DbConnection::instance().database());
        q.prepare("INSERT OR REPLACE INTO t_response_party "
                  "(hospital_id,response_id,respondent_type,respondent_relation,operator_type,operator_id,fill_code,recorded_at) "
                  "VALUES (?,?,?,?,?,?,?,?)");
        for (const auto &v : {fc.hospitalCode, id, respondent, family ? relation.trimmed() : QString(),
                              actor, session.submitterId, fc.code, nowTs()}) q.addBindValue(v);
        if (!q.exec()) return fail("记录答案来源失败：" + q.lastError().text());
        if (submit) {
            q.prepare("UPDATE t_fill_code SET used_count=used_count+1 WHERE code=? AND status='active'");
            q.addBindValue(fc.code);
            if (!q.exec() || q.numRowsAffected() != 1) return fail("更新任务失败。");
        }
        return writeAudit(actor, session.submitterId, fc.hospitalCode, submit ? "submit" : "save_draft",
                          "response", id, respondentText(respondent) + " · " + fc.scaleTitle)
               || fail("写入操作记录失败。");
    };
    if (!submit) return store.saveDraft(session, rows, err, metadata);
    return store.submitResponse(session, rows, 1, err, metadata) == ads::ScaleStore::SubmitStatus::Ok;
}

bool RoleDb::responseDetail(const FillCode &fc, ResponseDetail *out, QString *err) const
{
    if (!canAccessTask(fc)) { if (err) *err = "当前身份无权执行此操作。"; return false; }
    if (!out) {
        return false;
    }
    ads::SqlAssessmentService service;
    const QString responseId = responseIdFor(fc);
    const ads::AssessmentSession session = service.loadSession(fc.hospitalCode, responseId);
    if (session.responseId.isEmpty()) {
        if (err) *err = QStringLiteral("这份任务还没有任何作答记录。");
        return false;
    }

    ResponseDetail detail;
    detail.task = fc;
    detail.responseId = responseId;
    detail.state = session.state;
    detail.assessmentDate = session.assessmentDate;
    detail.revision = session.revision;

    // 正式生效读统一结果表，草稿读本地扩展层。
    const QVector<ads::AssessmentResultRow> rows =
        session.state == QStringLiteral("submitted")
            ? service.listResults(fc.hospitalCode, responseId)
            : service.loadDraftResults(fc.hospitalCode, responseId);

    detail.evaluatorId = session.evaluatorId;
    const auto fields = m_dictionary.fieldsOf(fc.scaleCode);
    for (const auto &field : fields) {
        AnswerItem item{field.fieldCode, field.label, "未作答", "blank"};
        for (const auto &r : rows) {
            if (r.fieldCode != field.fieldCode) continue;
            ++detail.answered;
            item.answerState = r.answerState;
            if (r.answerState != "answered") {
                AnswerState state;
                item.answerText = !r.optionCode.isEmpty() ? field.meaningOfOption(r.optionCode)
                    : parseAnswerState(r.answerState, &state) ? answerStateLabel(state) : r.answerState;
            } else {
                auto array = QJsonDocument::fromJson(("[" + r.valueJson + "]").toUtf8()).array();
                if (!array.isEmpty() && array.first().isArray()) array = array.first().toArray();
                QStringList values;
                for (auto v : array) {
                    const QString value = v.toVariant().toString();
                    values << (field.option(value) ? field.meaningOfOption(value) : value);
                }
                item.answerText = values.join("、");
                if (!field.unit.isEmpty()) item.answerText += " " + field.unit;
            }
            break;
        }
        if (field.purpose == "response" || item.answerState != "blank") detail.items.append(item);
    }
    detail.total = detail.items.size();

    QSqlQuery party(ads::DbConnection::instance().database());
    party.prepare(QStringLiteral(
        "SELECT respondent_type, COALESCE(respondent_relation,''), COALESCE(operator_type,''),"
        "       COALESCE(operator_id,''), COALESCE(recorded_at,'') "
        "FROM t_response_party WHERE hospital_id = ? AND response_id = ?"));
    party.addBindValue(fc.hospitalCode);
    party.addBindValue(responseId);
    if (party.exec() && party.next()) {
        detail.respondentType = party.value(0).toString();
        detail.respondentText = respondentText(detail.respondentType);
        detail.respondentRelation = party.value(1).toString();
        detail.operatorType = party.value(2).toString();
        detail.operatorId = party.value(3).toString();
        detail.recordedAt = party.value(4).toString();
    } else {
        detail.respondentType = QStringLiteral("patient");
        detail.respondentText = respondentText(detail.respondentType);
    }

    *out = detail;
    return true;
}

// ---------------------------------------------------------------------------
// 多医院合并
// ---------------------------------------------------------------------------

bool RoleDb::createExternalSample(const QString &path, QString *err) const
{
    if (!isAdmin() || path.isEmpty() || QFileInfo::exists(path)) {
        if (err) *err = "无法创建独立演练库，已有文件不会被覆盖。";
        return false;
    }
    QTemporaryFile sample(path + ".XXXXXX");
    if (!sample.open()) {
        if (err) *err = sample.errorString();
        return false;
    }
    sample.close();
    const QString connectionName = QStringLiteral("ext_sample");
    auto cleanup = qScopeGuard([&] { QSqlDatabase::removeDatabase(connectionName); });
    QSqlDatabase ext = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
    ext.setDatabaseName(sample.fileName());
    if (!ext.open()) {
        if (err) *err = QStringLiteral("创建外院样例库失败：%1").arg(ext.lastError().text());
        return false;
    }

    QFile schemaFile(QStringLiteral(":/db/schema.sql"));
    if (!schemaFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (err) *err = QStringLiteral("读取建库脚本失败。");
        return false;
    }
    const QString script = QString::fromUtf8(schemaFile.readAll());
    schemaFile.close();
    for (const QString &statement : splitStatements(script)) {
        QSqlQuery query(ext);
        if (!query.exec(statement)) {
            if (err) *err = QStringLiteral("外院库建表失败：%1").arg(query.lastError().text());
            return false;
        }
    }

    // 样例内容固定（UUID 与时间戳都写死），这样重复执行合并时结果稳定：
    // 第二次起走"完全一致跳过"，不会因为随机 UUID 撞上 hospital_code 唯一约束而报错。
    const QString ts = QStringLiteral("2026-12-20 09:30:00");
    const QString extHospitalUuid = QStringLiteral("e1000000-0000-4000-8000-000000000001");
    const QString extPatientUuid = QStringLiteral("e1000000-0000-4000-8000-000000000002");
    const QString extVisitUuid = QStringLiteral("e1000000-0000-4000-8000-000000000003");

    QSqlQuery hospital(ext);
    hospital.prepare(QStringLiteral(
        "INSERT INTO t_hospital (hospital_uuid, hospital_code, hospital_name, address,"
        " row_version, sync_status, created_at, updated_at) VALUES (?,?,?,?,1,0,?,?)"));
    hospital.addBindValue(extHospitalUuid);
    hospital.addBindValue(QStringLiteral("WX-GER"));
    hospital.addBindValue(QStringLiteral("无锡市人民医院 · 老年科"));
    hospital.addBindValue(QStringLiteral("江苏省无锡市"));
    hospital.addBindValue(ts);
    hospital.addBindValue(ts);
    if (!hospital.exec()) {
        if (err) *err = QStringLiteral("外院医院写入失败：%1").arg(hospital.lastError().text());
        return false;
    }
    const int extHospitalId = hospital.lastInsertId().toInt();

    // 新增患者（外院独有）
    QSqlQuery newPatient(ext);
    newPatient.prepare(QStringLiteral(
        "INSERT INTO t_patient (patient_uuid, hospital_id, patient_no, name, gender, birth_date,"
        " row_version, sync_status, created_at, updated_at) VALUES (?,?,?,?,?,?,1,0,?,?)"));
    newPatient.addBindValue(extPatientUuid);
    newPatient.addBindValue(extHospitalId);
    newPatient.addBindValue(QStringLiteral("WX-0001"));
    newPatient.addBindValue(QStringLiteral("赵秀兰"));
    newPatient.addBindValue(2);
    newPatient.addBindValue(QStringLiteral("1953-05-20"));
    newPatient.addBindValue(ts);
    newPatient.addBindValue(ts);
    if (!newPatient.exec()) {
        if (err) *err = "演练库患者写入失败：" + newPatient.lastError().text();
        return false;
    }
    const int extPatientId = newPatient.lastInsertId().toInt();

    QSqlQuery newVisit(ext);
    newVisit.prepare(QStringLiteral(
        "INSERT INTO t_visit (visit_uuid, patient_id, hospital_id, visit_seq, visit_type,"
        " visit_date, row_version, sync_status, created_at, updated_at)"
        " VALUES (?,?,?,1,1,?,1,0,?,?)"));
    newVisit.addBindValue(extVisitUuid);
    newVisit.addBindValue(extPatientId);
    newVisit.addBindValue(extHospitalId);
    newVisit.addBindValue(QStringLiteral("2026-12-20"));
    newVisit.addBindValue(ts);
    newVisit.addBindValue(ts);
    if (!newVisit.exec()) {
        if (err) *err = "演练库随访写入失败：" + newVisit.lastError().text();
        return false;
    }

    // 冲突患者：与本地同 UUID，但外院改过（row_version=2，姓名不同）
    QSqlQuery localPatient(ads::DbConnection::instance().database());
    localPatient.exec(QStringLiteral(
        "SELECT patient_uuid FROM t_patient WHERE patient_no='DEMO-P-001' AND name='示例患者甲' AND is_deleted=0 LIMIT 1"));
    if (localPatient.next()) {
        QSqlQuery conflict(ext);
        conflict.prepare(QStringLiteral(
            "INSERT INTO t_patient (patient_uuid, hospital_id, patient_no, name, gender,"
            " birth_date, row_version, sync_status, created_at, updated_at)"
            " VALUES (?,?,?,?,?,?,2,0,?,?)"));
        conflict.addBindValue(localPatient.value(0).toString());
        conflict.addBindValue(extHospitalId);
        conflict.addBindValue(QStringLiteral("WX-9001"));
        conflict.addBindValue(QStringLiteral("示例患者甲（外院修改）"));
        conflict.addBindValue(1);
        conflict.addBindValue(QStringLiteral("1954-03-12"));
        conflict.addBindValue(ts);
        conflict.addBindValue(ts);
        if (!conflict.exec()) {
            if (err) *err = "演练库冲突记录写入失败：" + conflict.lastError().text();
            return false;
        }
    }

    ext.close();
    if (!sample.rename(path)) {
        if (err) *err = "演练库未保存，请选择一个新文件。";
        return false;
    }
    sample.setAutoRemove(false);
    return true;
}

bool RoleDb::mergeFrom(const QString &externalPath, QString *report, QString *err) const
{
    if (!isAdmin()) { if (err) *err = "当前身份无权执行此操作。"; return false; }
    QSqlDatabase db = ads::DbConnection::instance().database();
    QSqlQuery attach(db);
    attach.prepare(QStringLiteral("ATTACH DATABASE ? AS ext"));
    attach.addBindValue(externalPath);
    if (!attach.exec()) {
        if (err) *err = QStringLiteral("挂载外院库失败：%1").arg(attach.lastError().text());
        return false;
    }

    struct ForeignKey {
        QString column;        // 本表外键列
        QString refTable;      // 引用的表
        QString refUuidColumn; // 引用表的 UUID 列
    };
    struct TableSpec {
        QString table;
        QString uuidColumn;
        QVector<ForeignKey> foreignKeys;
    };
    const QVector<TableSpec> specs = {
        {QStringLiteral("t_hospital"), QStringLiteral("hospital_uuid"), {}},
        {QStringLiteral("t_patient"), QStringLiteral("patient_uuid"),
         {{QStringLiteral("hospital_id"), QStringLiteral("t_hospital"), QStringLiteral("hospital_uuid")}}},
        {QStringLiteral("t_visit"), QStringLiteral("visit_uuid"),
         {{QStringLiteral("patient_id"), QStringLiteral("t_patient"), QStringLiteral("patient_uuid")},
          {QStringLiteral("hospital_id"), QStringLiteral("t_hospital"), QStringLiteral("hospital_uuid")}}},
    };

    int inserted = 0;
    int skipped = 0;
    QStringList conflicts;
    QStringList notes;

    for (const TableSpec &spec : specs) {
        // 外院表结构（跳过自增主键）
        QSqlQuery columns(db);
        if (!columns.exec(QStringLiteral("PRAGMA ext.table_info(%1)").arg(spec.table))) {
            notes.append(QStringLiteral("%1：读取外院表结构失败").arg(spec.table));
            continue;
        }
        QStringList insertColumns;
        while (columns.next()) {
            const QString name = columns.value(1).toString();
            const int pk = columns.value(5).toInt();
            if (pk == 1 && name.endsWith(QStringLiteral("_id"))) {
                continue;   // 自增主键由本地生成
            }
            insertColumns.append(name);
        }

        QSqlQuery rows(db);
        if (!rows.exec(QStringLiteral("SELECT * FROM ext.%1").arg(spec.table))) {
            notes.append(QStringLiteral("%1：读取外院数据失败（%2）")
                             .arg(spec.table, rows.lastError().text()));
            continue;
        }
        while (rows.next()) {
            const QSqlRecord record = rows.record();
            const QString uuid = record.value(spec.uuidColumn).toString();

            QSqlQuery local(db);
            local.prepare(QStringLiteral("SELECT row_version, updated_at FROM %1 WHERE %2 = ?")
                              .arg(spec.table, spec.uuidColumn));
            local.addBindValue(uuid);
            const bool exists = local.exec() && local.next();
            if (exists) {
                const int localVersion = local.value(0).toInt();
                const int extVersion = record.value(QStringLiteral("row_version")).toInt();
                if (localVersion == extVersion
                    && local.value(1).toString() == record.value(QStringLiteral("updated_at")).toString()) {
                    ++skipped;
                } else {
                    conflicts.append(QStringLiteral("%1 %2：本地 row_version=%3，外院 row_version=%4")
                                         .arg(spec.table, uuid.left(8))
                                         .arg(localVersion).arg(extVersion));
                }
                continue;
            }

            // 外键重映射：外院自增 ID → 本地自增 ID（按 UUID 对齐）
            QVariantMap values;
            bool fkMissing = false;
            for (const QString &column : insertColumns) {
                values.insert(column, record.value(column));
            }
            for (const ForeignKey &fk : spec.foreignKeys) {
                const QVariant extFk = record.value(fk.column);
                if (extFk.isNull()) {
                    continue;
                }
                QSqlQuery refUuid(db);
                refUuid.prepare(QStringLiteral("SELECT %1 FROM ext.%2 WHERE %3 = ?")
                                    .arg(fk.refUuidColumn, fk.refTable,
                                         fk.column == QStringLiteral("hospital_id")
                                             ? QStringLiteral("hospital_id")
                                             : QStringLiteral("patient_id")));
                refUuid.addBindValue(extFk);
                if (!refUuid.exec() || !refUuid.next()) {
                    fkMissing = true;
                    break;
                }
                QSqlQuery localRef(db);
                localRef.prepare(QStringLiteral("SELECT %1 FROM %2 WHERE %3 = ?")
                                     .arg(fk.column, fk.refTable, fk.refUuidColumn));
                localRef.addBindValue(refUuid.value(0).toString());
                if (!localRef.exec() || !localRef.next()) {
                    fkMissing = true;
                    break;
                }
                values.insert(fk.column, localRef.value(0));
            }
            if (fkMissing) {
                conflicts.append(QStringLiteral("%1 %2：引用的医院/患者在本地不存在，已跳过")
                                     .arg(spec.table, uuid.left(8)));
                continue;
            }

            QStringList placeholders;
            for (int i = 0; i < insertColumns.size(); ++i) {
                placeholders.append(QStringLiteral("?"));
            }
            QSqlQuery insert(db);
            insert.prepare(QStringLiteral("INSERT INTO %1 (%2) VALUES (%3)")
                               .arg(spec.table, insertColumns.join(QStringLiteral(", ")),
                                    placeholders.join(QStringLiteral(", "))));
            for (const QString &column : insertColumns) {
                insert.addBindValue(values.value(column));
            }
            if (!insert.exec()) {
                const QString reason = insert.lastError().text();
                // 唯一键撞车（机构编码 / 院内编号在本地已存在但 UUID 不同）是最常见的合并冲突，
                // 直接抛 SQL 原文没人看得懂，这里翻译成人话并留给人工裁定。
                if (reason.contains(QStringLiteral("UNIQUE"), Qt::CaseInsensitive)) {
                    conflicts.append(QStringLiteral(
                        "%1 %2：与本地已有记录的唯一键重复（机构编码或院内编号相同但 UUID 不同），"
                        "需人工裁定归属，未写入").arg(spec.table, uuid.left(8)));
                } else {
                    conflicts.append(QStringLiteral("%1 %2：写入失败（%3）")
                                         .arg(spec.table, uuid.left(8), reason));
                }
                continue;
            }
            ++inserted;
        }
    }

    QSqlQuery detach(db);
    detach.exec(QStringLiteral("DETACH DATABASE ext"));

    QStringList lines;
    lines.append(QStringLiteral("外院库：%1").arg(externalPath));
    lines.append(QStringLiteral("新增记录：%1 条；完全一致跳过：%2 条；冲突待处理：%3 条")
                     .arg(inserted).arg(skipped).arg(conflicts.size()));
    if (!conflicts.isEmpty()) {
        lines.append(QStringLiteral("—— 冲突清单（不自动覆盖）——"));
        lines.append(conflicts);
    }
    if (!notes.isEmpty()) {
        lines.append(QStringLiteral("—— 备注 ——"));
        lines.append(notes);
    }
    if (report) *report = lines.join(QLatin1Char('\n'));

    writeAudit("admin", m_user.account, m_user.hospitalCode,
               QStringLiteral("merge"), QStringLiteral("database"), externalPath,
               QStringLiteral("新增 %1，跳过 %2，冲突 %3").arg(inserted).arg(skipped).arg(conflicts.size()));
    return true;
}
