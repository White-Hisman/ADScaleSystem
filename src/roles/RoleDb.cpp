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

// 极简 CSV 行解析：支持双引号包裹与 "" 转义（fields.csv 的 options 列含 JSON）。
QStringList parseCsvLine(const QString &line)
{
    QStringList cells;
    QString cell;
    bool inQuotes = false;
    for (int i = 0; i < line.size(); ++i) {
        const QChar ch = line.at(i);
        if (inQuotes) {
            if (ch == QLatin1Char('"')) {
                if (i + 1 < line.size() && line.at(i + 1) == QLatin1Char('"')) {
                    cell.append(QLatin1Char('"'));
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                cell.append(ch);
            }
        } else if (ch == QLatin1Char('"')) {
            inQuotes = true;
        } else if (ch == QLatin1Char(',')) {
            cells.append(cell);
            cell.clear();
        } else {
            cell.append(ch);
        }
    }
    cells.append(cell);
    return cells;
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

QString respondentCode(const QString &display)
{
    if (display.contains(QStringLiteral("家属"))) {
        return QStringLiteral("informant");
    }
    if (display.contains(QStringLiteral("医生"))) {
        return QStringLiteral("clinician");
    }
    return QStringLiteral("patient");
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
    loadDictionary();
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

void RoleDb::loadDictionary()
{
    m_fields.clear();
    m_scaleTitles.clear();
    m_scaleOrder.clear();

    QFile file(QStringLiteral(":/dict/fields.csv"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "[dict] 无法读取 :/dict/fields.csv";
        return;
    }
    const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
    file.close();
    if (lines.isEmpty()) {
        return;
    }

    const QStringList header = parseCsvLine(lines.first().trimmed());
    const int idxScale = header.indexOf(QStringLiteral("scale_code"));
    const int idxTitle = header.indexOf(QStringLiteral("title"));
    const int idxField = header.indexOf(QStringLiteral("field_code"));
    const int idxLabel = header.indexOf(QStringLiteral("label"));
    const int idxCore = header.indexOf(QStringLiteral("core"));
    const int idxPurpose = header.indexOf(QStringLiteral("purpose"));
    const int idxType = header.indexOf(QStringLiteral("value_type"));
    const int idxOptions = header.indexOf(QStringLiteral("options"));

    for (int i = 1; i < lines.size(); ++i) {
        const QString line = lines.at(i).trimmed();
        if (line.isEmpty()) {
            continue;
        }
        const QStringList cells = parseCsvLine(line);
        if (cells.size() <= idxOptions) {
            continue;
        }
        const QString scaleCode = cells.at(idxScale);
        if (!m_scaleTitles.contains(scaleCode)) {
            m_scaleTitles.insert(scaleCode, cells.at(idxTitle));
            m_scaleOrder.append(scaleCode);
        }
        // 表单只渲染有选项的作答题（choice），其余类型（text/number/计时）本表单不展示。
        if (cells.at(idxType) != QStringLiteral("choice")
            || cells.at(idxPurpose) != QStringLiteral("response")) {
            continue;
        }
        const QJsonArray options = QJsonDocument::fromJson(cells.at(idxOptions).toUtf8()).array();
        if (options.isEmpty()) {
            continue;
        }

        DictField field;
        field.scaleCode = scaleCode;
        field.fieldCode = cells.at(idxField);
        field.label = cells.at(idxLabel);
        field.purpose = cells.at(idxPurpose);
        field.valueType = cells.at(idxType);
        field.core = cells.at(idxCore).toInt();
        for (const QJsonValue &option : options) {
            const QJsonArray triple = option.toArray();
            if (triple.size() < 2) {
                continue;
            }
            DictOption dictOption;
            dictOption.code = triple.at(0).toString();
            dictOption.label = triple.at(1).toString();
            if (triple.size() >= 3 && !triple.at(2).isNull()) {
                dictOption.missing = triple.at(2).toString();
            }
            field.options.append(dictOption);
        }
        m_fields.append(field);
    }
    qInfo() << "[dict] 量表" << m_scaleOrder.size() << "个，可渲染选择题字段" << m_fields.size();
}

QString RoleDb::scaleTitle(const QString &scaleCode) const
{
    return m_scaleTitles.value(scaleCode, scaleCode);
}

QVector<ads::PatientRecord> RoleDb::patients() const
{
    ads::SqlPatientService service;
    return service.listPatients();
}

QString RoleDb::latestVisitUuid(const QString &patientUuid) const
{
    const int patientId = ads::SqlPatientService::patientIdForUuid(patientUuid);
    if (patientId <= 0) {
        return QString();
    }
    ads::VisitDao visitDao;
    QString err;
    const QVariantMap latest = visitDao.latestByPatient(patientId, &err);
    return latest.value(QStringLiteral("visit_uuid")).toString();
}

QVector<RoleDb::DictField> RoleDb::scaleFields(const QString &scaleCode) const
{
    QVector<DictField> fields;
    for (const DictField &field : m_fields) {
        if (field.scaleCode == scaleCode) {
            fields.append(field);
        }
    }
    return fields;
}

// ---------------------------------------------------------------------------
// 医院 / 账号 / 审计
// ---------------------------------------------------------------------------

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
        return false;
    }
    if (query.value(5).toInt() != 1) {
        if (err) *err = QStringLiteral("该账号已停用，请联系医院管理员。");
        return false;
    }
    const QByteArray salt = QByteArray::fromHex(query.value(2).toString().toLatin1());
    const QString expected = query.value(3).toString();
    const QString actual = QString::fromLatin1(
        pbkdf2(password, salt, query.value(4).toInt()).toHex());
    if (actual != expected) {
        if (err) *err = QStringLiteral("密码不正确。");
        return false;
    }
    if (out) {
        out->hospitalCode = hospitalCode;
        out->hospitalName = query.value(6).toString();
        out->account = account;
        out->displayName = query.value(0).toString();
        out->role = query.value(1).toString();
    }
    return true;
}

QVector<RoleDb::HospitalRow> RoleDb::hospitalRows() const
{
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

void RoleDb::writeAudit(const QString &actorType, const QString &actorId,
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
    }
}

QVector<RoleDb::AuditRow> RoleDb::auditRows(int limit) const
{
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
            row.action = query.value(2).toString();
            row.target = query.value(3).toString();
            row.detail = query.value(4).toString();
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
    if (!query.exec(QStringLiteral(
            "SELECT f.code, f.hospital_code, f.patient_uuid, COALESCE(p.name,''),"
            "       COALESCE(p.gender,0), COALESCE(p.birth_date,''), f.visit_uuid,"
            "       COALESCE(v.visit_seq,1), COALESCE(v.visit_date,''), f.scale_code,"
            "       f.respondent_hint, f.status,"
            "       COALESCE(f.created_by,''), COALESCE(f.created_at,''), COALESCE(f.expires_at,'') "
            "FROM t_fill_code f "
            "LEFT JOIN t_patient p ON p.patient_uuid = f.patient_uuid "
            "LEFT JOIN t_visit v   ON v.visit_uuid   = f.visit_uuid "
            "ORDER BY f.patient_uuid, f.code"))) {
        return result;
    }

    ads::SqlAssessmentService service;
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

        const ads::AssessmentSession session = service.loadSession(fc.hospitalCode, responseIdFor(fc));
        fc.sessionState = session.responseId.isEmpty() ? QString() : session.state;
        result.append(fc);
    }
    return result;
}

QVector<RoleDb::FillCode> RoleDb::tasksForPatient(const QString &patientUuid) const
{
    QVector<FillCode> result;
    for (const FillCode &fc : fillCodes()) {
        if (fc.patientUuid == patientUuid && fc.status == QStringLiteral("active")) {
            result.append(fc);
        }
    }
    return result;
}

bool RoleDb::revokeFillCode(const QString &code, QString *err) const
{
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
    PatientInfo info;
    QSqlQuery query(ads::DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "SELECT p.patient_uuid, p.name, COALESCE(p.id_card,''), COALESCE(p.gender,0),"
        "       COALESCE(p.birth_date,''), COALESCE(p.patient_no,''), COALESCE(p.phone1,''),"
        "       COALESCE(p.address,''), COALESCE(h.hospital_code,''), COALESCE(h.hospital_name,''),"
        "       (SELECT MAX(v.visit_date) FROM t_visit v WHERE v.patient_id = p.patient_id)"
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
    info.status = QStringLiteral("在访");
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
    if (out) {
        *out = patientInfo(query.value(0).toString());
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
    if (!query.exec(QStringLiteral(
            "SELECT v.visit_uuid, p.patient_uuid, COALESCE(p.name,''), COALESCE(v.visit_seq,1),"
            "       COALESCE(v.visit_type,1), COALESCE(v.visit_date,''),"
            "       COALESCE(v.researcher_name,''), COALESCE(v.status,1) "
            "FROM t_visit v JOIN t_patient p ON p.patient_id = v.patient_id "
            "WHERE p.is_deleted = 0 ORDER BY p.patient_id, v.visit_date DESC"))) {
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

bool RoleDb::backupDatabase(const QString &targetPath, QString *err) const
{
    QFile::remove(targetPath);
    if (!QFile::copy(m_dbPath, targetPath)) {
        if (err) *err = QStringLiteral("备份失败：无法写入 %1").arg(targetPath);
        return false;
    }
    return true;
}

QVector<QPair<QString, int>> RoleDb::respondentStats() const
{
    QVector<QPair<QString, int>> rows;
    QSqlQuery query(ads::DbConnection::instance().database());
    if (query.exec(QStringLiteral(
            "SELECT respondent_type, COUNT(*) FROM t_response_party GROUP BY respondent_type"
            " ORDER BY COUNT(*) DESC"))) {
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

ads::AssessmentSession RoleDb::makeSession(const FillCode &fc) const
{
    ads::AssessmentSession session;
    session.hospitalId = fc.hospitalCode;
    session.responseId = responseIdFor(fc);
    session.patientId = fc.patientUuid;
    session.scaleCode = fc.scaleCode;
    session.assessmentDate = QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"));
    session.scaleVersion = QStringLiteral("fields.csv");
    session.submitterId = fc.code;   // 患者/家属以填写码作为操作者标识
    session.createdAtMs = QDateTime::currentMSecsSinceEpoch();
    session.updatedAtMs = session.createdAtMs;
    return session;
}

QVector<ads::AssessmentResultRow> RoleDb::buildRows(const FillCode &fc,
                                                    const QHash<QString, QString> &answers) const
{
    QVector<ads::AssessmentResultRow> rows;
    const QVector<DictField> fields = scaleFields(fc.scaleCode);
    for (const DictField &field : fields) {
        const QString code = answers.value(field.fieldCode);
        if (code.isEmpty()) {
            continue;   // 未采集不生成明细行
        }
        ads::AssessmentResultRow row;
        row.hospitalId = fc.hospitalCode;
        row.responseId = responseIdFor(fc);
        row.fieldCode = field.fieldCode;
        row.occurrenceKey = QStringLiteral("default");
        row.purpose = field.purpose;
        row.valueType = field.valueType;

        QString missing;
        for (const DictOption &option : field.options) {
            if (option.code == code) {
                missing = option.missing;
                break;
            }
        }
        if (missing.isEmpty()) {
            row.answerState = QStringLiteral("answered");
            row.valueJson = QStringLiteral("\"%1\"").arg(code);   // choice 的值是 JSON 字符串
        } else {
            row.answerState = missing;      // 如 na：非 answered，值留空，用 option_code 表达
            row.valueJson.clear();
            row.optionCode = code;
        }
        rows.append(row);
    }
    return rows;
}

QHash<QString, QString> RoleDb::draftAnswers(const FillCode &fc) const
{
    QHash<QString, QString> answers;
    ads::SqlAssessmentService service;
    const QVector<ads::AssessmentResultRow> rows =
        service.loadDraftResults(fc.hospitalCode, responseIdFor(fc));
    for (const ads::AssessmentResultRow &row : rows) {
        if (!row.optionCode.isEmpty()) {
            answers.insert(row.fieldCode, row.optionCode);
            continue;
        }
        if (row.answerState != QStringLiteral("answered") || row.valueJson.isEmpty()) {
            continue;
        }
        // choice 的值落库为 JSON 字符串（如 "1"），QJsonDocument 只接受对象/数组，
        // 因此包一层数组再取第一个元素。
        const QJsonArray wrapped =
            QJsonDocument::fromJson((QStringLiteral("[") + row.valueJson + QStringLiteral("]")).toUtf8()).array();
        const QString code = wrapped.isEmpty() ? QString() : wrapped.first().toString();
        if (!code.isEmpty()) {
            answers.insert(row.fieldCode, code);
        }
    }
    return answers;
}

bool RoleDb::writeResponseParty(const FillCode &fc, const QString &respondentType,
                                const QString &operatorType, const QString &operatorId,
                                QString *err) const
{
    QSqlQuery query(ads::DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "INSERT OR REPLACE INTO t_response_party"
        " (hospital_id, response_id, respondent_type, respondent_relation, operator_type,"
        "  operator_id, fill_code, recorded_at) VALUES (?,?,?,?,?,?,?,?)"));
    query.addBindValue(fc.hospitalCode);
    query.addBindValue(responseIdFor(fc));
    query.addBindValue(respondentCode(respondentType));
    query.addBindValue(respondentType.contains(QStringLiteral("家属"))
                           ? QStringLiteral("子女")
                           : QString());
    query.addBindValue(operatorType);
    query.addBindValue(operatorId.isEmpty() ? fc.code : operatorId);
    query.addBindValue(fc.code);
    query.addBindValue(nowTs());
    if (!query.exec()) {
        if (err) *err = QStringLiteral("记录答案提供者失败：%1").arg(query.lastError().text());
        return false;
    }
    return true;
}

bool RoleDb::saveDraft(const FillCode &fc, const QString &respondentType,
                       const QString &operatorId, const QHash<QString, QString> &answers,
                       QString *err) const
{
    ads::SqlAssessmentService service;
    ads::AssessmentSession session = makeSession(fc);
    session.state = QStringLiteral("draft");
    session.submitterId = operatorId.isEmpty() ? fc.code : operatorId;
    const QVector<ads::AssessmentResultRow> rows = buildRows(fc, answers);

    QString reason;
    if (!service.saveDraft(session, rows, &reason)) {
        if (err) *err = reason;
        return false;
    }
    writeResponseParty(fc, respondentType, respondentCode(respondentType), operatorId, err);
    writeAudit(respondentCode(respondentType), operatorId.isEmpty() ? fc.code : operatorId,
               fc.hospitalCode, QStringLiteral("save_draft"), QStringLiteral("response"),
               responseIdFor(fc),
               QStringLiteral("草稿 %1 项，量表 %2").arg(rows.size()).arg(fc.scaleCode));
    return true;
}

bool RoleDb::submit(const FillCode &fc, const QString &respondentType,
                    const QString &operatorId, const QHash<QString, QString> &answers,
                    QString *err) const
{
    ads::SqlAssessmentService service;
    ads::AssessmentSession session = makeSession(fc);
    session.state = QStringLiteral("submitted");
    session.submitterId = operatorId.isEmpty() ? fc.code : operatorId;
    const QVector<ads::AssessmentResultRow> rows = buildRows(fc, answers);
    if (rows.isEmpty()) {
        if (err) *err = QStringLiteral("还没有选择任何题目，无法提交。");
        return false;
    }

    QString reason;
    const ads::AssessmentResponse existing =
        service.getResponse(fc.hospitalCode, responseIdFor(fc));
    ads::AssessmentStatus status;
    if (existing.responseId.isEmpty()) {
        status = service.submitResponse(session, rows, 1, &reason);
    } else {
        session.revision = existing.revision;
        status = service.correctResponse(session, rows, existing.revision, &reason);
    }
    if (status != ads::AssessmentStatus::Ok) {
        if (err) *err = QStringLiteral("提交失败（状态 %1）：%2")
                            .arg(static_cast<int>(status)).arg(reason);
        return false;
    }

    writeResponseParty(fc, respondentType, respondentCode(respondentType), operatorId, err);

    QSqlQuery mark(ads::DbConnection::instance().database());
    mark.prepare(QStringLiteral("UPDATE t_fill_code SET used_count = used_count + 1 WHERE code = ?"));
    mark.addBindValue(fc.code);
    mark.exec();

    writeAudit(respondentCode(respondentType), operatorId.isEmpty() ? fc.code : operatorId,
               fc.hospitalCode, QStringLiteral("submit"), QStringLiteral("response"),
               responseIdFor(fc),
               QStringLiteral("答案提供者 %1，%2 项，量表 %3")
                   .arg(respondentType).arg(rows.size()).arg(fc.scaleCode));
    return true;
}

// ---------------------------------------------------------------------------
// 答卷明细（医生查看）
// ---------------------------------------------------------------------------

QString RoleDb::optionLabel(const QString &scaleCode, const QString &fieldCode,
                            const QString &optionCode) const
{
    for (const DictField &field : m_fields) {
        if (field.scaleCode != scaleCode || field.fieldCode != fieldCode) {
            continue;
        }
        for (const DictOption &option : field.options) {
            if (option.code == optionCode) {
                return option.label;
            }
        }
        break;
    }
    return optionCode;
}

bool RoleDb::responseDetail(const FillCode &fc, ResponseDetail *out, QString *err) const
{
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

    QHash<QString, QString> answerCodes;
    QHash<QString, QString> answerStates;
    for (const ads::AssessmentResultRow &row : rows) {
        QString code = row.optionCode;
        if (code.isEmpty() && row.answerState == QStringLiteral("answered")
            && !row.valueJson.isEmpty()) {
            const QJsonArray wrapped = QJsonDocument::fromJson(
                (QStringLiteral("[") + row.valueJson + QStringLiteral("]")).toUtf8()).array();
            code = wrapped.isEmpty() ? QString() : wrapped.first().toString();
        }
        if (!code.isEmpty()) {
            answerCodes.insert(row.fieldCode, code);
        }
        answerStates.insert(row.fieldCode, row.answerState);
    }

    // 按字典顺序逐题展示，未作答的也列出来（标注"未作答"）。
    const QVector<DictField> fields = scaleFields(fc.scaleCode);
    detail.total = fields.size();
    for (const DictField &field : fields) {
        AnswerItem item;
        item.fieldCode = field.fieldCode;
        item.label = field.label;
        const QString code = answerCodes.value(field.fieldCode);
        if (code.isEmpty()) {
            item.answerText = QStringLiteral("未作答");
            item.answerState = QStringLiteral("blank");
        } else {
            item.answerText = optionLabel(fc.scaleCode, field.fieldCode, code);
            item.answerState = answerStates.value(field.fieldCode, QStringLiteral("answered"));
            ++detail.answered;
        }
        detail.items.append(item);
    }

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
    QFile::remove(path);
    const QString connectionName = QStringLiteral("ext_sample");
    QSqlDatabase ext = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
    ext.setDatabaseName(path);
    if (!ext.open()) {
        if (err) *err = QStringLiteral("创建外院样例库失败：%1").arg(ext.lastError().text());
        QSqlDatabase::removeDatabase(connectionName);
        return false;
    }

    QFile schemaFile(QStringLiteral(":/db/schema.sql"));
    if (!schemaFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (err) *err = QStringLiteral("读取建库脚本失败。");
        ext.close();
        QSqlDatabase::removeDatabase(connectionName);
        return false;
    }
    const QString script = QString::fromUtf8(schemaFile.readAll());
    schemaFile.close();
    for (const QString &statement : splitStatements(script)) {
        QSqlQuery query(ext);
        if (!query.exec(statement)) {
            if (err) *err = QStringLiteral("外院库建表失败：%1").arg(query.lastError().text());
            ext.close();
            QSqlDatabase::removeDatabase(connectionName);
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
        ext.close();
        QSqlDatabase::removeDatabase(connectionName);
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
    newPatient.exec();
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
    newVisit.exec();

    // 冲突患者：与本地同 UUID，但外院改过（row_version=2，姓名不同）
    QSqlQuery localPatient(ads::DbConnection::instance().database());
    localPatient.exec(QStringLiteral(
        "SELECT patient_uuid FROM t_patient WHERE name = '张建国' LIMIT 1"));
    if (localPatient.next()) {
        QSqlQuery conflict(ext);
        conflict.prepare(QStringLiteral(
            "INSERT INTO t_patient (patient_uuid, hospital_id, patient_no, name, gender,"
            " birth_date, row_version, sync_status, created_at, updated_at)"
            " VALUES (?,?,?,?,?,?,2,0,?,?)"));
        conflict.addBindValue(localPatient.value(0).toString());
        conflict.addBindValue(extHospitalId);
        conflict.addBindValue(QStringLiteral("WX-9001"));
        conflict.addBindValue(QStringLiteral("张建国（外院修改）"));
        conflict.addBindValue(1);
        conflict.addBindValue(QStringLiteral("1954-03-12"));
        conflict.addBindValue(ts);
        conflict.addBindValue(ts);
        conflict.exec();
    }

    ext.close();
    QSqlDatabase::removeDatabase(connectionName);
    return true;
}

bool RoleDb::mergeFrom(const QString &externalPath, QString *report, QString *err) const
{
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

    writeAudit(QStringLiteral("doctor"), QStringLiteral("merge"), QString(),
               QStringLiteral("merge"), QStringLiteral("database"), externalPath,
               QStringLiteral("新增 %1，跳过 %2，冲突 %3").arg(inserted).arg(skipped).arg(conflicts.size()));
    return true;
}
