// E 模块第六阶段整改 E-02/E-03 自测：字典驱动适配层、特殊字段口径与 MMSE 评分。
// 仅依赖 Qt Core + B 的 FieldSpec/AnswerValue，不需要数据库或窗口。
// 用法：ENeuropsychAdapterSelfTest

#include "NeuropsychTestSupport.h"

#include "scales/neuropsych/common/NeuropsychAnswerAdapter.h"
#include "scales/neuropsych/common/NeuropsychScaleCatalog.h"
#include "scales/neuropsych/common/NeuropsychScoring.h"

#include <QCoreApplication>
#include <QDate>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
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

bool containsError(const QStringList &errors, const QString &needle)
{
    for (const QString &error : errors) {
        if (error.contains(needle))
            return true;
    }
    return false;
}

ScaleResponseRow makeResponse(const QString &scaleCode)
{
    ScaleResponseRow response;
    response.hospitalId = QStringLiteral("E-TEST-H01");
    response.responseId = QStringLiteral("E-SELF-") + scaleCode;
    response.patientId = QStringLiteral("E-TEST-P01");
    response.scaleCode = scaleCode;
    response.assessmentDate = QStringLiteral("2026-12-24");
    response.revision = 1;
    return response;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    FieldDictionary dict;
    QString loadError;
    const bool loaded = dict.loadFromFile(QString::fromUtf8(NEUROPSYCH_FIELDS), &loadError);
    check(loaded, QStringLiteral("D01 加载公共字段字典"), loadError);
    if (!loaded)
        return 2;

    const QStringList codes = ads::neuropsych::scaleCodes();
    check(codes.size() == 17, QStringLiteral("D02 E 侧公共量表共 17 个"),
          QString::number(codes.size()));

    int totalFields = 0;
    int totalCore = 0;
    for (const QString &scaleCode : codes) {
        const QVector<FieldSpec> fields = dict.fieldsOf(scaleCode);
        totalFields += fields.size();
        int coreCount = 0;
        for (const FieldSpec &spec : fields) {
            if (spec.core)
                ++coreCount;
        }
        totalCore += coreCount;
        check(!fields.isEmpty() && coreCount > 0,
              QStringLiteral("D03 [%1] 字典字段与 core 字段存在（%2 字段 / %3 core）")
                  .arg(scaleCode).arg(fields.size()).arg(coreCount));
    }
    check(totalFields == 683, QStringLiteral("D04 E 侧 17 个 scale_code 合计 683 个字段"),
          QString::number(totalFields));
    // 全字典 core=1 共 66 个，其中 D 侧 21 个、E 侧 45 个。
    check(totalCore == 45, QStringLiteral("D05 E 侧 core=1 字段合计 45 个（全字典 66，D 侧 21）"),
          QString::number(totalCore));

    // ---- 每个量表：录入一个 core 字段 → 适配层结果行 → 回读往返 ------------
    for (const QString &scaleCode : codes) {
        const QVector<FieldSpec> fields = dict.fieldsOf(scaleCode);
        ScaleAnswerSheet sheet(fields);

        QString coreField;
        for (const FieldSpec &spec : fields) {
            if (spec.core && !ads::neuropsych::isLocalOnlyField(scaleCode, spec.fieldCode)) {
                coreField = spec.fieldCode;
                break;
            }
        }
        check(!coreField.isEmpty(), QStringLiteral("A01 [%1] 找到可写入的 core 字段").arg(scaleCode));
        if (coreField.isEmpty())
            continue;

        const int index = sheet.indexOf(coreField);
        const FieldSpec coreSpec = fields.at(index);
        const FieldAnswer coreAnswer = e_selftest::sampleAnswerFor(coreSpec);
        sheet.setAnswerAt(index, coreAnswer);

        const QStringList answerErrors =
            ads::neuropsych::validateSheetAnswers(dict, scaleCode, sheet, false);
        check(answerErrors.isEmpty(), QStringLiteral("A02 [%1] 合法样例通过答案校验").arg(scaleCode),
              answerErrors.join(QStringLiteral("；")));
        check(ads::neuropsych::validateSheetForSubmit(dict, scaleCode, sheet),
              QStringLiteral("A03 [%1] core 覆盖后允许提交").arg(scaleCode));

        ScaleResponseRow response;
        QStringList responseErrors;
        const bool responseOk = ads::neuropsych::makeResponseRow(
            dict, scaleCode, QStringLiteral("E-TEST-H01"), QStringLiteral("E-TEST-P01"),
            QStringLiteral("E-SELF-") + scaleCode, QStringLiteral("2026-12-24"), 1,
            &response, &responseErrors);
        check(responseOk, QStringLiteral("A04 [%1] 生成统一库响应头").arg(scaleCode),
              responseErrors.join(QStringLiteral("；")));

        QStringList rowErrors;
        const QVector<ScaleResultRow> rows =
            ads::neuropsych::toResultRows(dict, scaleCode, sheet, response, &rowErrors);
        check(rowErrors.isEmpty() && rows.size() == 1,
              QStringLiteral("A05 [%1] 只生成已采集的那 1 条明细").arg(scaleCode),
              QStringLiteral("rows=%1 %2").arg(rows.size()).arg(rowErrors.join(QStringLiteral("；"))));
        if (rows.size() == 1) {
            const ScaleResultRow &row = rows.first();
            check(row.fieldCode == coreField
                      && row.purpose == coreSpec.purpose
                      && row.valueType == coreSpec.valueType
                      && row.answerState == QLatin1String("answered")
                      && row.optionCode.isEmpty()
                      && row.hospitalId == response.hospitalId
                      && row.responseId == response.responseId
                      && row.occurrenceKey == QLatin1String("default"),
                  QStringLiteral("A06 [%1] 明细行字段/类型/状态口径正确").arg(scaleCode),
                  QStringLiteral("field=%1 purpose=%2 type=%3 state=%4")
                      .arg(row.fieldCode, row.purpose, row.valueType, row.answerState));
        }

        QStringList recordErrors;
        const QVector<ads::ScaleResultRecord> records =
            ads::neuropsych::toResultRecords(dict, scaleCode, sheet, response, &recordErrors);
        check(recordErrors.isEmpty() && records.size() == rows.size(),
              QStringLiteral("A07 [%1] toResultRecords 与 resultRows 数量一致").arg(scaleCode),
              recordErrors.join(QStringLiteral("；")));

        QStringList readErrors;
        ScaleAnswerSheet restored;
        const bool readOk = ads::neuropsych::fromResultRecords(
            dict, scaleCode, records, &restored, &readErrors);
        check(readOk, QStringLiteral("A08 [%1] 从统一明细回读答卷").arg(scaleCode),
              readErrors.join(QStringLiteral("；")));
        if (readOk) {
            const int restoredIndex = restored.indexOf(coreField);
            check(restoredIndex >= 0
                      && restored.answerAt(restoredIndex).collected
                      && restored.answerAt(restoredIndex).state == AnswerState::Answered
                      && restored.answerAt(restoredIndex).jsonText() == coreAnswer.jsonText(),
                  QStringLiteral("A09 [%1] 回读值与原作答一致").arg(scaleCode));
        }
    }

    // ---- 特殊口径：NA/未知选项写 option_code 与 answer_state，value 为 NULL ----
    {
        const QVector<FieldSpec> fields = dict.fieldsOf(QStringLiteral("ecog"));
        ScaleAnswerSheet sheet(fields);
        FieldAnswer na;
        na.fieldCode = QStringLiteral("q1");
        na.collected = true;
        na.state = AnswerState::Na;
        na.optionCode = QStringLiteral("NA");
        sheet.setAnswerAt(sheet.indexOf(QStringLiteral("q1")), na);
        QStringList errors;
        const QVector<ScaleResultRow> rows = ads::neuropsych::toResultRows(
            dict, QStringLiteral("ecog"), sheet, makeResponse(QStringLiteral("ecog")), &errors);
        bool found = false;
        for (const ScaleResultRow &row : rows) {
            if (row.fieldCode == QLatin1String("q1")) {
                found = row.answerState == QLatin1String("na")
                    && row.valueJson.isEmpty()
                    && row.optionCode == QLatin1String("NA");
            }
        }
        check(errors.isEmpty() && found,
              QStringLiteral("S01 ecog.q1 选 NA：answer_state=na、value=NULL、option_code=NA"),
              errors.join(QStringLiteral("；")));
    }
    {
        const QVector<FieldSpec> fields = dict.fieldsOf(QStringLiteral("cdr"));
        ScaleAnswerSheet sheet(fields);
        FieldAnswer unknown;
        unknown.fieldCode = QStringLiteral("io_1");
        unknown.collected = true;
        unknown.state = AnswerState::Unknown;
        unknown.optionCode = QStringLiteral("9");
        sheet.setAnswerAt(sheet.indexOf(QStringLiteral("io_1")), unknown);
        QStringList errors;
        const QVector<ScaleResultRow> rows = ads::neuropsych::toResultRows(
            dict, QStringLiteral("cdr"), sheet, makeResponse(QStringLiteral("cdr")), &errors);
        bool found = false;
        for (const ScaleResultRow &row : rows) {
            if (row.fieldCode == QLatin1String("io_1")) {
                found = row.answerState == QLatin1String("unknown")
                    && row.valueJson.isEmpty()
                    && row.optionCode == QLatin1String("9");
            }
        }
        check(errors.isEmpty() && found,
              QStringLiteral("S02 cdr.io_1 选 9：answer_state=unknown、value=NULL、option_code=9"));
    }
    {
        const QVector<FieldSpec> fields = dict.fieldsOf(QStringLiteral("mmse"));
        ScaleAnswerSheet sheet(fields);
        FieldAnswer zero = e_selftest::sampleAnswerFor(fields.at(sheet.indexOf(QStringLiteral("score_01"))));
        check(zero.value.toDouble() == 0.0, QStringLiteral("S03 样例选择 0 分作为有效数值"));
        sheet.setAnswerAt(sheet.indexOf(QStringLiteral("score_01")), zero);
        FieldAnswer missing;
        missing.fieldCode = QStringLiteral("score_02");
        missing.collected = true;
        missing.state = AnswerState::NotTested;
        sheet.setAnswerAt(sheet.indexOf(QStringLiteral("score_02")), missing);
        QStringList errors;
        const QVector<ScaleResultRow> rows = ads::neuropsych::toResultRows(
            dict, QStringLiteral("mmse"), sheet, makeResponse(QStringLiteral("mmse")), &errors);
        bool zeroRow = false;
        bool missingRow = false;
        for (const ScaleResultRow &row : rows) {
            if (row.fieldCode == QLatin1String("score_01"))
                zeroRow = row.answerState == QLatin1String("answered") && row.valueJson == QLatin1String("0");
            if (row.fieldCode == QLatin1String("score_02"))
                missingRow = row.answerState == QLatin1String("not_tested")
                    && row.valueJson.isEmpty() && row.optionCode.isEmpty();
        }
        check(errors.isEmpty() && zeroRow && missingRow,
              QStringLiteral("S04 有效 0 分写 answered/0；未施测写 not_tested/NULL 行"),
              errors.join(QStringLiteral("；")));
    }
    {
        const QVector<FieldSpec> fields = dict.fieldsOf(QStringLiteral("vft"));
        ScaleAnswerSheet sheet(fields);
        FieldAnswer words;
        words.fieldCode = QStringLiteral("animals[seconds_01_15].words");
        words.collected = true;
        words.state = AnswerState::Answered;
        words.value = QJsonArray{QStringLiteral("狗"), QStringLiteral("猫"), QStringLiteral("狗")};
        sheet.setAnswerAt(sheet.indexOf(words.fieldCode), words);
        const QStringList errors = ads::neuropsych::validateSheetAnswers(
            dict, QStringLiteral("vft"), sheet, false);
        QStringList rowErrors;
        const QVector<ScaleResultRow> rows = ads::neuropsych::toResultRows(
            dict, QStringLiteral("vft"), sheet, makeResponse(QStringLiteral("vft")), &rowErrors);
        bool preserved = false;
        if (rows.size() == 1) {
            const QJsonArray parsed = QJsonDocument::fromJson(
                (QByteArrayLiteral("[") + rows.first().valueJson.toUtf8() + "]")).array()
                .first().toArray();
            preserved = parsed.size() == 3 && parsed.at(0).toString() == QStringLiteral("狗")
                && parsed.at(1).toString() == QStringLiteral("猫")
                && parsed.at(2).toString() == QStringLiteral("狗");
        }
        check(errors.isEmpty() && rowErrors.isEmpty() && preserved,
              QStringLiteral("S05 VFT 词语原答保留顺序与重复词"), errors.join(QStringLiteral("；")));
    }
    {
        const FieldSpec *spec = dict.field(QStringLiteral("avlt"), QStringLiteral("learning[n1].hits"));
        check(spec != nullptr, QStringLiteral("S06 找到 avlt 多选字段"));
        if (spec) {
            const QStringList options = spec->optionCodes();
            FieldAnswer unordered;
            unordered.fieldCode = spec->fieldCode;
            unordered.collected = true;
            unordered.state = AnswerState::Answered;
            unordered.value = QJsonArray{options.at(2), options.at(0)};
            const ValidationFeedback badOrder = validateAnswer(*spec, unordered);
            FieldAnswer sorted = unordered;
            sorted.value = QJsonArray{options.at(0), options.at(2)};
            const ValidationFeedback goodOrder = validateAnswer(*spec, sorted);
            FieldAnswer duplicate = sorted;
            duplicate.value = QJsonArray{options.at(0), options.at(0)};
            check(!badOrder.ok && goodOrder.ok && !validateAnswer(*spec, duplicate).ok,
                  QStringLiteral("S07 多选必须按字典顺序、不得重复"));
        }
    }
    {
        const FieldSpec *elapsed = dict.field(QStringLiteral("mocab"), QStringLiteral("timing.elapsed"));
        const FieldSpec *started = dict.field(QStringLiteral("mocab"), QStringLiteral("timing.started_at"));
        check(elapsed && started, QStringLiteral("S08 找到 mocab 计时字段"));
        if (elapsed && started) {
            FieldAnswer duration;
            duration.collected = true;
            duration.state = AnswerState::Answered;
            duration.value = QJsonValue(90.0);
            FieldAnswer negative = duration;
            negative.value = QJsonValue(-1.0);
            FieldAnswer fraction = duration;
            fraction.value = QJsonValue(1.5);
            FieldAnswer time;
            time.collected = true;
            time.state = AnswerState::Answered;
            time.value = QJsonValue(QStringLiteral("09:30:00"));
            FieldAnswer badTime;
            badTime.collected = true;
            badTime.state = AnswerState::Answered;
            badTime.value = QJsonValue(QStringLiteral("9:30"));
            check(validateAnswer(*elapsed, duration).ok
                      && !validateAnswer(*elapsed, negative).ok
                      && !validateAnswer(*elapsed, fraction).ok
                      && validateAnswer(*started, time).ok
                      && !validateAnswer(*started, badTime).ok,
                  QStringLiteral("S09 duration 为整数秒且非负，time 为 HH:mm:ss"));
        }
    }
    {
        const QVector<FieldSpec> fields = dict.fieldsOf(QStringLiteral("stt"));
        ScaleAnswerSheet sheet(fields);
        for (const QString &code : {QStringLiteral("a_test_elapsed"), QStringLiteral("b_test_elapsed"),
                                    QStringLiteral("a_practice_elapsed"), QStringLiteral("b_practice_elapsed")}) {
            FieldAnswer answer = e_selftest::sampleAnswerFor(fields.at(sheet.indexOf(code)));
            sheet.setAnswerAt(sheet.indexOf(code), answer);
        }
        QStringList errors;
        const QVector<ScaleResultRow> rows = ads::neuropsych::toResultRows(
            dict, QStringLiteral("stt"), sheet, makeResponse(QStringLiteral("stt")), &errors);
        QStringList rowFields;
        for (const ScaleResultRow &row : rows)
            rowFields.append(row.fieldCode);
        check(errors.isEmpty() && rows.size() == 2
                  && !rowFields.contains(QStringLiteral("a_practice_elapsed"))
                  && !rowFields.contains(QStringLiteral("b_practice_elapsed")),
              QStringLiteral("S10 STT 练习耗时仅本地，不写统一结果表（只写 2 个正式耗时）"),
              rowFields.join(QStringLiteral(",")));
    }

    // ---- MMSE 评分：30 题全部有效才汇总总分 ---------------------------------
    {
        const QVector<FieldSpec> fields = dict.fieldsOf(QStringLiteral("mmse"));
        ScaleAnswerSheet sheet(fields);
        double expected = 0.0;
        for (int item = 1; item <= 30; ++item) {
            const QString code = QStringLiteral("score_%1").arg(item, 2, 10, QLatin1Char('0'));
            const double value = (item % 2 == 0) ? 1.0 : 0.0;
            expected += value;
            FieldAnswer answer;
            answer.fieldCode = code;
            answer.collected = true;
            answer.state = AnswerState::Answered;
            answer.value = QJsonValue(value);
            sheet.setAnswerAt(sheet.indexOf(code), answer);
        }
        check(sheet.indexOf(QStringLiteral("total")) >= 0
                  && !sheet.answerAt(sheet.indexOf(QStringLiteral("total"))).collected,
              QStringLiteral("S11 MMSE 汇总前 total 未填写"));
        QString message;
        const bool scored = ads::neuropsych::recalculateDerived(QStringLiteral("mmse"), &sheet, &message);
        const int totalIndex = sheet.indexOf(QStringLiteral("total"));
        check(scored && sheet.answerAt(totalIndex).collected
                  && sheet.answerAt(totalIndex).state == AnswerState::Answered
                  && sheet.answerAt(totalIndex).value.toDouble() == expected,
              QStringLiteral("S12 MMSE 30 题有效作答后 total 自动等于得分和（%1）").arg(expected),
              message);
        check(ads::neuropsych::validateSheetForSubmit(
                  dict, QStringLiteral("mmse"), sheet, nullptr),
              QStringLiteral("S13 MMSE 自动汇总后可提交"));

        ScaleAnswerSheet incomplete(fields);
        for (int item = 1; item <= 29; ++item) {
            const QString code = QStringLiteral("score_%1").arg(item, 2, 10, QLatin1Char('0'));
            FieldAnswer answer = e_selftest::sampleAnswerFor(fields.at(incomplete.indexOf(code)));
            incomplete.setAnswerAt(incomplete.indexOf(code), answer);
        }
        check(!ads::neuropsych::recalculateDerived(QStringLiteral("mmse"), &incomplete, nullptr)
                  && !incomplete.answerAt(incomplete.indexOf(QStringLiteral("total"))).collected,
              QStringLiteral("S14 MMSE 未全部有效作答时不自动生成总分"));
    }

    // ---- 非法统一明细拒绝回读 -----------------------------------------------
    {
        const QVector<FieldSpec> fields = dict.fieldsOf(QStringLiteral("mmse"));
        ScaleAnswerSheet sheet(fields);
        sheet.setAnswerAt(sheet.indexOf(QStringLiteral("score_01")),
                          e_selftest::sampleAnswerFor(fields.at(sheet.indexOf(QStringLiteral("score_01")))));
        QVector<ads::ScaleResultRecord> records = ads::neuropsych::toResultRecords(
            dict, QStringLiteral("mmse"), sheet, makeResponse(QStringLiteral("mmse")), nullptr);
        check(records.size() == 1, QStringLiteral("S15 构造待破坏的统一明细"));
        QVector<ads::ScaleResultRecord> bad = records;
        bad[0].valueJson = QStringLiteral("{bad-json");
        QStringList errors;
        ScaleAnswerSheet restored;
        check(!ads::neuropsych::fromResultRecords(dict, QStringLiteral("mmse"), bad, &restored, &errors),
              QStringLiteral("S16 非法 JSON 值被回读拒绝"));
        bad = records;
        bad[0].purpose = QStringLiteral("derived");
        check(!ads::neuropsych::fromResultRecords(dict, QStringLiteral("mmse"), bad, &restored, &errors),
              QStringLiteral("S17 purpose 与字典不一致被拒绝"));
        bad = records;
        bad[0].fieldCode = QStringLiteral("no_such_field");
        check(!ads::neuropsych::fromResultRecords(dict, QStringLiteral("mmse"), bad, &restored, &errors),
              QStringLiteral("S18 未知字段被拒绝"));
    }

    // ---- 响应上下文校验 -----------------------------------------------------
    {
        ScaleResponseRow row;
        QStringList errors;
        check(!ads::neuropsych::makeResponseRow(dict, QStringLiteral("mmse"), QString(),
                                                QStringLiteral("P1"), QStringLiteral("R1"),
                                                QStringLiteral("2026-12-24"), 1, &row, &errors),
              QStringLiteral("S19 空 hospital_id 被拒绝"));
        check(!ads::neuropsych::makeResponseRow(dict, QStringLiteral("mmse"), QStringLiteral(" H1"),
                                                QStringLiteral("P1"), QStringLiteral("R1"),
                                                QStringLiteral("2026-12-24"), 1, &row, &errors),
              QStringLiteral("S20 带首尾空白的 hospital_id 被拒绝"));
        check(!ads::neuropsych::makeResponseRow(dict, QStringLiteral("mmse"), QStringLiteral("H1"),
                                                QStringLiteral("P1"), QStringLiteral("R1"),
                                                QStringLiteral("2026-02-30"), 1, &row, &errors),
              QStringLiteral("S21 非法评估日期被拒绝"));
        check(!ads::neuropsych::makeResponseRow(dict, QStringLiteral("mmse"), QStringLiteral("H1"),
                                                QStringLiteral("P1"), QStringLiteral("R1"),
                                                QStringLiteral("2026-12-24"), 0, &row, &errors),
              QStringLiteral("S22 revision<1 被拒绝"));
    }

    // ---- E-03 映射回填校验 -------------------------------------------------
    {
        QFile mappingFile(QString::fromUtf8(NEUROPSYCH_MAPPING));
        const bool opened = mappingFile.open(QIODevice::ReadOnly);
        check(opened, QStringLiteral("M01 打开 field_mapping.csv"));
        if (opened) {
            const QVector<QStringList> rows = FieldDictionary::parseCsv(mappingFile.readAll());
            mappingFile.close();
            check(rows.size() == 944, QStringLiteral("M02 field_mapping.csv 共 943 数据行 + 表头"),
                  QString::number(rows.size()));
            const QStringList header = rows.value(0);
            const int scaleAt = header.indexOf(QStringLiteral("scale_code"));
            const int fieldAt = header.indexOf(QStringLiteral("field_code"));
            const int labelAt = header.indexOf(QStringLiteral("field_label"));
            const int purposeAt = header.indexOf(QStringLiteral("purpose"));
            const int typeAt = header.indexOf(QStringLiteral("value_type"));
            const int coreAt = header.indexOf(QStringLiteral("core"));
            const int internalAt = header.indexOf(QStringLiteral("internal_code"));
            const int internalLabelAt = header.indexOf(QStringLiteral("internal_label"));
            const int noteAt = header.indexOf(QStringLiteral("note"));
            check(scaleAt >= 0 && fieldAt >= 0 && labelAt >= 0 && purposeAt >= 0 && typeAt >= 0
                      && coreAt >= 0 && internalAt >= 0 && internalLabelAt >= 0 && noteAt >= 0,
                  QStringLiteral("M03 映射表列齐全"));

            int eRows = 0;
            int blanks = 0;
            int pending = 0;
            int codeMismatch = 0;
            int labelMismatch = 0;
            int attrMismatch = 0;
            int essLegacy = 0;
            QSet<QString> mappingKeys;
            for (int i = 1; i < rows.size(); ++i) {
                const QStringList &r = rows.at(i);
                if (r.size() <= noteAt)
                    continue;
                const QString scale = r.at(scaleAt);
                if (!ads::neuropsych::isKnownScaleCode(scale))
                    continue;
                ++eRows;
                mappingKeys.insert(scale + QLatin1Char('\n') + r.at(fieldAt));
                if (r.at(internalAt).trimmed().isEmpty() || r.at(internalLabelAt).trimmed().isEmpty())
                    ++blanks;
                if (r.at(noteAt).contains(QStringLiteral("待实现")))
                    ++pending;
                const FieldSpec *spec = dict.field(scale, r.at(fieldAt));
                if (!spec)
                    continue;
                if (spec->purpose != r.at(purposeAt) || spec->valueType != r.at(typeAt)
                    || (spec->core ? QStringLiteral("1") : QStringLiteral("0")) != r.at(coreAt))
                    ++attrMismatch;
                if (scale == QLatin1String("ess")) {
                    if (r.at(internalAt).startsWith(QStringLiteral("ess_q")))
                        ++essLegacy;
                } else {
                    if (r.at(internalAt) != r.at(fieldAt))
                        ++codeMismatch;
                    if (r.at(internalLabelAt) != r.at(labelAt))
                        ++labelMismatch;
                }
            }
            check(eRows == 683, QStringLiteral("M04 E 侧映射行数 = 683"), QString::number(eRows));
            check(blanks == 0, QStringLiteral("M05 683 行 internal_code / internal_label 全部非空"),
                  QString::number(blanks));
            check(pending == 0, QStringLiteral("M06 E 侧映射不再含“待实现”标记"), QString::number(pending));
            check(codeMismatch == 0,
                  QStringLiteral("M07 16 个通用量表 internal_code=field_code；ESS 保留专用内码"),
                  QString::number(codeMismatch));
            check(labelMismatch == 0, QStringLiteral("M08 通用量表 internal_label=field_label"),
                  QString::number(labelMismatch));
            check(attrMismatch == 0, QStringLiteral("M09 purpose/value_type/core 与字段字典逐项一致"),
                  QString::number(attrMismatch));
            check(essLegacy == 8, QStringLiteral("M10 ESS 8 行保留专用适配层内码"),
                  QString::number(essLegacy));

            int dictionaryKeys = 0;
            bool allDictionaryFieldsMapped = true;
            for (const QString &scale : codes) {
                for (const FieldSpec &spec : dict.fieldsOf(scale)) {
                    ++dictionaryKeys;
                    if (!mappingKeys.contains(scale + QLatin1Char('\n') + spec.fieldCode))
                        allDictionaryFieldsMapped = false;
                }
            }
            check(dictionaryKeys == 683 && mappingKeys.size() == 683 && allDictionaryFieldsMapped,
                  QStringLiteral("M11 映射表与 fields.csv 的 E 侧字段集合完全一致（683/683）"));
        }
    }

    out() << "\n========================================\n";
    out() << QStringLiteral("E-02/E-03 适配层自测：通过 %1 项，失败 %2 项").arg(g_passed).arg(g_failed) << "\n";
    if (g_failed == 0) {
        out() << QStringLiteral("全部通过，退出码 0。") << "\n";
        return 0;
    }
    return 1;
}
