#include "DemoSeedData.h"
#include "data/DbConnection.h"

#include <QDate>
#include <QHash>
#include <QSqlQuery>
#include <QStringList>

namespace {

// 演示专用号段（990101 非真实行政区划），仅用于通过 GB 11643-1999 校验位规则，
// 不包含任何真实个人身份信息。
QString makeDemoIdCard(const QString &first17)
{
    static const int weights[] = {7, 9, 10, 5, 8, 4, 2, 1, 6, 3, 7, 9, 10, 5, 8, 4, 2};
    static const char checkCodes[] = "10X98765432";
    int sum = 0;
    for (int i = 0; i < 17 && i < first17.size(); ++i) {
        sum += first17.at(i).digitValue() * weights[i];
    }
    return first17 + QLatin1Char(checkCodes[sum % 11]);
}

bool hospitalExists(const QString &code)
{
    QSqlQuery query(ads::DbConnection::instance().database());
    query.prepare(QStringLiteral("SELECT 1 FROM t_hospital WHERE hospital_code = ?"));
    query.addBindValue(code);
    return query.exec() && query.next();
}

bool userExists(const QString &hospitalCode, const QString &account)
{
    QSqlQuery query(ads::DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "SELECT 1 FROM t_user WHERE hospital_code = ? AND account = ?"));
    query.addBindValue(hospitalCode);
    query.addBindValue(account);
    return query.exec() && query.next();
}

// 按院内编号找患者 UUID（C 的 addPatient 会自己生成 UUID，因此写后要查回）。
QString patientUuidByNo(const QString &patientNo)
{
    QSqlQuery query(ads::DbConnection::instance().database());
    query.prepare(QStringLiteral("SELECT patient_uuid FROM t_patient WHERE patient_no = ? LIMIT 1"));
    query.addBindValue(patientNo);
    return (query.exec() && query.next()) ? query.value(0).toString() : QString();
}

QString visitUuidBySeq(const QString &patientUuid, int seq)
{
    QSqlQuery query(ads::DbConnection::instance().database());
    query.prepare(QStringLiteral(
        "SELECT v.visit_uuid FROM t_visit v JOIN t_patient p ON p.patient_id = v.patient_id"
        " WHERE p.patient_uuid = ? AND v.visit_seq = ? LIMIT 1"));
    query.addBindValue(patientUuid);
    query.addBindValue(seq);
    return (query.exec() && query.next()) ? query.value(0).toString() : QString();
}

QHash<QString, QString> makeAnswers(const RoleDb &db, const QString &scaleCode)
{
    QHash<QString, QString> answers;
    const auto fields = db.dictionary().fieldsOf(scaleCode);
    for (int i = 0; i < fields.size(); ++i) {
        const auto &field = fields.at(i);
        if (field.purpose != "response" || field.valueType != "choice") continue;
        QStringList valid;
        for (const auto &option : field.options) {
            if (!option.isMissing() && !option.code.isEmpty()) {
                valid.append(option.code);
            }
        }
        if (valid.isEmpty()) {
            for (const auto &option : field.options) {
                if (!option.code.isEmpty()) {
                    valid.append(option.code);
                }
            }
        }
        if (!valid.isEmpty()) {
            answers.insert(field.fieldCode, valid.at(i % valid.size()));
        }
    }
    return answers;
}

struct DemoPatientSpec {
    QString hospitalCode;
    QString patientNo;
    QString name;
    QString gender;
    QString birthDate;
    QString idCard;
    QString phone;
    QString address;
    QString doctorAccount;
    QString doctorName;
    struct TaskSpec {
        QString scaleCode;
        QString respondentHint;
        QString respondentDisplay;
        bool submit;
    };
    QVector<TaskSpec> tasks;
};

} // namespace

bool DemoSeedData::isLoaded(const RoleDb &db)
{
    Q_UNUSED(db);
    return hospitalExists(QStringLiteral("DEMO-HOSP-2"));
}

bool DemoSeedData::load(const RoleDb &db, Result *out, QString *err)
{
    Result result;
    auto fail = [err](const QString &message) {
        if (err) *err = message;
        return false;
    };

    if (isLoaded(db)) {
        result.alreadyLoaded = true;
        if (out) *out = result;
        return true;
    }

    // 1) 医院：复用引导医院作为本院，另建两家示例医院。
    QString ignored;
    if (!db.updateHospital(QStringLiteral("HOSP-BOOTSTRAP"),
                           QStringLiteral("示例总医院（本院）"),
                           QStringLiteral("示例地址 1 号"),
                           QStringLiteral("示例联系人"),
                           QStringLiteral("13800000000"), &ignored)) {
        return fail(QStringLiteral("重命名引导医院失败：%1").arg(ignored));
    }
    const QVector<QPair<QString, QString>> hospitals{
        {QStringLiteral("DEMO-HOSP-2"), QStringLiteral("示例老年病医院")},
        {QStringLiteral("DEMO-HOSP-3"), QStringLiteral("示例记忆门诊中心")},
    };
    for (const auto &h : hospitals) {
        if (hospitalExists(h.first)) {
            continue;
        }
        if (!db.addHospital(h.first, h.second,
                            QStringLiteral("示例地址（%1）").arg(h.first), &ignored)) {
            return fail(QStringLiteral("创建示例医院失败：%1").arg(ignored));
        }
        ++result.hospitals;
    }

    // 2) 医生与管理员账号（密码统一为演示口令，仅用于本地演示）。
    struct UserSpec {
        QString hospitalCode;
        QString account;
        QString displayName;
        QString password;
        QString role;
    };
    const QVector<UserSpec> users{
        {QStringLiteral("HOSP-BOOTSTRAP"), QStringLiteral("demo_d1"),
         QStringLiteral("示例医生甲"), QStringLiteral("demo123"), QStringLiteral("doctor")},
        {QStringLiteral("DEMO-HOSP-2"), QStringLiteral("demo_d2"),
         QStringLiteral("示例医生乙"), QStringLiteral("demo123"), QStringLiteral("doctor")},
        {QStringLiteral("DEMO-HOSP-3"), QStringLiteral("demo_d3"),
         QStringLiteral("示例医生丙"), QStringLiteral("demo123"), QStringLiteral("doctor")},
        {QStringLiteral("DEMO-HOSP-2"), QStringLiteral("demo_a"),
         QStringLiteral("示例管理员"), QStringLiteral("admin123"), QStringLiteral("admin")},
    };
    for (const UserSpec &u : users) {
        if (userExists(u.hospitalCode, u.account)) {
            continue;
        }
        if (!db.createUser(u.hospitalCode, u.account, u.displayName,
                           u.password, u.role, &ignored)) {
            return fail(QStringLiteral("创建示例账号 %1 失败：%2").arg(u.account, ignored));
        }
        ++result.users;
    }

    // 3) 患者、随访、待填任务与答卷（全部走真实业务入口）。
    const QDate baseDate = QDate::currentDate().addDays(-10);
    const QVector<DemoPatientSpec> patients{
        {QStringLiteral("HOSP-BOOTSTRAP"), QStringLiteral("DEMO-P-001"),
         QStringLiteral("示例患者甲"), QStringLiteral("男"), QStringLiteral("1980-01-01"),
         makeDemoIdCard(QStringLiteral("99010119800101001")), QStringLiteral("13800000001"),
         QStringLiteral("示例地址（虚构）1 号"), QStringLiteral("demo_d1"),
         QStringLiteral("示例医生甲"),
         {
             {QStringLiteral("gds15"), QStringLiteral("self"),
              QStringLiteral("患者本人"), true},
             {QStringLiteral("faq"), QStringLiteral("family"),
              QStringLiteral("家属知情者"), true},
         }},
        {QStringLiteral("DEMO-HOSP-2"), QStringLiteral("DEMO-P-002"),
         QStringLiteral("示例患者乙"), QStringLiteral("女"), QStringLiteral("1982-05-06"),
         makeDemoIdCard(QStringLiteral("99010119820506002")), QStringLiteral("13800000002"),
         QStringLiteral("示例地址（虚构）2 号"), QStringLiteral("demo_d2"),
         QStringLiteral("示例医生乙"),
         {
             {QStringLiteral("scd_q9"), QStringLiteral("self"),
              QStringLiteral("患者本人"), true},
             {QStringLiteral("ecog"), QStringLiteral("family"),
              QStringLiteral("家属知情者"), true},
         }},
        {QStringLiteral("DEMO-HOSP-3"), QStringLiteral("DEMO-P-003"),
         QStringLiteral("示例患者丙"), QStringLiteral("男"), QStringLiteral("1975-11-12"),
         makeDemoIdCard(QStringLiteral("99010119751112003")), QStringLiteral("13800000003"),
         QStringLiteral("示例地址（虚构）3 号"), QStringLiteral("demo_d3"),
         QStringLiteral("示例医生丙"),
         {
             {QStringLiteral("gds15"), QStringLiteral("clinician"),
              QStringLiteral("医生"), true},
             {QStringLiteral("faq"), QStringLiteral("self"),
              QStringLiteral("患者本人"), false}, // 保留一份「待填写」用于演示
         }},
    };

    for (const DemoPatientSpec &spec : patients) {
        QString patientUuid = patientUuidByNo(spec.patientNo);
        if (patientUuid.isEmpty()) {
            ads::PatientRecord record;
            record.hospitalId = spec.hospitalCode;
            record.localCode = spec.patientNo;
            record.name = spec.name;
            record.gender = spec.gender;
            record.birth = QDate::fromString(spec.birthDate, QStringLiteral("yyyy-MM-dd"));
            record.idCard = spec.idCard;
            record.phone = spec.phone;
            record.address = spec.address;
            record.note = QStringLiteral("脱敏演示数据（虚构）");
            if (!db.addPatient(record, &ignored)) {
                return fail(QStringLiteral("新建示例患者 %1 失败：%2").arg(spec.name, ignored));
            }
            patientUuid = patientUuidByNo(spec.patientNo);
            if (patientUuid.isEmpty()) {
                return fail(QStringLiteral("找不到刚新建的示例患者 %1。").arg(spec.name));
            }
            ++result.patients;
        }

        QString visitUuid = visitUuidBySeq(patientUuid, 1);
        if (visitUuid.isEmpty()) {
            if (!db.addVisit(patientUuid, baseDate, 1, spec.doctorName, &ignored)) {
                return fail(QStringLiteral("新建示例随访失败：%1").arg(ignored));
            }
            visitUuid = visitUuidBySeq(patientUuid, 1);
            if (visitUuid.isEmpty()) {
                return fail(QStringLiteral("找不到刚新建的示例随访。"));
            }
            ++result.visits;
        }

        for (const DemoPatientSpec::TaskSpec &taskSpec : spec.tasks) {
            // 按 (患者, 随访, 量表, 填写人) 复用已有任务，保证重复执行幂等。
            RoleDb::FillCode task;
            for (const RoleDb::FillCode &candidate : db.fillCodes()) {
                if (candidate.patientUuid == patientUuid
                    && candidate.visitUuid == visitUuid
                    && candidate.scaleCode == taskSpec.scaleCode
                    && candidate.respondentHint == taskSpec.respondentHint) {
                    task = candidate;
                    break;
                }
            }
            if (task.code.isEmpty()) {
                if (!db.createFillCode(spec.hospitalCode, patientUuid, visitUuid,
                                       taskSpec.scaleCode, taskSpec.respondentHint,
                                       QStringLiteral("admin"), &task.code, &ignored)) {
                    return fail(QStringLiteral("创建示例待填任务失败：%1").arg(ignored));
                }
                ++result.tasks;
                // createFillCode 只返回编码，再查一次拿完整任务信息。
                for (const RoleDb::FillCode &candidate : db.fillCodes()) {
                    if (candidate.code == task.code) {
                        task = candidate;
                        break;
                    }
                }
            }
            if (!taskSpec.submit) {
                continue;
            }
            const QString responseId = RoleDb::responseIdFor(task);
            QSqlQuery exists(ads::DbConnection::instance().database());
            exists.prepare(QStringLiteral(
                "SELECT 1 FROM scale_response WHERE hospital_id = ? AND response_id = ?"));
            exists.addBindValue(spec.hospitalCode);
            exists.addBindValue(responseId);
            if (exists.exec() && exists.next()) {
                continue;
            }
            const QHash<QString, QString> answers = makeAnswers(db, taskSpec.scaleCode);
            ScaleAnswerSheet sheet(db.dictionary().fieldsOf(task.scaleCode));
            for (auto it = answers.cbegin(); it != answers.cend(); ++it) {
                FieldAnswer value;
                value.collected = true;
                value.fieldCode = it.key();
                value.value = it.value();
                sheet.setAnswerAt(sheet.indexOf(it.key()), value);
            }
            const QString party = taskSpec.respondentHint == "family" ? "informant"
                                : taskSpec.respondentHint == "clinician" ? "clinician" : "patient";
            if (!db.saveTask(task, sheet, party, party == "informant" ? "子女" : "", true, &ignored)) {
                return fail(QStringLiteral("提交示例答卷 %1 失败：%2").arg(responseId, ignored));
            }
            ++result.responses;
        }
    }

    db.writeAudit(QStringLiteral("admin"), QStringLiteral("admin"),
                  QStringLiteral("HOSP-BOOTSTRAP"), QStringLiteral("demo_seed"),
                  QStringLiteral("data"), QStringLiteral("demo"),
                  QStringLiteral("载入脱敏演示数据：%1 家医院、%2 个账号、%3 位患者、%4 份答卷")
                      .arg(result.hospitals + 1).arg(result.users)
                      .arg(result.patients).arg(result.responses));
    if (out) *out = result;
    return true;
}

QString DemoSeedData::summaryText(const Result &result)
{
    if (result.alreadyLoaded) {
        return QStringLiteral("脱敏演示数据已经载入过，无需重复操作。");
    }
    return QStringLiteral(
        "已载入脱敏演示数据（全部为虚构示例，不含真实隐私）：\n"
        "· 新增医院 %1 家（示例总医院由引导医院改名，另新增 2 家）\n"
        "· 新增账号 %2 个，新增患者 %3 位、随访 %4 次\n"
        "· 新增待填任务 %5 个、已提交答卷 %6 份（另留 1 份「待填写」）\n\n"
        "演示账号：\n"
        "· 管理员：admin / admin123（示例总医院）\n"
        "· 管理员：demo_a / admin123（示例老年病医院）\n"
        "· 医生：demo_d1、demo_d2、demo_d3 / demo123\n"
        "· 患者凭身份证号进入：示例患者甲 99010119800101001%7，"
        "示例患者乙 99010119820506002%8，示例患者丙 99010119751112003%9\n\n"
        "可在「数据交换」页运行 v1.0.0 验收确认数据合规。")
        .arg(result.hospitals).arg(result.users).arg(result.patients)
        .arg(result.visits).arg(result.tasks).arg(result.responses)
        .arg(makeDemoIdCard(QStringLiteral("99010119800101001")).right(1),
             makeDemoIdCard(QStringLiteral("99010119820506002")).right(1),
             makeDemoIdCard(QStringLiteral("99010119751112003")).right(1));
}
