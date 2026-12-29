// 服务层自测执行器（C，第六阶段 C-02 / C-03 整改交付物）。
//
// 作用：在临时目录真实建库，验证"界面 → IPatientService / IAssessmentService →
// SQLite"的完整通路，逐条断言：
//   C-02：患者建档/编辑/删除/查询经服务落地 t_patient；对外 hospitalId 为医院编码；
//         患者标识为脱敏 UUID，统一库 patient_id 不写自增整数；服务层拦截纯数字标识；
//   C-03：草稿只写本地扩展层、正式生效同事务写两张统一表、加载回读、
//         按患者/日期/状态过滤、更正 revision 递增、作废级联、错误路径。
// 退出码 0 表示全部通过，可直接作为阶段验收与后续回归的证据。
//
// 用法：
//   SqlServiceSelfTest                 临时目录建库并跑全部断言
//   SqlServiceSelfTest <库文件路径>     指定库文件（用于另开连接跑 verify-sqlite.sql）
//   SqlServiceSelfTest <库文件> --seed-real
//                                      以真实服务写入流程生成样例答卷后退出
//
// 全部数据为虚构脱敏数据，不接触真实患者库。

#include "data/Dao.h"
#include "data/DbConnection.h"
#include "data/ScaleStore.h"
#include "services/SqlAssessmentService.h"
#include "services/SqlPatientService.h"

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QSqlQuery>
#include <QStringList>
#include <QTemporaryDir>
#include <QTextStream>

namespace {

int g_passed = 0;
int g_failed = 0;
QStringList g_failures;

QTextStream &out()
{
    static QTextStream stream(stdout);
    return stream;
}

void section(const QString &title)
{
    out() << "\n--- " << title << " ---\n";
    out().flush();
}

void check(bool ok, const QString &name, const QString &detail = QString())
{
    if (ok) {
        ++g_passed;
        out() << "[PASS] " << name << "\n";
    } else {
        ++g_failed;
        QString line = QStringLiteral("[FAIL] %1").arg(name);
        if (!detail.isEmpty()) {
            line += QStringLiteral("  →  %1").arg(detail);
        }
        g_failures.append(line);
        out() << line << "\n";
    }
    out().flush();
}

int scalarInt(const QString &sql)
{
    QSqlQuery q(ads::DbConnection::instance().database());
    if (!q.exec(sql) || !q.next()) {
        return -1;
    }
    return q.value(0).toInt();
}

QString scalarText(const QString &sql)
{
    QSqlQuery q(ads::DbConnection::instance().database());
    if (!q.exec(sql) || !q.next()) {
        return QString();
    }
    return q.value(0).toString();
}

// 纯数字判断：统一库患者标识禁止是自增整数。
bool isAllDigits(const QString &s)
{
    if (s.isEmpty()) {
        return false;
    }
    for (const QChar &ch : s) {
        if (!ch.isDigit()) {
            return false;
        }
    }
    return true;
}

// 建一家虚构医院，供患者建档使用。
QString seedHospital()
{
    QVariantMap h;
    h[QStringLiteral("hospital_code")] = QStringLiteral("HOSP-C-001");
    h[QStringLiteral("hospital_name")] = QStringLiteral("示例医院 C（虚构）");
    h[QStringLiteral("address")] = QStringLiteral("示例地区");
    QString err;
    if (!ads::HospitalDao().insert(h, &err)) {
        out() << "建医院失败：" << err << "\n";
        return QString();
    }
    return h.value(QStringLiteral("hospital_code")).toString();
}

ads::PatientRecord makePatient(const QString &hospitalCode, const QString &localCode,
                               const QString &name)
{
    ads::PatientRecord p;
    p.hospitalId = hospitalCode;
    p.localCode = localCode;
    p.name = name;
    p.gender = QStringLiteral("男");
    p.birth = QDate(1950, 3, 12);
    p.idCard = QStringLiteral("110101195003120011");
    p.phone = QStringLiteral("13800000001");
    p.education = QStringLiteral("高中/中专");
    p.occupation = QStringLiteral("退休");
    p.address = QStringLiteral("示例街道 1 号");
    p.contactName = QStringLiteral("李四");
    p.contactRelation = QStringLiteral("子女");
    p.contactPhone = QStringLiteral("13900000002");
    p.status = QStringLiteral("在访");
    p.note = QStringLiteral("虚构测试患者");
    return p;
}

ads::AssessmentSession makeSession(const QString &hospital, const QString &responseId,
                                   const QString &patientUuid, const QString &scaleCode,
                                   const QString &date, const QString &state)
{
    ads::AssessmentSession s;
    s.hospitalId = hospital;
    s.responseId = responseId;
    s.patientId = patientUuid;
    s.scaleCode = scaleCode;
    s.assessmentDate = date;
    s.scaleVersion = QStringLiteral("v1.0.0");
    s.submitterId = QStringLiteral("OP-C-001");
    s.evaluatorId = QStringLiteral("EV-C-001");
    s.state = state;
    s.elapsedMs = 950000;
    s.notes = QStringLiteral("{\"source\":\"selftest\"}");
    s.revision = 1;
    return s;
}

ads::AssessmentResultRow makeRow(const QString &fieldCode, const QString &valueJson,
                                 const QString &answerState, bool core)
{
    ads::AssessmentResultRow r;
    r.fieldCode = fieldCode;
    r.occurrenceKey = QStringLiteral("default");
    r.purpose = core ? QStringLiteral("response") : QStringLiteral("rating");
    r.valueType = QStringLiteral("number");
    r.valueJson = valueJson;
    r.answerState = answerState;
    return r;
}

QVector<ads::AssessmentResultRow> makeRows()
{
    QVector<ads::AssessmentResultRow> rows;
    rows.append(makeRow(QStringLiteral("mocab.MOCA_01"), QStringLiteral("3"),
                        QStringLiteral("answered"), true));
    rows.append(makeRow(QStringLiteral("mocab.MOCA_02"), QString(), QStringLiteral("unknown"), false));
    return rows;
}

ads::AssessmentResultRow makeTypedRow(const QString &fieldCode, const QString &purpose,
                                   const QString &valueType, const QString &valueJson,
                                   const QString &answerState = QStringLiteral("answered"))
{
    ads::AssessmentResultRow r;
    r.fieldCode = fieldCode;
    r.occurrenceKey = QStringLiteral("default");
    r.purpose = purpose;
    r.valueType = valueType;
    r.valueJson = valueJson;
    r.answerState = answerState;
    return r;
}

// 按 fields.csv 中 core=1 的真实字段构造样例，保证发布包 verify-sqlite.sql 零问题行。
QVector<ads::AssessmentResultRow> seedRows(const QString &scale)
{
    QVector<ads::AssessmentResultRow> rows;
    if (scale == QLatin1String("mocab")) {
        rows.append(makeTypedRow(QStringLiteral("executive_score"), QStringLiteral("response"),
                                 QStringLiteral("number"), QStringLiteral("1")));
        rows.append(makeTypedRow(QStringLiteral("total_score"), QStringLiteral("derived"),
                                 QStringLiteral("number"), QStringLiteral("24")));
    } else if (scale == QLatin1String("mmse")) {
        rows.append(makeTypedRow(QStringLiteral("score_01"), QStringLiteral("response"),
                                 QStringLiteral("number"), QStringLiteral("1")));
        rows.append(makeTypedRow(QStringLiteral("total"), QStringLiteral("derived"),
                                 QStringLiteral("number"), QStringLiteral("27")));
    } else if (scale == QLatin1String("faq")) {
        rows.append(makeTypedRow(QStringLiteral("q1"), QStringLiteral("response"),
                                 QStringLiteral("choice"), QStringLiteral("\"1\"")));
        rows.append(makeTypedRow(QStringLiteral("total"), QStringLiteral("derived"),
                                 QStringLiteral("number"), QStringLiteral("5")));
    }
    return rows;
}

// 以真实服务写入流程生成三份样例答卷（用于另开连接跑发布包 verify-sqlite.sql）。
void seedReal(ads::SqlAssessmentService &service, const QString &hospital, const QString &patientUuid)
{
    QString err;
    const QStringList scales{QStringLiteral("mocab"), QStringLiteral("mmse"), QStringLiteral("faq")};
    const QStringList dates{QStringLiteral("2026-12-10"), QStringLiteral("2026-12-11"),
                            QStringLiteral("2026-12-12")};
    for (int i = 0; i < scales.size(); ++i) {
        const QString rid = QStringLiteral("R-SEED-%1").arg(i + 1);
        auto session = makeSession(hospital, rid, patientUuid, scales.at(i), dates.at(i),
                                   QStringLiteral("submitted"));
        const auto status = service.submitResponse(session, seedRows(scales.at(i)), 1, &err);
        if (status != ads::AssessmentStatus::Ok) {
            out() << "样例答卷写入失败：" << err << "\n";
            return;
        }
    }
    out() << "\n样例答卷（真实服务写入）已生成：" << scales.join(QStringLiteral(", ")) << "\n";
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("ADScaleSystemSelfTest"));
    QCoreApplication::setApplicationName(QStringLiteral("ADScaleSystemSelfTest"));

    const bool seedMode = (argc > 2 && QString::fromLocal8Bit(argv[2]) == QLatin1String("--seed-real"));
    const QString dbPathArg = (argc > 1) ? QString::fromLocal8Bit(argv[1]) : QString();

    QString dbPath;
    QString seedTargetPath;
    QTemporaryDir tmp;
    if (!tmp.isValid()) {
        out() << "无法创建临时目录，自测终止。\n";
        return 2;
    }
    dbPath = QDir(tmp.path()).filePath(QStringLiteral("data/adscale_service_test.sqlite"));
    if (!dbPathArg.isEmpty()) {
        if (seedMode) {
            // 断言在临时库中完成，样例答卷单独写入指定库，避免自测数据污染验收库。
            seedTargetPath = dbPathArg;
        } else {
            dbPath = dbPathArg;
        }
    }

    out() << "ADScaleSystem 服务层自测（第六阶段 C-02 / C-03）\n";
    out() << "数据库  ：" << dbPath << "\n";

    ads::DbConnection &db = ads::DbConnection::instance();
    QString err;
    if (!db.open(dbPath)) {
        out() << "建库失败：" << db.lastError() << "\n";
        return 2;
    }

    ads::SqlPatientService patientService;
    ads::SqlAssessmentService assessmentService;
    ads::ScaleStore store;

    // ---------------------------------------------------------------- 建库
    section(QStringLiteral("建库与统一表安装"));
    check(db.isOpen(), QStringLiteral("T01 本地库打开成功"), db.lastError());
    check(store.installUnifiedSchema(&err), QStringLiteral("T02 统一结果表安装成功"), err);

    const QString hospital = seedHospital();
    check(!hospital.isEmpty(), QStringLiteral("T03 虚构医院建档成功（hospital_code=%1）").arg(hospital));

    // ---------------------------------------------------------------- C-02 患者
    section(QStringLiteral("C-02 患者服务：新增与查询"));
    check(ads::SqlPatientService::isValidPatientId(QStringLiteral("42"), &err) == false,
          QStringLiteral("T04 纯数字标识被服务层拦截"), err);

    auto patient = makePatient(hospital, QStringLiteral("C0001"), QStringLiteral("虚构患者甲"));
    const ads::ServiceResult added = patientService.addPatient(patient);
    check(added.ok, QStringLiteral("T05 患者新增成功"), added.message);
    const QString uuid = added.id;
    check(!uuid.isEmpty() && !isAllDigits(uuid),
          QStringLiteral("T06 返回脱敏 UUID 标识（非自增整数）"), uuid);

    const auto list = patientService.listPatients();
    check(list.size() == 1, QStringLiteral("T07 列表返回 1 位患者"),
          QStringLiteral("count=%1").arg(list.size()));

    ads::PatientRecord loaded;
    for (const auto &p : list) {
        if (p.uuid == uuid) {
            loaded = p;
        }
    }
    check(loaded.uuid == uuid, QStringLiteral("T08 按 UUID 可定位记录"));
    check(loaded.hospitalId == hospital,
          QStringLiteral("T09 对外 hospitalId 是医院编码（非自增整数）"), loaded.hospitalId);
    check(!loaded.hospitalName.isEmpty(), QStringLiteral("T10 医院显示名由医院表关联补齐"),
          loaded.hospitalName);
    check(loaded.name == patient.name && loaded.gender == patient.gender
              && loaded.birth == patient.birth,
          QStringLiteral("T11 姓名/性别/出生日期往返一致"));
    check(loaded.education == QStringLiteral("高中/中专"),
          QStringLiteral("T12 学历文本与年限互转一致"), loaded.education);
    check(loaded.contactName == patient.contactName
              && loaded.contactRelation == patient.contactRelation
              && loaded.contactPhone == patient.contactPhone,
          QStringLiteral("T13 联系人信息落扩展表并可回读"));
    check(loaded.status == QStringLiteral("在访"), QStringLiteral("T14 在访状态默认值正确"));

    section(QStringLiteral("C-02 患者服务：编辑与删除"));
    auto edited = loaded;
    edited.name = QStringLiteral("虚构患者甲（改名）");
    edited.status = QStringLiteral("已归档");
    edited.contactPhone = QStringLiteral("13900000009");
    const ads::ServiceResult updated = patientService.updatePatient(edited);
    check(updated.ok, QStringLiteral("T15 患者编辑成功"), updated.message);

    const auto afterEdit = patientService.listPatients();
    bool foundEdited = false;
    for (const auto &p : afterEdit) {
        if (p.uuid == uuid) {
            foundEdited = p.name == QStringLiteral("虚构患者甲（改名）")
                && p.status == QStringLiteral("已归档")
                && p.contactPhone == QStringLiteral("13900000009");
        }
    }
    check(foundEdited, QStringLiteral("T16 编辑后的姓名/状态/联系人已持久化"));

    const ads::ServiceResult removed = patientService.removePatient(uuid);
    check(removed.ok, QStringLiteral("T17 患者删除成功（软删除）"), removed.message);
    check(patientService.listPatients().isEmpty(),
          QStringLiteral("T18 删除后不再出现在列表中"));
    check(scalarInt(QStringLiteral("SELECT COUNT(*) FROM t_patient")) == 1,
          QStringLiteral("T19 软删除只置标记、不物理删行"));

    const ads::ServiceResult readd = patientService.addPatient(
        makePatient(hospital, QStringLiteral("C0002"), QStringLiteral("虚构患者乙")));
    check(readd.ok, QStringLiteral("T20 第二位患者可继续建档"), readd.message);
    const QString uuid2 = readd.id;

    // ---------------------------------------------------------------- C-03 量表
    section(QStringLiteral("C-03 量表服务：草稿只写本地扩展层"));
    auto draft = makeSession(hospital, QStringLiteral("S-R01"), uuid2, QStringLiteral("mocab"),
                             QStringLiteral("2026-12-15"), QStringLiteral("draft"));
    check(assessmentService.saveDraft(draft, makeRows(), &err),
          QStringLiteral("T21 草稿保存成功"), err);
    check(scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_response")) == 0,
          QStringLiteral("T22 草稿未写入 scale_response"));
    check(scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_result")) == 0,
          QStringLiteral("T23 草稿未写入 scale_result"));
    check(scalarInt(QStringLiteral("SELECT COUNT(*) FROM t_scale_draft_result")) == 2,
          QStringLiteral("T24 草稿明细落在本地扩展层（2 行）"));

    const auto draftRows = assessmentService.loadDraftResults(hospital, QStringLiteral("S-R01"));
    check(draftRows.size() == 2, QStringLiteral("T25 草稿明细可回读"),
          QStringLiteral("count=%1").arg(draftRows.size()));
    const auto sessionLoaded = assessmentService.loadSession(hospital, QStringLiteral("S-R01"));
    check(sessionLoaded.state == QStringLiteral("draft") && sessionLoaded.patientId == uuid2,
          QStringLiteral("T26 会话状态与患者标识可回读"));

    section(QStringLiteral("C-03 量表服务：正式生效"));
    auto submit = makeSession(hospital, QStringLiteral("S-R01"), uuid2, QStringLiteral("mocab"),
                              QStringLiteral("2026-12-15"), QStringLiteral("submitted"));
    const auto first = assessmentService.submitResponse(submit, makeRows(), 1, &err);
    check(first == ads::AssessmentStatus::Ok, QStringLiteral("T27 首次生效返回 Ok"), err);
    check(scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_response")) == 1,
          QStringLiteral("T28 主表写入 1 行"));
    check(scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_result")) == 2,
          QStringLiteral("T29 明细写入 2 行"));
    check(scalarText(QStringLiteral("SELECT patient_id FROM scale_response")) == uuid2,
          QStringLiteral("T30 统一库 patient_id 取脱敏 UUID"));
    check(!isAllDigits(scalarText(QStringLiteral("SELECT patient_id FROM scale_response"))),
          QStringLiteral("T31 统一库 patient_id 不是自增整数"));
    check(scalarText(QStringLiteral("SELECT hospital_id FROM scale_response")) == hospital,
          QStringLiteral("T32 统一库 hospital_id 取医院编码"));
    check(scalarInt(QStringLiteral("SELECT COUNT(*) FROM t_scale_draft_result")) == 0,
          QStringLiteral("T33 生效后草稿明细已清理"));

    const auto response = assessmentService.getResponse(hospital, QStringLiteral("S-R01"));
    check(response.revision == 1 && response.scaleCode == QStringLiteral("mocab"),
          QStringLiteral("T34 主记录 revision=1、量表编码正确"));
    check(assessmentService.listResults(hospital, QStringLiteral("S-R01")).size() == 2,
          QStringLiteral("T35 生效明细可回读"));

    const auto retry = assessmentService.submitResponse(
        makeSession(hospital, QStringLiteral("S-R01"), uuid2, QStringLiteral("mocab"),
                    QStringLiteral("2026-12-15"), QStringLiteral("submitted")),
        makeRows(), 1, &err);
    check(retry == ads::AssessmentStatus::Ok, QStringLiteral("T36 相同内容重试仍返回 Ok（幂等）"), err);
    check(scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_response")) == 1,
          QStringLiteral("T37 幂等重试不产生第二行"));

    // ---------------------------------------------------------------- 错误路径
    section(QStringLiteral("C-03 量表服务：错误路径"));
    auto numericPatient = submit;
    numericPatient.responseId = QStringLiteral("S-NUM");
    numericPatient.patientId = QStringLiteral("42");
    const auto numericStatus = assessmentService.submitResponse(numericPatient, makeRows(), 1, &err);
    check(numericStatus == ads::AssessmentStatus::Failed,
          QStringLiteral("T38 纯数字患者标识提交被拦截"), err);

    auto emptyRows = submit;
    emptyRows.responseId = QStringLiteral("S-EMPTY");
    const auto emptyStatus = assessmentService.submitResponse(
        emptyRows, QVector<ads::AssessmentResultRow>(), 1, &err);
    check(emptyStatus == ads::AssessmentStatus::Failed,
          QStringLiteral("T39 无明细提交被拦截"), err);

    auto stale = submit;
    stale.responseId = QStringLiteral("S-R01");
    const auto staleStatus = assessmentService.correctResponse(stale, makeRows(), 5, &err);
    check(staleStatus == ads::AssessmentStatus::RevisionMismatch,
          QStringLiteral("T40 持错误修订号更正被拦截"), err);

    // ---------------------------------------------------------------- 更正
    section(QStringLiteral("C-03 量表服务：更正与过滤"));
    auto revisedRows = makeRows();
    revisedRows[0].valueJson = QStringLiteral("5");
    const auto corrected = assessmentService.correctResponse(
        makeSession(hospital, QStringLiteral("S-R01"), uuid2, QStringLiteral("mocab"),
                    QStringLiteral("2026-12-15"), QStringLiteral("submitted")),
        revisedRows, 1, &err);
    check(corrected == ads::AssessmentStatus::Ok, QStringLiteral("T41 更正返回 Ok"), err);
    check(assessmentService.getResponse(hospital, QStringLiteral("S-R01")).revision == 2,
          QStringLiteral("T42 更正后 revision 递增为 2"));
    const auto rowsAfter = assessmentService.listResults(hospital, QStringLiteral("S-R01"));
    check(rowsAfter.size() == 2, QStringLiteral("T43 更正后明细行数量保持 2"));
    check(rowsAfter.at(0).valueJson == QStringLiteral("5"),
          QStringLiteral("T44 更正后明细内容已替换"), rowsAfter.at(0).valueJson);

    auto second = makeSession(hospital, QStringLiteral("S-R02"), uuid2, QStringLiteral("mmse"),
                              QStringLiteral("2026-11-20"), QStringLiteral("submitted"));
    assessmentService.submitResponse(second, makeRows(), 1, &err);
    auto third = makeSession(hospital, QStringLiteral("S-R03"), uuid2, QStringLiteral("faq"),
                             QStringLiteral("2026-12-20"), QStringLiteral("draft"));
    assessmentService.saveDraft(third, makeRows(), &err);

    check(assessmentService.listSessions().size() == 3,
          QStringLiteral("T45 无过滤返回 3 份会话"),
          QStringLiteral("count=%1").arg(assessmentService.listSessions().size()));
    check(assessmentService.listSessions(QString(), uuid2).size() == 3,
          QStringLiteral("T46 按患者过滤返回 3 份"));
    check(assessmentService.listSessions(QStringLiteral("mmse")).size() == 1,
          QStringLiteral("T47 按量表编码过滤返回 1 份"));
    check(assessmentService.listSessions(QString(), QString(), QStringLiteral("2026-12-01"),
                                         QStringLiteral("2026-12-31")).size() == 2,
          QStringLiteral("T48 按日期区间过滤返回 2 份"));
    check(assessmentService.listSessions(QString(), QString(), QString(), QString(),
                                         QStringLiteral("draft")).size() == 1,
          QStringLiteral("T49 按状态过滤返回 1 份草稿"));

    // ---------------------------------------------------------------- 作废
    section(QStringLiteral("C-03 量表服务：作废级联"));
    const auto voided = assessmentService.voidResponse(hospital, QStringLiteral("S-R01"), 2, &err);
    check(voided == ads::AssessmentStatus::Ok, QStringLiteral("T50 作废返回 Ok"), err);
    check(assessmentService.getResponse(hospital, QStringLiteral("S-R01")).responseId.isEmpty(),
          QStringLiteral("T51 主记录已删除"));
    check(scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_result")) == 2,
          QStringLiteral("T52 明细级联清理（仅剩 S-R02 的 2 行）"));
    check(assessmentService.loadSession(hospital, QStringLiteral("S-R01")).state
              == QStringLiteral("voided"),
          QStringLiteral("T53 本地会话状态置为 voided"));

    // ---------------------------------------------------------------- 样例
    if (seedMode) {
        section(QStringLiteral("以真实服务写入流程生成样例答卷"));
        if (!seedTargetPath.isEmpty()) {
            db.close();
            if (!db.open(seedTargetPath)) {
                out() << "打开样例库失败：" << db.lastError() << "\n";
                return 2;
            }
            QString installErr;
            if (!store.installUnifiedSchema(&installErr)) {
                out() << "样例库安装统一结果表失败：" << installErr << "\n";
                return 2;
            }
            const QString seedHospitalCode = seedHospital();
            auto seedPatient = makePatient(seedHospitalCode, QStringLiteral("C0002"),
                                           QStringLiteral("虚构患者乙"));
            const ads::ServiceResult seedAdded = patientService.addPatient(seedPatient);
            if (!seedAdded.ok) {
                out() << "样例患者建档失败：" << seedAdded.message << "\n";
                return 2;
            }
            seedReal(assessmentService, seedHospitalCode, seedAdded.id);
        } else {
            seedReal(assessmentService, hospital, uuid2);
        }
        // 只保留统一结果层的样例，避免自测数据混入验收库。
        QSqlQuery q(db.database());
        q.exec(QStringLiteral("DELETE FROM t_scale_session WHERE response_id LIKE 'S-%'"));
        q.exec(QStringLiteral("DELETE FROM t_scale_draft_result"));
        out() << "自测临时会话已清理，仅保留 seed 样例。\n";
    }

    out() << "\n========================================\n";
    out() << QStringLiteral("通过 %1 项，失败 %2 项\n").arg(g_passed).arg(g_failed);
    if (g_failed == 0) {
        out() << "全部通过，退出码 0。\n";
        return 0;
    }
    out() << "失败明细：\n";
    for (const QString &line : g_failures) {
        out() << "  " << line << "\n";
    }
    return 1;
}
