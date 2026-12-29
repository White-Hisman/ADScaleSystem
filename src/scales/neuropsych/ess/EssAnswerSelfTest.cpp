#include "EssAnswerAdapter.h"

#include <QCoreApplication>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QTextStream>

#include <algorithm>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#ifndef ESS_CASES
#define ESS_CASES "tests/data/ess_cases.json"
#endif

#ifndef ESS_FIELDS
#define ESS_FIELDS "resources/dict/fields.csv"
#endif

namespace {

struct Outcome
{
    QString name;
    QString actual;
    QStringList failures;

    bool ok() const { return failures.isEmpty(); }
};

void check(Outcome &outcome, bool condition, const QString &message)
{
    if (!condition)
        outcome.failures.append(message);
}

bool parseAnswerValue(const QJsonValue &value, int *code, QString *error)
{
    if (value.isDouble()) {
        const int number = value.toInt(-99);
        if (number < 0 || number > 3) {
            if (error)
                *error = QStringLiteral("答案 %1 超出 0–3").arg(number);
            return false;
        }
        *code = number;
        return true;
    }

    if (value.isString()) {
        const QString text = value.toString();
        if (text == QLatin1String("unfilled")) {
            *code = -1;
            return true;
        }
        if (text == QLatin1String("na")) {
            *code = -2;
            return true;
        }
        if (text == QLatin1String("not_examined")) {
            *code = -3;
            return true;
        }
        if (error)
            *error = QStringLiteral("未知答案文本“%1”").arg(text);
        return false;
    }

    if (error)
        *error = QStringLiteral("答案必须是 0–3 或 unfilled/na/not_examined");
    return false;
}

QString expectedAnswerState(int code)
{
    if (code >= 0)
        return QStringLiteral("answered");
    if (code == -2)
        return QStringLiteral("not_applicable");
    if (code == -3)
        return QStringLiteral("not_tested");
    return QString();
}

Outcome runCase(const QJsonObject &object, const FieldDictionary &dictionary)
{
    Outcome outcome;
    outcome.name = object.value(QStringLiteral("id")).toString();

    const QJsonArray answers = object.value(QStringLiteral("answers")).toArray();
    if (answers.size() != ads::ess::kItemCount) {
        outcome.failures.append(QStringLiteral("answers 数量为 %1，应为 %2")
                                    .arg(answers.size())
                                    .arg(ads::ess::kItemCount));
        return outcome;
    }

    ads::ess::Record record;
    record.patientId = QStringLiteral("P-%1").arg(outcome.name);
    int unfilledCount = 0;
    for (int index = 0; index < ads::ess::kItemCount; ++index) {
        int code = -1;
        QString error;
        if (!parseAnswerValue(answers.at(index), &code, &error)) {
            outcome.failures.append(QStringLiteral("第 %1 题：%2").arg(index + 1).arg(error));
            return outcome;
        }
        record.answers[index] = ads::ess::answerFromCode(code);
        if (record.answers[index].status == ads::AnswerStatus::Unfilled)
            ++unfilledCount;
    }

    const int validCount = record.validCount();
    const int totalScore = record.totalScore();
    const QStringList submitErrors = ads::ess::validateForSubmit(record);
    const bool submitOk = submitErrors.isEmpty();
    const QJsonObject expect = object.value(QStringLiteral("expect")).toObject();

    check(outcome, validCount == expect.value(QStringLiteral("validCount")).toInt(),
          QStringLiteral("validCount 实际 %1，期望 %2")
              .arg(validCount)
              .arg(expect.value(QStringLiteral("validCount")).toInt()));
    check(outcome, totalScore == expect.value(QStringLiteral("totalScore")).toInt(),
          QStringLiteral("totalScore 实际 %1，期望 %2")
              .arg(totalScore)
              .arg(expect.value(QStringLiteral("totalScore")).toInt()));
    check(outcome, submitOk == expect.value(QStringLiteral("submitOk")).toBool(),
          QStringLiteral("submitOk 实际 %1，期望 %2")
              .arg(submitOk ? QStringLiteral("true") : QStringLiteral("false"))
              .arg(expect.value(QStringLiteral("submitOk")).toBool()
                       ? QStringLiteral("true") : QStringLiteral("false")));

    const QString joinedErrors = submitErrors.join(QStringLiteral("；"));
    const QJsonArray expectedErrors = expect.value(QStringLiteral("errors")).toArray();
    for (const QJsonValue &expectedError : expectedErrors) {
        const QString keyword = expectedError.toString();
        check(outcome, joinedErrors.contains(keyword),
              QStringLiteral("提交错误缺少关键字“%1”，实际：%2").arg(keyword, joinedErrors));
    }

    ScaleAnswerSheet sheet;
    QStringList adapterErrors;
    const bool sheetOk = ads::ess::toAnswerSheet(record, dictionary, &sheet, &adapterErrors);
    check(outcome, sheetOk,
          QStringLiteral("toAnswerSheet 失败：%1").arg(adapterErrors.join(QStringLiteral("；"))));
    if (!sheetOk)
        return outcome;

    check(outcome, sheet.count() == ads::ess::kItemCount,
          QStringLiteral("答卷字段数 %1，应为 %2").arg(sheet.count()).arg(ads::ess::kItemCount));
    check(outcome, sheet.answeredCount() == validCount,
          QStringLiteral("answeredCount 实际 %1，期望 %2").arg(sheet.answeredCount()).arg(validCount));
    check(outcome, sheet.explicitMissingCount() == ads::ess::kItemCount - validCount - unfilledCount,
          QStringLiteral("explicitMissingCount 实际 %1，期望 %2")
              .arg(sheet.explicitMissingCount())
              .arg(ads::ess::kItemCount - validCount - unfilledCount));
    check(outcome, sheet.untouchedCount() == unfilledCount,
          QStringLiteral("untouchedCount 实际 %1，期望 %2")
              .arg(sheet.untouchedCount())
              .arg(unfilledCount));

    ScaleResponseRow response;
    QStringList responseErrors;
    const bool responseOk = ads::ess::makeResponseRow(record,
                                                     QStringLiteral("H-ESS-001"),
                                                     QStringLiteral("R-%1").arg(outcome.name),
                                                     QStringLiteral("2026-12-23"),
                                                     1,
                                                     &response,
                                                     &responseErrors);
    check(outcome, responseOk,
          QStringLiteral("makeResponseRow 失败：%1").arg(responseErrors.join(QStringLiteral("；"))));
    if (!responseOk)
        return outcome;

    QStringList rowErrors;
    const QVector<ScaleResultRow> rows = ads::ess::toResultRows(record, dictionary, response, &rowErrors);
    check(outcome, rowErrors.isEmpty(),
          QStringLiteral("toResultRows 错误：%1").arg(rowErrors.join(QStringLiteral("；"))));
    check(outcome, rows.size() == ads::ess::kItemCount - unfilledCount,
          QStringLiteral("结果行数 %1，期望 %2")
              .arg(rows.size())
              .arg(ads::ess::kItemCount - unfilledCount));

    QHash<QString, ScaleResultRow> rowsByField;
    for (const ScaleResultRow &row : rows)
        rowsByField.insert(row.fieldCode, row);

    for (int index = 0; index < ads::ess::kItemCount; ++index) {
        const QString fieldCode = ads::ess::fieldCodeForIndex(index);
        const ads::ess::ItemAnswer &item = record.answers[index];
        const bool hasRow = rowsByField.contains(fieldCode);

        if (item.status == ads::AnswerStatus::Unfilled) {
            check(outcome, !hasRow,
                  QStringLiteral("%1 未填写却生成了结果行").arg(fieldCode));
            continue;
        }

        check(outcome, hasRow, QStringLiteral("%1 缺少结果行").arg(fieldCode));
        if (!hasRow)
            continue;

        const ScaleResultRow row = rowsByField.value(fieldCode);
        check(outcome, row.hospitalId == response.hospitalId,
              QStringLiteral("%1 hospitalId 不一致").arg(fieldCode));
        check(outcome, row.responseId == response.responseId,
              QStringLiteral("%1 responseId 不一致").arg(fieldCode));
        check(outcome, row.purpose == QLatin1String("response"),
              QStringLiteral("%1 purpose 实际“%2”").arg(fieldCode, row.purpose));
        check(outcome, row.valueType == QLatin1String("choice"),
              QStringLiteral("%1 valueType 实际“%2”").arg(fieldCode, row.valueType));
        check(outcome, row.occurrenceKey == QLatin1String("default"),
              QStringLiteral("%1 occurrenceKey 实际“%2”").arg(fieldCode, row.occurrenceKey));
        check(outcome, row.optionCode.isEmpty(),
              QStringLiteral("%1 optionCode 应为空，实际“%2”").arg(fieldCode, row.optionCode));
        check(outcome, row.answerState == expectedAnswerState(ads::ess::codeFromAnswer(item)),
              QStringLiteral("%1 answer_state 实际“%2”，期望“%3”")
                  .arg(fieldCode, row.answerState,
                       expectedAnswerState(ads::ess::codeFromAnswer(item))));

        if (item.status == ads::AnswerStatus::Valid) {
            const QString expectedJson = QStringLiteral("\"%1\"").arg(item.score);
            check(outcome, row.valueJson == expectedJson,
                  QStringLiteral("%1 valueJson 实际“%2”，期望“%3”")
                      .arg(fieldCode, row.valueJson, expectedJson));
        } else {
            check(outcome, row.valueIsNull(),
                  QStringLiteral("%1 缺失状态应写 NULL，实际“%2”").arg(fieldCode, row.valueJson));
        }
    }

    ads::ess::Record restored;
    QStringList restoreErrors;
    const bool restoreOk = ads::ess::fromAnswerSheet(sheet, &restored, &restoreErrors);
    check(outcome, restoreOk,
          QStringLiteral("fromAnswerSheet 失败：%1").arg(restoreErrors.join(QStringLiteral("；"))));
    if (restoreOk) {
        for (int index = 0; index < ads::ess::kItemCount; ++index) {
            check(outcome, restored.answers[index].status == record.answers[index].status,
                  QStringLiteral("往返转换第 %1 题状态不一致").arg(index + 1));
            if (record.answers[index].status == ads::AnswerStatus::Valid) {
                check(outcome, restored.answers[index].score == record.answers[index].score,
                      QStringLiteral("往返转换第 %1 题分值不一致").arg(index + 1));
            }
        }
    }

    outcome.actual = QStringLiteral("validCount=%1 totalScore=%2 rows=%3 submitOk=%4")
                         .arg(validCount)
                         .arg(totalScore)
                         .arg(rows.size())
                         .arg(submitOk ? QStringLiteral("true") : QStringLiteral("false"));
    return outcome;
}

QVector<Outcome> runExtraTests(const FieldDictionary &dictionary)
{
    QVector<Outcome> outcomes;

    {
        Outcome outcome;
        outcome.name = QStringLiteral("ESS-AD-06 非法选项码");
        ads::ess::Record record;
        record.patientId = QStringLiteral("P-ESS-AD-06");
        for (ads::ess::ItemAnswer &answer : record.answers) {
            answer.status = ads::AnswerStatus::Valid;
            answer.score = 0;
        }

        ScaleAnswerSheet sheet;
        QStringList errors;
        if (!ads::ess::toAnswerSheet(record, dictionary, &sheet, &errors)) {
            check(outcome, false, QStringLiteral("准备答卷失败：%1").arg(errors.join(QStringLiteral("；"))));
            outcomes.append(outcome);
        } else {
            const int index = sheet.indexOf(ads::ess::fieldCodeForIndex(0));
            FieldAnswer bad = sheet.answerAt(index);
            bad.value = QJsonValue(QStringLiteral("4"));
            bad.state = AnswerState::Answered;
            bad.optionCode.clear();
            bad.collected = true;
            sheet.setAnswerAt(index, bad);

            ads::ess::Record restored;
            QStringList restoreErrors;
            const bool ok = ads::ess::fromAnswerSheet(sheet, &restored, &restoreErrors);
            check(outcome, !ok, QStringLiteral("非法选项码 \"4\" 不应转换成功"));
            check(outcome, restoreErrors.join(QStringLiteral("；")).contains(QStringLiteral("不是字典中的选项码")),
                  QStringLiteral("错误信息未指出非法选项码：%1").arg(restoreErrors.join(QStringLiteral("；"))));
            outcome.actual = QStringLiteral("rejected=%1 error=%2")
                                 .arg(!ok ? QStringLiteral("true") : QStringLiteral("false"))
                                 .arg(restoreErrors.join(QStringLiteral("；")));
            outcomes.append(outcome);
        }
    }

    {
        Outcome outcome;
        outcome.name = QStringLiteral("ESS-AD-07 单题往返");
        ads::ess::Record record;
        record.patientId = QStringLiteral("P-ESS-AD-07");
        record.answers[0] = ads::ess::answerFromCode(0);
        record.answers[1] = ads::ess::answerFromCode(3);
        record.answers[2] = ads::ess::answerFromCode(-2);
        record.answers[3] = ads::ess::answerFromCode(-3);

        for (int index = 0; index < ads::ess::kItemCount; ++index) {
            const FieldAnswer answer = ads::ess::toFieldAnswer(index, record.answers[index]);
            ads::ess::ItemAnswer restored;
            QString error;
            const bool ok = ads::ess::fromFieldAnswer(answer, index, &restored, &error);
            check(outcome, ok, QStringLiteral("第 %1 题往返失败：%2").arg(index + 1).arg(error));
            if (ok) {
                check(outcome, restored.status == record.answers[index].status,
                      QStringLiteral("第 %1 题状态不一致").arg(index + 1));
                if (record.answers[index].status == ads::AnswerStatus::Valid) {
                    check(outcome, restored.score == record.answers[index].score,
                          QStringLiteral("第 %1 题分值不一致").arg(index + 1));
                }
            }
        }

        FieldAnswer invalid;
        invalid.fieldCode = ads::ess::fieldCodeForIndex(0);
        invalid.collected = true;
        invalid.state = AnswerState::Answered;
        invalid.value = QJsonValue(QStringLiteral("9"));
        ads::ess::ItemAnswer ignored;
        QString invalidError;
        const bool invalidOk = ads::ess::fromFieldAnswer(invalid, 0, &ignored, &invalidError);
        check(outcome, !invalidOk, QStringLiteral("非法选项码 \"9\" 不应通过单题转换"));
        check(outcome, invalidError.contains(QStringLiteral("无效")),
              QStringLiteral("单题非法选项码错误信息不明确：%1").arg(invalidError));
        outcome.actual = QStringLiteral("roundTrip=true invalidRejected=%1")
                             .arg(!invalidOk ? QStringLiteral("true") : QStringLiteral("false"));
        outcomes.append(outcome);
    }

    {
        Outcome outcome;
        outcome.name = QStringLiteral("ESS-AD-08 字段反序");
        ads::ess::Record record;
        record.patientId = QStringLiteral("P-ESS-AD-08");
        for (int index = 0; index < ads::ess::kItemCount; ++index)
            record.answers[index] = ads::ess::answerFromCode(index % 4);

        QVector<FieldSpec> fields = dictionary.fieldsOf(ads::ess::canonicalScaleCode());
        std::reverse(fields.begin(), fields.end());
        ScaleAnswerSheet sheet(fields);
        for (int index = 0; index < ads::ess::kItemCount; ++index) {
            const int fieldIndex = sheet.indexOf(ads::ess::fieldCodeForIndex(index));
            check(outcome, fieldIndex >= 0,
                  QStringLiteral("反序答卷缺少 %1").arg(ads::ess::fieldCodeForIndex(index)));
            if (fieldIndex >= 0)
                sheet.setAnswerAt(fieldIndex, ads::ess::toFieldAnswer(index, record.answers[index]));
        }

        ads::ess::Record restored;
        QStringList errors;
        const bool ok = ads::ess::fromAnswerSheet(sheet, &restored, &errors);
        check(outcome, ok, QStringLiteral("反序答卷转换失败：%1").arg(errors.join(QStringLiteral("；"))));
        if (ok) {
            for (int index = 0; index < ads::ess::kItemCount; ++index) {
                check(outcome, restored.answers[index].status == record.answers[index].status,
                      QStringLiteral("反序第 %1 题状态不一致").arg(index + 1));
                if (record.answers[index].status == ads::AnswerStatus::Valid) {
                    check(outcome, restored.answers[index].score == record.answers[index].score,
                          QStringLiteral("反序第 %1 题分值不一致").arg(index + 1));
                }
            }
        }
        outcome.actual = QStringLiteral("reversedFields=%1").arg(ok ? QStringLiteral("true") : QStringLiteral("false"));
        outcomes.append(outcome);
    }

    {
        Outcome outcome;
        outcome.name = QStringLiteral("ESS-AD-09 响应上下文缺失");
        ads::ess::Record record;
        record.patientId = QStringLiteral("P-ESS-AD-09");
        ScaleResponseRow response;
        QStringList errors;
        const bool missingHospital = ads::ess::makeResponseRow(record,
                                                               QString(),
                                                               QStringLiteral("R-1"),
                                                               QStringLiteral("2026-12-23"),
                                                               1,
                                                               &response,
                                                               &errors);
        check(outcome, !missingHospital, QStringLiteral("hospitalId 为空不应成功"));
        check(outcome, errors.join(QStringLiteral("；")).contains(QStringLiteral("hospitalId")),
              QStringLiteral("缺少 hospitalId 错误信息：%1").arg(errors.join(QStringLiteral("；"))));

        errors.clear();
        const bool missingRevision = ads::ess::makeResponseRow(record,
                                                               QStringLiteral("H-1"),
                                                               QStringLiteral("R-1"),
                                                               QStringLiteral("2026-12-23"),
                                                               0,
                                                               &response,
                                                               &errors);
        check(outcome, !missingRevision, QStringLiteral("revision=0 不应成功"));
        check(outcome, errors.join(QStringLiteral("；")).contains(QStringLiteral("revision")),
              QStringLiteral("缺少 revision 错误信息：%1").arg(errors.join(QStringLiteral("；"))));
        outcome.actual = QStringLiteral("missingHospitalRejected=%1 invalidRevisionRejected=%2")
                             .arg(!missingHospital ? QStringLiteral("true") : QStringLiteral("false"))
                             .arg(!missingRevision ? QStringLiteral("true") : QStringLiteral("false"));
        outcomes.append(outcome);
    }

    return outcomes;
}

bool loadJson(const QString &path, QJsonDocument *document, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("无法打开用例文件 %1：%2").arg(path, file.errorString());
        return false;
    }

    QJsonParseError parseError;
    *document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error) {
            *error = QStringLiteral("JSON 解析失败（偏移 %1）：%2")
                         .arg(parseError.offset)
                         .arg(parseError.errorString());
        }
        return false;
    }
    return true;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication application(argc, argv);

#ifdef Q_OS_WIN
    SetConsoleOutputCP(CP_UTF8);
#endif
    QTextStream out(stdout);
    out.setEncoding(QStringConverter::Utf8);

    FieldDictionary dictionary;
    QString dictionaryError;
    if (!dictionary.loadFromFile(QStringLiteral(ESS_FIELDS), &dictionaryError)) {
        out << QStringLiteral("字典加载失败：%1\n").arg(dictionaryError);
        return 2;
    }

    QJsonDocument document;
    QString jsonError;
    if (!loadJson(QStringLiteral(ESS_CASES), &document, &jsonError)) {
        out << jsonError << QLatin1Char('\n');
        return 2;
    }
    if (!document.isObject()) {
        out << QStringLiteral("用例文件根节点不是对象\n");
        return 2;
    }

    const QJsonArray cases = document.object().value(QStringLiteral("cases")).toArray();
    if (cases.isEmpty()) {
        out << QStringLiteral("用例文件没有 cases\n");
        return 2;
    }

    QVector<Outcome> outcomes;
    for (const QJsonValue &value : cases) {
        if (!value.isObject()) {
            Outcome outcome;
            outcome.name = QStringLiteral("INVALID-CASE");
            outcome.failures.append(QStringLiteral("cases 中存在非对象项"));
            outcomes.append(outcome);
            continue;
        }
        outcomes.append(runCase(value.toObject(), dictionary));
    }
    outcomes.append(runExtraTests(dictionary));

    int passed = 0;
    for (const Outcome &outcome : outcomes) {
        const bool ok = outcome.ok();
        if (ok)
            ++passed;
        out << QStringLiteral("%1 %2  %3\n")
                   .arg(outcome.name,
                        ok ? QStringLiteral("PASS") : QStringLiteral("FAIL"),
                        outcome.actual);
        for (const QString &failure : outcome.failures)
            out << QStringLiteral("    - %1\n").arg(failure);
    }

    out << QStringLiteral("合计 %1 例：通过 %2 例，失败 %3 例\n")
               .arg(outcomes.size())
               .arg(passed)
               .arg(outcomes.size() - passed);
    out.flush();

    return passed == outcomes.size() ? 0 : 1;
}
