// E 模块第六阶段整改 E-02 集成自测：
//   1) 17 个量表：合法答卷 → ScaleStore 草稿 → 提交 → 统一结果表 → 回读；
//   2) 缺失选项 option_code、STT 练习耗时不入统一表；
//   3) NeuropsychModulePage 17 个页面可按需创建，字段数与字典一致；
//   4) 真实页面保存草稿 / 提交 / 重新载入 / 只读锁定；
//   5) 通过 ChoiceEditor 选 NA，验证 FieldRow 丢失 option_code 的规避。
// 全部使用虚构测试数据与临时数据库。

#include "NeuropsychTestSupport.h"

#include "app/modulecontext.h"
#include "data/DbConnection.h"
#include "data/ScaleStore.h"
#include "scales/neuropsych/common/NeuropsychAnswerAdapter.h"
#include "scales/neuropsych/common/NeuropsychModulePage.h"
#include "scales/neuropsych/common/NeuropsychScaleCatalog.h"
#include "scales/neuropsych/common/NeuropsychScalePage.h"
#include "ui/forms/FieldEditors.h"
#include "ui/forms/FormWidgets.h"
#include "ui/forms/PagedForm.h"

#include <QApplication>
#include <QDate>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QMap>
#include <QPushButton>
#include <QSqlQuery>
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
        if (!detail.isEmpty())
            line += QStringLiteral(" → %1").arg(detail);
        g_failures.append(line);
        out() << line << "\n";
    }
    out().flush();
}

QString recordSignature(const ads::ScaleResultRecord &r)
{
    return QStringList{r.hospitalId, r.responseId, r.fieldCode, r.occurrenceKey,
                       r.purpose, r.valueType, r.valueJson, r.answerState, r.optionCode}
        .join(QLatin1Char('|'));
}

QMap<QString, QString> recordSet(const QVector<ads::ScaleResultRecord> &records)
{
    QMap<QString, QString> map;
    for (const ads::ScaleResultRecord &r : records)
        map.insert(r.fieldCode + QLatin1Char('\n') + r.occurrenceKey, recordSignature(r));
    return map;
}

bool sameRecordSet(const QVector<ads::ScaleResultRecord> &a,
                   const QVector<ads::ScaleResultRecord> &b)
{
    return a.size() == b.size() && recordSet(a) == recordSet(b);
}

const ads::ScaleResultRecord *findRecord(const QVector<ads::ScaleResultRecord> &records,
                                         const QString &fieldCode)
{
    for (const ads::ScaleResultRecord &r : records) {
        if (r.fieldCode == fieldCode)
            return &r;
    }
    return nullptr;
}

ads::ScaleSessionRecord makeSession(const ScaleResponseRow &response)
{
    ads::ScaleSessionRecord session;
    session.hospitalId = response.hospitalId;
    session.responseId = response.responseId;
    session.patientId = response.patientId;
    session.scaleCode = response.scaleCode;
    session.assessmentDate = response.assessmentDate;
    session.scaleVersion = QStringLiteral("v1.0.0");
    session.submitterId = QStringLiteral("e_selftest");
    session.evaluatorId = QStringLiteral("e_selftest");
    session.state = QStringLiteral("draft");
    session.elapsedMs = 0;
    session.notes = QStringLiteral("E 侧第六阶段集成自测（虚构数据）");
    session.revision = 1;
    return session;
}

int scalarInt(const QString &sql)
{
    QSqlQuery query(ads::DbConnection::instance().database());
    if (!query.exec(sql) || !query.next())
        return -1;
    return query.value(0).toInt();
}

QString firstCoreField(const QVector<FieldSpec> &fields, const QString &scaleCode)
{
    for (const FieldSpec &spec : fields) {
        if (spec.core && !ads::neuropsych::isLocalOnlyField(scaleCode, spec.fieldCode))
            return spec.fieldCode;
    }
    return QString();
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("ADScaleSystemSelfTest"));
    QCoreApplication::setApplicationName(QStringLiteral("ADScaleSystemSelfTest"));

    FieldDictionary dict;
    QString loadError;
    check(dict.loadFromFile(QString::fromUtf8(NEUROPSYCH_FIELDS), &loadError),
          QStringLiteral("I01 加载公共字段字典"), loadError);
    if (dict.isEmpty())
        return 2;

    QTemporaryDir tmp;
    check(tmp.isValid(), QStringLiteral("I02 创建临时目录"));
    const QString dbPath = QDir(tmp.path()).filePath(QStringLiteral("e_integration_test.sqlite"));
    ads::DbConnection &db = ads::DbConnection::instance();
    check(db.open(dbPath), QStringLiteral("I03 打开临时 SQLite 数据库"), db.lastError());
    ads::ScaleStore store;
    QString err;
    check(store.installUnifiedSchema(&err), QStringLiteral("I04 安装统一结果表"), err);

    const QStringList codes = ads::neuropsych::scaleCodes();
    const QString hospitalId = QStringLiteral("E-TEST-H01");
    const QString patientId = QStringLiteral("E-TEST-P01");
    const QString date = QStringLiteral("2026-12-24");

    // =====================================================================
    // 1. 17 个量表：适配层 → ScaleStore → 统一结果表 → 回读
    // =====================================================================
    section(QStringLiteral("17 个量表统一库流水线（草稿→提交→回读）"));
    int expectedTotalRows = 0;
    for (const QString &scaleCode : codes) {
        const QVector<FieldSpec> fields = dict.fieldsOf(scaleCode);
        ScaleAnswerSheet sheet(fields);
        int coreAnswered = 0;
        for (const FieldSpec &spec : fields) {
            if (!spec.core || ads::neuropsych::isLocalOnlyField(scaleCode, spec.fieldCode))
                continue;
            const int index = sheet.indexOf(spec.fieldCode);
            sheet.setAnswerAt(index, e_selftest::sampleAnswerFor(spec));
            ++coreAnswered;
        }
        check(coreAnswered > 0,
              QStringLiteral("P01 [%1] 填写全部 core=1 字段（%2 个）").arg(scaleCode).arg(coreAnswered));

        // 特殊口径：FAQ / ECOG 的 NA 缺失选项、CDR 的 9=unknown、STT 练习耗时。
        if (scaleCode == QLatin1String("ecog")) {
            FieldAnswer na;
            na.fieldCode = QStringLiteral("q2");
            na.collected = true;
            na.state = AnswerState::Na;
            na.optionCode = QStringLiteral("NA");
            sheet.setAnswerAt(sheet.indexOf(QStringLiteral("q2")), na);
        } else if (scaleCode == QLatin1String("faq")) {
            FieldAnswer na;
            na.fieldCode = QStringLiteral("q2");
            na.collected = true;
            na.state = AnswerState::Na;
            na.optionCode = QStringLiteral("NA");
            sheet.setAnswerAt(sheet.indexOf(QStringLiteral("q2")), na);
        } else if (scaleCode == QLatin1String("cdr")) {
            FieldAnswer unknown;
            unknown.fieldCode = QStringLiteral("io_1");
            unknown.collected = true;
            unknown.state = AnswerState::Unknown;
            unknown.optionCode = QStringLiteral("9");
            sheet.setAnswerAt(sheet.indexOf(QStringLiteral("io_1")), unknown);
        } else if (scaleCode == QLatin1String("stt")) {
            for (const QString &code : {QStringLiteral("a_practice_elapsed"),
                                        QStringLiteral("b_practice_elapsed")}) {
                sheet.setAnswerAt(sheet.indexOf(code),
                                  e_selftest::sampleAnswerFor(fields.at(sheet.indexOf(code))));
            }
        }

        QStringList errors = ads::neuropsych::validateSheetAnswers(dict, scaleCode, sheet, true);
        check(errors.isEmpty(), QStringLiteral("P02 [%1] 输入通过适配层统一校验").arg(scaleCode),
              errors.join(QStringLiteral("；")));

        ScaleResponseRow response;
        errors.clear();
        const QString responseId = QStringLiteral("E-PIPE-") + scaleCode;
        check(ads::neuropsych::makeResponseRow(dict, scaleCode, hospitalId, patientId,
                                               responseId, date, 1, &response, &errors),
              QStringLiteral("P03 [%1] 生成响应头").arg(scaleCode),
              errors.join(QStringLiteral("；")));

        const QVector<ads::ScaleResultRecord> records = ads::neuropsych::toResultRecords(
            dict, scaleCode, sheet, response, &errors);
        check(errors.isEmpty() && !records.isEmpty(),
              QStringLiteral("P04 [%1] 生成统一明细（%2 条）").arg(scaleCode).arg(records.size()),
              errors.join(QStringLiteral("；")));
        expectedTotalRows += records.size();

        if (scaleCode == QLatin1String("stt")) {
            check(records.size() == 2 && findRecord(records, QStringLiteral("a_test_elapsed"))
                      && findRecord(records, QStringLiteral("b_test_elapsed"))
                      && !findRecord(records, QStringLiteral("a_practice_elapsed"))
                      && !findRecord(records, QStringLiteral("b_practice_elapsed")),
                  QStringLiteral("P05 [stt] 只写 2 个正式耗时，不写练习耗时"));
        }

        const ads::ScaleSessionRecord session = makeSession(response);
        errors.clear();
        check(store.saveDraft(session, records, &err),
              QStringLiteral("P06 [%1] 草稿保存成功（本地扩展表）").arg(scaleCode), err);
        check(sameRecordSet(store.loadDraftResults(hospitalId, responseId), records),
              QStringLiteral("P07 [%1] 草稿明细回读一致").arg(scaleCode));
        const int unifiedDuringDraft = scalarInt(
            QStringLiteral("SELECT COUNT(*) FROM scale_response WHERE response_id='%1'").arg(responseId));
        check(unifiedDuringDraft == 0,
              QStringLiteral("P08 [%1] 草稿不写统一结果表").arg(scaleCode),
              QString::number(unifiedDuringDraft));
        check(store.loadSession(hospitalId, responseId).state == QLatin1String("draft"),
              QStringLiteral("P09 [%1] 会话状态为 draft").arg(scaleCode));

        errors.clear();
        const ads::ScaleStore::SubmitStatus submitStatus =
            store.submitResponse(session, records, 1, &err);
        check(submitStatus == ads::ScaleStore::SubmitStatus::Ok,
              QStringLiteral("P10 [%1] 首次提交返回 Ok").arg(scaleCode), err);
        const QVector<ads::ScaleResultRecord> stored =
            store.listResults(hospitalId, responseId);
        check(sameRecordSet(stored, records),
              QStringLiteral("P11 [%1] 统一结果明细回读一致（%2 条）")
                  .arg(scaleCode).arg(stored.size()));
        const ads::ScaleResponseRecord main = store.getResponse(hospitalId, responseId);
        check(main.scaleCode == scaleCode && main.patientId == patientId
                  && main.assessmentDate == date && main.revision == 1,
              QStringLiteral("P12 [%1] 统一主记录字段/修订号正确").arg(scaleCode));
        const ads::ScaleSessionRecord saved = store.loadSession(hospitalId, responseId);
        check(saved.state == QLatin1String("submitted") && saved.revision == 1,
              QStringLiteral("P13 [%1] 提交后会话状态 submitted / revision=1").arg(scaleCode));
        check(store.loadDraftResults(hospitalId, responseId).isEmpty(),
              QStringLiteral("P14 [%1] 提交后本地草稿明细已清理").arg(scaleCode));

        errors.clear();
        ScaleAnswerSheet restored;
        check(ads::neuropsych::fromResultRecords(dict, scaleCode, stored, &restored, &errors),
              QStringLiteral("P15 [%1] 从统一结果表回读为答卷").arg(scaleCode),
              errors.join(QStringLiteral("；")));

        const QString core = firstCoreField(fields, scaleCode);
        bool coreWritten = false;
        for (const ads::ScaleResultRecord &r : stored) {
            if (r.fieldCode == core)
                coreWritten = true;
        }
        check(coreWritten, QStringLiteral("P16 [%1] 至少写入一个 core=1 字段（%2）")
                               .arg(scaleCode, core));

        if (scaleCode == QLatin1String("ecog")) {
            const ads::ScaleResultRecord *na = findRecord(stored, QStringLiteral("q2"));
            check(na && na->answerState == QLatin1String("na") && na->valueJson.isEmpty()
                      && na->optionCode == QLatin1String("NA"),
                  QStringLiteral("P17 [ecog.q2] 统一库中 NA：na / NULL / option_code=NA"));
        }
        if (scaleCode == QLatin1String("cdr")) {
            const ads::ScaleResultRecord *unknown = findRecord(stored, QStringLiteral("io_1"));
            check(unknown && unknown->answerState == QLatin1String("unknown")
                      && unknown->valueJson.isEmpty()
                      && unknown->optionCode == QLatin1String("9"),
                  QStringLiteral("P18 [cdr.io_1] 统一库中 9：unknown / NULL / option_code=9"));
        }

        // 幂等重试：同 revision 同内容返回 Ok。
        err.clear();
        check(store.submitResponse(session, records, 1, &err) == ads::ScaleStore::SubmitStatus::Ok,
              QStringLiteral("P19 [%1] 相同内容重试幂等返回 Ok").arg(scaleCode), err);
    }

    check(scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_response")) == 17,
          QStringLiteral("P20 scale_response 共 17 份（17 个 scale_code）"),
          QString::number(scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_response"))));
    check(scalarInt(QStringLiteral("SELECT COUNT(DISTINCT scale_code) FROM scale_response")) == 17,
          QStringLiteral("P21 统一库覆盖 E 侧 17 个 scale_code"));
    check(scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_result")) == expectedTotalRows,
          QStringLiteral("P22 scale_result 行数等于适配层生成总数（%1）").arg(expectedTotalRows),
          QString::number(scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_result"))));

    // 更正接口：给 MMSE 再加一个有效字段，旧明细应被整体替换，revision 递增。
    {
        const QString responseId = QStringLiteral("E-PIPE-mmse");
        const QVector<FieldSpec> fields = dict.fieldsOf(QStringLiteral("mmse"));
        ScaleAnswerSheet sheet(fields);
        for (const FieldSpec &spec : fields) {
            if (spec.core && spec.fieldCode != QLatin1String("total")
                && spec.fieldCode != QLatin1String("score_02")) {
                sheet.setAnswerAt(sheet.indexOf(spec.fieldCode), e_selftest::sampleAnswerFor(spec));
            }
        }
        FieldAnswer extra;
        extra.fieldCode = QStringLiteral("score_02");
        extra.collected = true;
        extra.state = AnswerState::Answered;
        extra.value = QJsonValue(1.0);
        sheet.setAnswerAt(sheet.indexOf(QStringLiteral("score_02")), extra);
        ScaleResponseRow row; // 构造支持 makeResponseRow 的响应头
        QStringList errors;
        ads::neuropsych::makeResponseRow(dict, QStringLiteral("mmse"), hospitalId, patientId,
                                         responseId, date, 1, &row, &errors);
        const QVector<ads::ScaleResultRecord> corrected = ads::neuropsych::toResultRecords(
            dict, QStringLiteral("mmse"), sheet, row, &errors);
        const ads::ScaleSessionRecord session = makeSession(row);
        err.clear();
        const ads::ScaleStore::SubmitStatus st = store.correctResponse(session, corrected, 1, &err);
        check(st == ads::ScaleStore::SubmitStatus::Ok,
              QStringLiteral("P23 MMSE 更正提交返回 Ok（revision 1→2）"), err);
        check(store.getResponse(hospitalId, responseId).revision == 2,
              QStringLiteral("P24 更正后 revision=2"));
        check(sameRecordSet(store.listResults(hospitalId, responseId), corrected)
                  && corrected.size() == 2,
              QStringLiteral("P25 更正后旧明细被替换（2 条）"));
        check(store.submitResponse(makeSession(row), corrected, 1, &err)
                  == ads::ScaleStore::SubmitStatus::Conflict,
              QStringLiteral("P26 持旧 revision 再提交被拦截为 Conflict"));
        expectedTotalRows = scalarInt(QStringLiteral("SELECT COUNT(*) FROM scale_result"));
    }

    // =====================================================================
    // 2. 页面自测：17 个页面可由 NeuropsychModulePage 按需创建
    // =====================================================================
    section(QStringLiteral("17 个字典驱动页面创建与字段数"));
    ads::neuropsych::NeuropsychModulePage module(dict, nullptr, nullptr);
    check(module.dictionaryLoaded(), QStringLiteral("U01 NeuropsychModulePage 字典加载成功"),
          module.dictionaryError());
    check(module.availableScaleCodes() == codes,
          QStringLiteral("U02 模块页提供 E 侧 17 个量表入口"));

    int createdCount = 0;
    for (const QString &scaleCode : codes) {
        ads::neuropsych::NeuropsychScalePage *page = module.openScale(scaleCode);
        check(page != nullptr, QStringLiteral("U03 [%1] 打开量表页面").arg(scaleCode));
        if (!page)
            continue;
        ++createdCount;
        const QVector<FieldSpec> fields = dict.fieldsOf(scaleCode);
        const bool pageOk = page->scaleCode() == scaleCode
            && page->form() != nullptr
            && page->form()->sheet()->count() == fields.size()
            && page->form()->pageCount() == (fields.size() + 4) / 5
            && page->form()->rowOf(firstCoreField(fields, scaleCode)) != nullptr;
        check(pageOk, QStringLiteral("U04 [%1] 页面字段/分页/首个 core 行与字典一致（%2 字段，%3 页）")
                           .arg(scaleCode).arg(fields.size())
                           .arg(page->form() ? page->form()->pageCount() : -1),
              page->form() ? QStringLiteral("sheet=%1").arg(page->form()->sheet()->count()) : QString());
    }
    check(createdCount == 17, QStringLiteral("U05 17 个量表页面全部创建成功"),
          QString::number(createdCount));

    // =====================================================================
    // 3. 真实页面的草稿 → 提交 → 新建 → 载入 → 只读锁定流程（MMSE）
    // =====================================================================
    section(QStringLiteral("NeuropsychScalePage 草稿/提交/载入流程（MMSE）"));
    ads::neuropsych::NeuropsychScalePage *mmsePage = module.openScale(QStringLiteral("mmse"));
    check(mmsePage != nullptr, QStringLiteral("U06 打开 MMSE 页面"));
    if (mmsePage) {
        const QString uiHospital = QStringLiteral("E-UI-H01");
        const QString uiPatient = QStringLiteral("E-UI-P01");
        const QString uiResponse = QStringLiteral("E-UI-mmse-1");
        mmsePage->setResponseContext(uiHospital, uiPatient, uiResponse, date);
        QVector<FieldSpec> fields = dict.fieldsOf(QStringLiteral("mmse"));
        ScaleAnswerSheet *sheet = mmsePage->form()->sheet();
        double sum = 0.0;
        for (int item = 1; item <= 30; ++item) {
            const QString code = QStringLiteral("score_%1").arg(item, 2, 10, QLatin1Char('0'));
            const double value = (item <= 17) ? 1.0 : 0.0;
            sum += value;
            FieldAnswer a;
            a.fieldCode = code;
            a.collected = true;
            a.state = AnswerState::Answered;
            a.value = QJsonValue(value);
            sheet->setAnswerAt(sheet->indexOf(code), a);
        }
        mmsePage->form()->refreshFromSheet();
        mmsePage->form()->refreshProgress();

        check(mmsePage->saveDraft(), QStringLiteral("U07 MMSE 页面保存草稿成功"),
              mmsePage->lastError());
        check(mmsePage->savedState() == QLatin1String("draft")
                  && mmsePage->revision() == 1,
              QStringLiteral("U08 保存草稿后页面状态 draft/revision=1"));
        const QVector<ads::ScaleResultRecord> draftRows =
            store.loadDraftResults(uiHospital, uiResponse);
        const ads::ScaleResultRecord *totalDraft = findRecord(draftRows, QStringLiteral("total"));
        check(draftRows.size() == 31 && totalDraft
                  && totalDraft->answerState == QLatin1String("answered")
                  && totalDraft->valueJson == QStringLiteral("17"),
              QStringLiteral("U09 保存草稿时 MMSE 自动汇总 total=17 并入草稿（31 行）"),
              QStringLiteral("rows=%1").arg(draftRows.size()));
        check(store.listResults(uiHospital, uiResponse).isEmpty(),
              QStringLiteral("U10 页面保存草稿不写统一结果表"));

        check(mmsePage->submitCurrent(), QStringLiteral("U11 MMSE 页面提交成功"),
              mmsePage->lastError());
        check(mmsePage->savedState() == QLatin1String("submitted"),
              QStringLiteral("U12 提交后页面状态 submitted"));
        const QVector<ads::ScaleResultRecord> storedRows =
            store.listResults(uiHospital, uiResponse);
        check(storedRows.size() == 31
                  && store.getResponse(uiHospital, uiResponse).revision == 1,
              QStringLiteral("U13 页面提交写出 31 条明细、主表 revision=1"),
              QStringLiteral("rows=%1").arg(storedRows.size()));
        FieldRow *scoreRow = mmsePage->form()->rowOf(QStringLiteral("score_01"));
        check(scoreRow && !scoreRow->isEnabled(),
              QStringLiteral("U14 提交后题项控件锁定只读"));
        check(!mmsePage->form()->actionBar()->saveButton()->isEnabled()
                  && !mmsePage->form()->actionBar()->submitButton()->isEnabled(),
              QStringLiteral("U15 提交后保存/提交按钮禁用"));

        mmsePage->startNewResponse();
        check(mmsePage->savedState() == QLatin1String("none")
                  && mmsePage->responseId() != uiResponse,
              QStringLiteral("U16 新建空白答卷生成新 response_id 并清空"));
        check(scoreRow && scoreRow->isEnabled(),
              QStringLiteral("U17 新建后题项控件恢复可编辑"));

        check(mmsePage->loadSaved(uiHospital, uiResponse),
              QStringLiteral("U18 重新载入已提交的 MMSE 答卷"), mmsePage->lastError());
        check(mmsePage->savedState() == QLatin1String("submitted")
                  && mmsePage->revision() == 1
                  && mmsePage->form()->sheet()->answerAt(
                         mmsePage->form()->sheet()->indexOf(QStringLiteral("total")))
                         .value.toDouble() == 17.0,
              QStringLiteral("U19 载入后答案与总分恢复且仍只读"));
        check(scoreRow && !scoreRow->isEnabled(),
              QStringLiteral("U20 载入已提交卷后控件仍锁定"));
    }

    // =====================================================================
    // 4. ESS 草稿 → 新建 → 载入草稿 → 提交（验证从本地草稿继续）
    // =====================================================================
    section(QStringLiteral("ESS 草稿载入后继续提交"));
    ads::neuropsych::NeuropsychScalePage *essPage = module.openScale(QStringLiteral("ess"));
    if (essPage) {
        const QString uiHospital = QStringLiteral("E-UI-H01");
        const QString uiPatient = QStringLiteral("E-UI-P01");
        const QString uiResponse = QStringLiteral("E-UI-ess-1");
        essPage->setResponseContext(uiHospital, uiPatient, uiResponse, date);
        ScaleAnswerSheet *sheet = essPage->form()->sheet();
        const QVector<FieldSpec> fields = dict.fieldsOf(QStringLiteral("ess"));
        bool allChoices = true;
        for (int i = 0; i < fields.size(); ++i) {
            if (fields.at(i).valueType != QLatin1String("choice")) {
                allChoices = false;
                break;
            }
            FieldAnswer a = e_selftest::sampleAnswerFor(fields.at(i));
            if (i == 3)
                a.value = QJsonValue(QStringLiteral("0")); // 第 4 题有效 0 分
            sheet->setAnswerAt(i, a);
        }
        check(allChoices, QStringLiteral("U21 ESS 8 个字段均为 choice"));
        essPage->form()->refreshFromSheet();
        essPage->form()->refreshProgress();
        check(essPage->saveDraft(), QStringLiteral("U22 ESS 页面保存草稿成功"), essPage->lastError());
        check(store.listResults(uiHospital, uiResponse).isEmpty(),
              QStringLiteral("U23 ESS 草稿未写统一表"));
        check(store.loadDraftResults(uiHospital, uiResponse).size() == 8,
              QStringLiteral("U24 ESS 草稿 8 条明细（含有效 0 分）"));
        essPage->startNewResponse();
        check(essPage->loadSaved(uiHospital, uiResponse)
                  && essPage->savedState() == QLatin1String("draft"),
              QStringLiteral("U25 ESS 重新载入草稿成功"));
        ScaleAnswerSheet *loaded = essPage->form()->sheet();
        const int zeroIndex = loaded->indexOf(QStringLiteral("situations[q4].response"));
        check(zeroIndex >= 0 && loaded->answerAt(zeroIndex).state == AnswerState::Answered
                  && loaded->answerAt(zeroIndex).value.toString() == QLatin1String("0"),
              QStringLiteral("U26 载入后有效 0 分仍为 answered/0"));
        check(essPage->submitCurrent(), QStringLiteral("U27 ESS 从草稿继续提交成功"),
              essPage->lastError());
        check(store.listResults(uiHospital, uiResponse).size() == 8
                  && store.getResponse(uiHospital, uiResponse).scaleCode == QLatin1String("ess"),
              QStringLiteral("U28 ESS 提交写出 8 条明细与统一主记录"));
    }

    // =====================================================================
    // 5. 真实编辑器选 NA：验证 FieldRow 丢失 option_code 的规避（ECOG）
    // =====================================================================
    section(QStringLiteral("ECOG 编辑器选 NA 的 option_code 落库"));
    ads::neuropsych::NeuropsychScalePage *ecogPage = module.openScale(QStringLiteral("ecog"));
    if (ecogPage) {
        const QString uiHospital = QStringLiteral("E-UI-H01");
        const QString uiPatient = QStringLiteral("E-UI-P01");
        const QString uiResponse = QStringLiteral("E-UI-ecog-1");
        ecogPage->setResponseContext(uiHospital, uiPatient, uiResponse, date);
        FieldRow *q1Row = ecogPage->form()->rowOf(QStringLiteral("q1"));
        ChoiceEditor *editor = q1Row ? dynamic_cast<ChoiceEditor *>(q1Row->editor()) : nullptr;
        check(editor != nullptr, QStringLiteral("U29 找到 ECOG q1 的 ChoiceEditor"));
        if (editor) {
            editor->selectCode(QStringLiteral("NA"));
            QApplication::processEvents();
            const FieldAnswer probe = q1Row->editor()->answer();
            check(probe.collected && probe.state == AnswerState::Na
                      && probe.optionCode == QLatin1String("NA"),
                  QStringLiteral("U30 ChoiceEditor 选 NA 后编辑器答案保留 option_code"));
            const bool draftOk = ecogPage->saveDraft();
            const QVector<ads::ScaleResultRecord> draftRows =
                store.loadDraftResults(uiHospital, uiResponse);
            const ads::ScaleResultRecord *q1Draft = findRecord(draftRows, QStringLiteral("q1"));
            check(draftOk && q1Draft
                      && q1Draft->answerState == QLatin1String("na")
                      && q1Draft->valueJson.isEmpty()
                      && q1Draft->optionCode == QLatin1String("NA"),
                  QStringLiteral("U31 页面保存草稿时 q1 NA 的 option_code 未丢失"),
                  ecogPage->lastError());
            const bool submitOk = ecogPage->submitCurrent();
            const QVector<ads::ScaleResultRecord> stored =
                store.listResults(uiHospital, uiResponse);
            const ads::ScaleResultRecord *q1Stored = findRecord(stored, QStringLiteral("q1"));
            check(submitOk && q1Stored
                      && q1Stored->answerState == QLatin1String("na")
                      && q1Stored->valueJson.isEmpty()
                      && q1Stored->optionCode == QLatin1String("NA"),
                  QStringLiteral("U32 页面提交后统一库 q1 NA 的 option_code 保留"),
                  ecogPage->lastError());
        }
    }

    // =====================================================================
    // 6. 主程序实际使用的构造方式：从 :/dict/fields.csv 资源加载
    // =====================================================================
    section(QStringLiteral("默认构造从 Qt 资源加载字段字典"));
    {
        ads::neuropsych::NeuropsychModulePage resourceModule(nullptr, nullptr);
        check(resourceModule.dictionaryLoaded(),
              QStringLiteral("U33 默认构造从 :/dict/fields.csv 加载字典成功"),
              resourceModule.dictionaryError());
        check(resourceModule.availableScaleCodes() == codes,
              QStringLiteral("U34 资源字典提供 17 个 E 侧 scale_code"));
        ads::neuropsych::NeuropsychScalePage *p = resourceModule.openScale(QStringLiteral("adas_cog"));
        check(p != nullptr && p->form() && p->form()->sheet()->count() == 156
                  && p->form()->pageCount() == 32,
              QStringLiteral("U35 资源字典打开 ADAS-Cog 页面（156 字段 / 32 页）"));
        check(p != nullptr && p->patientId() == QLatin1String("PT-DEMO-0001"),
              QStringLiteral("U36 无患者上下文时默认患者标识为统一病例 PT-DEMO-0001"),
              p ? p->patientId() : QString());

        // A 裁定 CO-07 / CO-18：患者详情跳转通过 currentPatientUuid() 传患者 UUID。
        ads::ModuleContext patientContext;
        patientContext.setCurrentPatientUuid(QStringLiteral("PT-CTX-0001"));
        ads::neuropsych::NeuropsychModulePage contextModule(&patientContext, nullptr);
        ads::neuropsych::NeuropsychScalePage *cp = contextModule.openScale(QStringLiteral("mmse"));
        check(cp != nullptr && cp->patientId() == QLatin1String("PT-CTX-0001"),
              QStringLiteral("U37 量表页面从 ModuleContext::currentPatientUuid() 预填患者 UUID"),
              cp ? cp->patientId() : QString());
    }

    out() << "\n========================================\n";
    out() << QStringLiteral("E 侧第六阶段集成自测：通过 %1 项，失败 %2 项").arg(g_passed).arg(g_failed) << "\n";
    if (g_failed == 0) {
        out() << QStringLiteral("全部通过，退出码 0。") << "\n";
        return 0;
    }
    out() << QStringLiteral("失败项：") << "\n";
    for (const QString &line : g_failures)
        out() << line << "\n";
    return 1;
}
