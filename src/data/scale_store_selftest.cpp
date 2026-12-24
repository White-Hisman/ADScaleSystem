// 量表结果写入层自测执行器（C，第四、五阶段交付物之一）。
//
// 作用：在临时目录真实建库，逐条断言以下验收点：
//   统一表安装（幂等）、草稿不进统一表、首次生效、相同内容重试、
//   相同修订号内容不一致拦截、更正 revision 递增与旧明细替换、
//   修订号拦截、作废级联删除、缺失值落库、本地会话元数据、草稿清理。
// 退出码 0 表示全部通过，可直接作为阶段验收与后续回归的证据。
//
// 用法：
//   ScaleStoreSelfTest                  临时目录建库并跑全部断言
//   ScaleStoreSelfTest <库文件路径>     指定库文件（用于验收后另开连接跑 verify 脚本）
//   ScaleStoreSelfTest <库文件> --seed-example
//                                       写入发布包 example.sql 等价的三份样例答卷后退出
//
// 全部数据为虚构脱敏数据，不接触真实患者库。

#include "data/DbConnection.h"
#include "data/ScaleStore.h"

#include <QCoreApplication>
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
    QSqlQuery query(ads::DbConnection::instance().database());
    if (!query.exec(sql) || !query.next()) {
        return -1;
    }
    return query.value(0).toInt();
}

// 构造一份样例答卷（mocab 连线 + 抽象两组）。
ads::ScaleSessionRecord makeSession(const QString &hospitalId, const QString &responseId,
                                    const QString &scaleCode, const QString &date)
{
    ads::ScaleSessionRecord s;
    s.hospitalId = hospitalId;
    s.responseId = responseId;
    s.patientId = QStringLiteral("p01");
    s.scaleCode = scaleCode;
    s.assessmentDate = date;
    s.scaleVersion = QStringLiteral("v1.0.0");
    s.submitterId = QStringLiteral("u_cui");
    s.evaluatorId = QStringLiteral("u_doctor");
    s.elapsedMs = 78000;
    s.notes = QStringLiteral("自测样例");
    s.revision = 1;
    return s;
}

QVector<ads::ScaleResultRecord> makeResults()
{
    QVector<ads::ScaleResultRecord> results;

    ads::ScaleResultRecord r1;
    r1.fieldCode = QStringLiteral("executive_score");
    r1.occurrenceKey = QStringLiteral("default");
    r1.purpose = QStringLiteral("response");
    r1.valueType = QStringLiteral("number");
    r1.valueJson = QStringLiteral("1");
    r1.answerState = QStringLiteral("answered");
    results.append(r1);

    ads::ScaleResultRecord r2;
    r2.fieldCode = QStringLiteral("abstraction_correct");
    r2.occurrenceKey = QStringLiteral("default");
    r2.purpose = QStringLiteral("response");
    r2.valueType = QStringLiteral("choices");
    r2.valueJson = QStringLiteral("[\"transport\",\"direction\"]");
    r2.answerState = QStringLiteral("answered");
    results.append(r2);

    ads::ScaleResultRecord r3;
    r3.fieldCode = QStringLiteral("abstraction_score");
    r3.occurrenceKey = QStringLiteral("default");
    r3.purpose = QStringLiteral("derived");
    r3.valueType = QStringLiteral("number");
    r3.valueJson = QStringLiteral("2");
    r3.answerState = QStringLiteral("answered");
    results.append(r3);

    return results;
}

// 发布包 example.sql 等价样例（供验收脚本 verify-sqlite.sql 复核）。
void seedExample(ads::ScaleStore &store)
{
    ads::ScaleSessionRecord a;
    a.hospitalId = QStringLiteral("hospital_a");
    a.responseId = QStringLiteral("r01");
    a.patientId = QStringLiteral("p01");
    a.scaleCode = QStringLiteral("mocab");
    a.assessmentDate = QStringLiteral("2026-12-01");
    a.scaleVersion = QStringLiteral("v1.0.0");
    a.elapsedMs = 78000;

    QVector<ads::ScaleResultRecord> aRows;
    auto add = [&](const QString &field, const QString &purpose, const QString &type,
                   const QString &json, const QString &state, const QString &option) {
        ads::ScaleResultRecord r;
        r.hospitalId = a.hospitalId;
        r.responseId = a.responseId;
        r.fieldCode = field;
        r.occurrenceKey = QStringLiteral("default");
        r.purpose = purpose;
        r.valueType = type;
        r.valueJson = json;
        r.answerState = state;
        r.optionCode = option;
        aRows.append(r);
    };
    add(QStringLiteral("executive_score"), QStringLiteral("response"), QStringLiteral("number"),
        QStringLiteral("0"), QStringLiteral("answered"), QString());
    add(QStringLiteral("abstraction_correct"), QStringLiteral("response"), QStringLiteral("choices"),
        QStringLiteral("[\"transport\",\"direction\"]"), QStringLiteral("answered"), QString());
    add(QStringLiteral("abstraction_score"), QStringLiteral("derived"), QStringLiteral("number"),
        QStringLiteral("2"), QStringLiteral("answered"), QString());
    add(QStringLiteral("timing.elapsed"), QStringLiteral("response"), QStringLiteral("duration"),
        QStringLiteral("780"), QStringLiteral("answered"), QString());
    store.submitResponse(a, aRows, 1, nullptr);

    ads::ScaleSessionRecord b;
    b.hospitalId = QStringLiteral("hospital_a");
    b.responseId = QStringLiteral("r02");
    b.patientId = QStringLiteral("p01");
    b.scaleCode = QStringLiteral("ecog");
    b.assessmentDate = QStringLiteral("2026-12-01");
    QVector<ads::ScaleResultRecord> bRows;
    auto addB = [&](const QString &field, const QString &type, const QString &json,
                    const QString &state, const QString &option) {
        ads::ScaleResultRecord r;
        r.hospitalId = b.hospitalId;
        r.responseId = b.responseId;
        r.fieldCode = field;
        r.occurrenceKey = QStringLiteral("default");
        r.purpose = QStringLiteral("response");
        r.valueType = type;
        r.valueJson = json;
        r.answerState = state;
        r.optionCode = option;
        bRows.append(r);
    };
    addB(QStringLiteral("q1"), QStringLiteral("choice"), QString(), QStringLiteral("na"), QStringLiteral("NA"));
    addB(QStringLiteral("q2"), QStringLiteral("choice"), QStringLiteral("\"1\""), QStringLiteral("answered"), QString());
    store.submitResponse(b, bRows, 1, nullptr);

    ads::ScaleSessionRecord c;
    c.hospitalId = QStringLiteral("hospital_b");
    c.responseId = QStringLiteral("r01");
    c.patientId = QStringLiteral("p01");
    c.scaleCode = QStringLiteral("vft");
    c.assessmentDate = QStringLiteral("2026-12-01");
    QVector<ads::ScaleResultRecord> cRows;
    auto addC = [&](const QString &field, const QString &json) {
        ads::ScaleResultRecord r;
        r.hospitalId = c.hospitalId;
        r.responseId = c.responseId;
        r.fieldCode = field;
        r.occurrenceKey = QStringLiteral("default");
        r.purpose = QStringLiteral("response");
        r.valueType = QStringLiteral("texts");
        r.valueJson = json;
        r.answerState = QStringLiteral("answered");
        cRows.append(r);
    };
    addC(QStringLiteral("animals[seconds_01_15].words"), QStringLiteral("[\"猫\",\"狗\",\"猫\"]"));
    addC(QStringLiteral("animals[seconds_16_30].words"), QStringLiteral("[\"马\"]"));
    addC(QStringLiteral("animals[seconds_31_45].words"), QStringLiteral("[]"));
    addC(QStringLiteral("animals[seconds_46_60].words"), QStringLiteral("[]"));
    ads::ScaleResultRecord cc;
    cc.hospitalId = c.hospitalId;
    cc.responseId = c.responseId;
    cc.fieldCode = QStringLiteral("correct_count");
    cc.occurrenceKey = QStringLiteral("default");
    cc.purpose = QStringLiteral("rating");
    cc.valueType = QStringLiteral("number");
    cc.valueJson = QStringLiteral("3");
    cc.answerState = QStringLiteral("answered");
    cRows.append(cc);
    store.submitResponse(c, cRows, 1, nullptr);
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("ADScaleSystemSelfTest"));
    QCoreApplication::setApplicationName(QStringLiteral("ADScaleSystemSelfTest"));

    const bool useSeedExample = (argc > 2 && QString::fromLocal8Bit(argv[2]) == QLatin1String("--seed-example"));
    const QString dbPathArg = (argc > 1) ? QString::fromLocal8Bit(argv[1]) : QString();

    QString dbPath;
    QTemporaryDir tmp;
    if (dbPathArg.isEmpty()) {
        if (!tmp.isValid()) {
            out() << "无法创建临时目录，自测终止。\n";
            return 2;
        }
        dbPath = QDir(tmp.path()).filePath(QStringLiteral("data/adscale_scale_test.sqlite"));
    } else {
        dbPath = dbPathArg;
    }

    out() << "ADScaleSystem 量表结果写入层自测（第四、五阶段）\n";
    out() << "数据库  ：" << dbPath << "\n";
    out().flush();

    ads::DbConnection &db = ads::DbConnection::instance();
    ads::ScaleStore store;
    QString err;

    section(QStringLiteral("建库与统一表安装"));
    check(db.open(dbPath), QStringLiteral("T01 本地库打开成功"), db.lastError());
    check(store.installUnifiedSchema(&err), QStringLiteral("T02 统一结果表安装成功"), err);
    check(store.installUnifiedSchema(&err), QStringLiteral("T02b 重复安装幂等返回成功"), err);

    const int respCount = scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_response"));
    const int resultCount = scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_result"));
    check(respCount == 0, QStringLiteral("T03 安装后统一表为空（草稿不入库）"),
          QStringLiteral("response=%1 result=%2").arg(respCount).arg(resultCount));

    if (useSeedExample) {
        seedExample(store);
        out() << "\n样例答卷已写入：" << dbPath << "\n";
        return 0;
    }

    // ------------------------------------------------------------ 草稿
    section(QStringLiteral("草稿保存与加载"));
    ads::ScaleSessionRecord draft = makeSession("hospital_a", "r01", "mocab", "2026-12-01");
    QVector<ads::ScaleResultRecord> draftRows = makeResults();
    check(store.saveDraft(draft, draftRows, &err), QStringLiteral("T04 草稿保存成功"), err);

    const int draftUnifiedResp = scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_response"));
    check(draftUnifiedResp == 0, QStringLiteral("T05 草稿未写入统一结果表"),
          QStringLiteral("response=%1").arg(draftUnifiedResp));

    const QVector<ads::ScaleResultRecord> loadedDraft = store.loadDraftResults("hospital_a", "r01");
    check(loadedDraft.size() == draftRows.size(),
          QStringLiteral("T06 草稿明细可回读（%1 条）").arg(loadedDraft.size()));

    // ------------------------------------------------------------ 首次生效
    section(QStringLiteral("首次生效"));
    ads::ScaleSessionRecord submitted = makeSession("hospital_a", "r01", "mocab", "2026-12-01");
    QVector<ads::ScaleResultRecord> submittedRows = makeResults();
    const ads::ScaleStore::SubmitStatus first = store.submitResponse(submitted, submittedRows, 1, &err);
    check(first == ads::ScaleStore::SubmitStatus::Ok, QStringLiteral("T07 首次生效返回 Ok"), err);

    const int respAfterFirst = scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_response"));
    const int resultAfterFirst = scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_result"));
    check(respAfterFirst == 1, QStringLiteral("T08 主表 1 行"), QStringLiteral("count=%1").arg(respAfterFirst));
    check(resultAfterFirst == submittedRows.size(),
          QStringLiteral("T09 明细 %1 行").arg(submittedRows.size()),
          QStringLiteral("count=%1").arg(resultAfterFirst));

    ads::ScaleResponseRecord response = store.getResponse("hospital_a", "r01");
    check(response.revision == 1, QStringLiteral("T10 首次生效 revision=1"),
          QStringLiteral("revision=%1").arg(response.revision));

    // ------------------------------------------------------------ 幂等重试
    section(QStringLiteral("相同内容重试"));
    const ads::ScaleStore::SubmitStatus retry = store.submitResponse(submitted, submittedRows, 1, &err);
    check(retry == ads::ScaleStore::SubmitStatus::Ok,
          QStringLiteral("T11 相同修订号 + 相同内容返回 Ok"), err);

    // 内容不同：拦截，不允许旧提交覆盖新提交。
    QVector<ads::ScaleResultRecord> otherRows = makeResults();
    otherRows[0].valueJson = QStringLiteral("0");
    const ads::ScaleStore::SubmitStatus differ = store.submitResponse(submitted, otherRows, 1, &err);
    check(differ == ads::ScaleStore::SubmitStatus::Conflict,
          QStringLiteral("T12 相同修订号内容不一致返回 Conflict"), err);

    // ------------------------------------------------------------ 更正
    section(QStringLiteral("更正生效"));
    QVector<ads::ScaleResultRecord> correctedRows = makeResults();
    correctedRows[0].valueJson = QStringLiteral("0");
    const ads::ScaleStore::SubmitStatus corrected = store.correctResponse(submitted, correctedRows, 1, &err);
    check(corrected == ads::ScaleStore::SubmitStatus::Ok, QStringLiteral("T13 更正生效返回 Ok"), err);

    const ads::ScaleResponseRecord afterCorrection = store.getResponse("hospital_a", "r01");
    check(afterCorrection.revision == 2, QStringLiteral("T14 更正后 revision 递增为 2"),
          QStringLiteral("revision=%1").arg(afterCorrection.revision));

    const QVector<ads::ScaleResultRecord> afterRows = store.listResults("hospital_a", "r01");
    bool oldValueGone = true;
    for (const ads::ScaleResultRecord &r : afterRows) {
        if (r.fieldCode == QStringLiteral("executive_score") && r.valueJson == QStringLiteral("1")) {
            oldValueGone = false;
        }
    }
    check(oldValueGone, QStringLiteral("T15 更正后旧明细已替换"));

    const ads::ScaleStore::SubmitStatus stale = store.correctResponse(submitted, correctedRows, 1, &err);
    check(stale == ads::ScaleStore::SubmitStatus::RevisionMismatch,
          QStringLiteral("T16 持旧修订号更正返回 RevisionMismatch"), err);

    // ------------------------------------------------------------ 缺失值落库
    section(QStringLiteral("缺失与本地元数据"));
    ads::ScaleSessionRecord missing = makeSession("hospital_a", "r02", "ecog", "2026-12-01");
    QVector<ads::ScaleResultRecord> missingRows;
    ads::ScaleResultRecord na;
    na.fieldCode = QStringLiteral("q1");
    na.occurrenceKey = QStringLiteral("default");
    na.purpose = QStringLiteral("response");
    na.valueType = QStringLiteral("choice");
    na.valueJson.clear();                 // 明确缺失：value 落 SQL NULL
    na.answerState = QStringLiteral("na");
    na.optionCode = QStringLiteral("NA");
    missingRows.append(na);
    check(store.submitResponse(missing, missingRows, 1, &err) == ads::ScaleStore::SubmitStatus::Ok,
          QStringLiteral("T17 缺失值答卷生效"), err);

    QSqlQuery q(db.database());
    q.prepare(QStringLiteral(
        "SELECT value IS NULL, answer_state, option_code FROM scale_result"
        " WHERE hospital_id=:h AND response_id=:r AND field_code=:f"));
    q.bindValue(QStringLiteral(":h"), "hospital_a");
    q.bindValue(QStringLiteral(":r"), "r02");
    q.bindValue(QStringLiteral(":f"), "q1");
    bool missingStored = false;
    if (q.exec() && q.next()) {
        missingStored = q.value(0).toBool()
                        && q.value(1).toString() == QLatin1String("na")
                        && q.value(2).toString() == QLatin1String("NA");
    }
    check(missingStored, QStringLiteral("T18 缺失行 value=NULL 且 answer_state/option_code 正确"));

    const ads::ScaleSessionRecord session = store.loadSession("hospital_a", "r01");
    check(session.submitterId == QStringLiteral("u_cui") && session.evaluatorId == QStringLiteral("u_doctor")
              && session.elapsedMs == 78000 && session.scaleVersion == QStringLiteral("v1.0.0"),
          QStringLiteral("T19 本地会话元数据已保存（录入者/评定者/计时/版本）"));

    const int draftLeft = scalarInt(QStringLiteral("SELECT COUNT(*) FROM t_scale_draft_result"));
    check(draftLeft == 0, QStringLiteral("T20 正式生效后草稿明细已清理"),
          QStringLiteral("draft=%1").arg(draftLeft));

    // ------------------------------------------------------------ 作废
    section(QStringLiteral("作废答卷"));
    const ads::ScaleStore::SubmitStatus voided = store.voidResponse("hospital_a", "r01", 2, &err);
    check(voided == ads::ScaleStore::SubmitStatus::Ok, QStringLiteral("T21 作废返回 Ok"), err);

    const int respAfterVoid = scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_response"));
    const int resultAfterVoid = scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_result"));
    check(respAfterVoid == 1 && resultAfterVoid == 1,
          QStringLiteral("T22 主表级联删除明细（仅剩 r02 一份）"),
          QStringLiteral("response=%1 result=%2").arg(respAfterVoid).arg(resultAfterVoid));

    const ads::ScaleSessionRecord voidedSession = store.loadSession("hospital_a", "r01");
    check(voidedSession.state == QStringLiteral("voided"),
          QStringLiteral("T23 本地会话状态置为 voided"), voidedSession.state);

    // ------------------------------------------------------------ 汇总
    out() << "\n========================================\n";
    out() << QStringLiteral("通过 %1 项，失败 %2 项").arg(g_passed).arg(g_failed) << "\n";
    if (g_failed == 0) {
        out() << "全部通过，退出码 0。\n";
        return 0;
    }
    out() << "失败项：\n";
    for (const QString &f : g_failures) {
        out() << "  " << f << "\n";
    }
    return 1;
}
