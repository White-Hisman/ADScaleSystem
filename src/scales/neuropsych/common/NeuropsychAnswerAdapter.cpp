#include "NeuropsychAnswerAdapter.h"

#include "NeuropsychScaleCatalog.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QSet>

namespace ads {
namespace neuropsych {
namespace {

void appendError(QStringList *errors, const QString &message)
{
    if (errors)
        errors->append(message);
}

bool checkResponseContext(const ScaleResponseRow &response, QStringList *errors)
{
    bool ok = true;
    auto fail = [&](const QString &message) {
        appendError(errors, message);
        ok = false;
    };

    if (!isKnownScaleCode(response.scaleCode))
        fail(QStringLiteral("scale_code“%1”不在 E 侧 17 个公共编码内").arg(response.scaleCode));
    if (response.hospitalId.isEmpty() || response.hospitalId.trimmed() != response.hospitalId
        || response.hospitalId.size() > 96)
        fail(QStringLiteral("hospital_id 须为 1–96 字符且首尾无空白"));
    if (response.responseId.isEmpty() || response.responseId.trimmed() != response.responseId
        || response.responseId.size() > 128)
        fail(QStringLiteral("response_id 须为 1–128 字符且首尾无空白"));
    if (response.patientId.isEmpty() || response.patientId.trimmed() != response.patientId
        || response.patientId.size() > 128)
        fail(QStringLiteral("patient_id 须为 1–128 字符且首尾无空白"));
    if (response.assessmentDate.trimmed().isEmpty()
        || !QDate::fromString(response.assessmentDate, QStringLiteral("yyyy-MM-dd")).isValid())
        fail(QStringLiteral("assessment_date 须为合法日期 YYYY-MM-DD"));
    if (response.revision < 1)
        fail(QStringLiteral("revision 必须大于等于 1"));
    return ok;
}

QString fieldPrefix(const QString &fieldCode)
{
    return QStringLiteral("字段 %1：").arg(fieldCode);
}

} // namespace

QVector<FieldSpec> writableFieldsForScale(const FieldDictionary &dictionary,
                                          const QString &scaleCode)
{
    QVector<FieldSpec> out;
    const QVector<FieldSpec> fields = dictionary.fieldsOf(scaleCode);
    out.reserve(fields.size());
    for (const FieldSpec &spec : fields) {
        if (!isLocalOnlyField(scaleCode, spec.fieldCode))
            out.append(spec);
    }
    return out;
}

bool makeResponseRow(const FieldDictionary &dictionary,
                     const QString &scaleCode,
                     const QString &hospitalId,
                     const QString &patientId,
                     const QString &responseId,
                     const QString &assessmentDate,
                     int revision,
                     ScaleResponseRow *response,
                     QStringList *errors)
{
    if (!response) {
        appendError(errors, QStringLiteral("输出参数 response 为空"));
        return false;
    }
    if (!isKnownScaleCode(scaleCode) || dictionary.fieldsOf(scaleCode).isEmpty()) {
        appendError(errors, QStringLiteral("字典中没有 E 侧量表“%1”").arg(scaleCode));
        return false;
    }

    ScaleResponseRow built;
    built.hospitalId = hospitalId;
    built.responseId = responseId;
    built.patientId = patientId;
    built.scaleCode = scaleCode;
    built.assessmentDate = assessmentDate;
    built.revision = revision;
    if (!checkResponseContext(built, errors))
        return false;

    *response = built;
    return true;
}

QStringList validateSheetAnswers(const FieldDictionary &dictionary,
                                 const QString &scaleCode,
                                 const ScaleAnswerSheet &sheet,
                                 bool requireCore)
{
    QStringList errors;
    const QVector<FieldSpec> expected = dictionary.fieldsOf(scaleCode);
    if (expected.isEmpty()) {
        errors.append(QStringLiteral("字典中没有量表“%1”").arg(scaleCode));
        return errors;
    }

    for (int index = 0; index < sheet.count(); ++index) {
        const FieldSpec &spec = sheet.specAt(index);
        const FieldSpec *dictSpec = dictionary.field(scaleCode, spec.fieldCode);
        if (!dictSpec) {
            errors.append(fieldPrefix(spec.fieldCode) + QStringLiteral("不是字典中的公共字段"));
            continue;
        }
        if (dictSpec->valueType != spec.valueType || dictSpec->purpose != spec.purpose) {
            errors.append(fieldPrefix(spec.fieldCode) + QStringLiteral("字段定义与字典不一致"));
            continue;
        }
        const ValidationFeedback feedback = validateAnswer(*dictSpec, sheet.answerAt(index));
        if (!feedback.ok)
            errors.append(fieldPrefix(spec.fieldCode) + feedback.message);
    }

    // 确认字典中的字段都进入了答卷，避免只构造了部分字段的答卷被误提。
    for (const FieldSpec &spec : expected) {
        if (sheet.indexOf(spec.fieldCode) < 0) {
            errors.append(QStringLiteral("答卷缺少字典字段“%1”").arg(spec.fieldCode));
        }
    }

    if (requireCore) {
        bool hasCore = false;
        QStringList coreCandidates;
        for (const FieldSpec &spec : expected) {
            if (!spec.core || isLocalOnlyField(scaleCode, spec.fieldCode))
                continue;
            coreCandidates.append(spec.fieldCode);
            const int index = sheet.indexOf(spec.fieldCode);
            if (index >= 0 && sheet.answerAt(index).collected) {
                hasCore = true;
                break;
            }
        }
        if (!hasCore) {
            errors.append(QStringLiteral("缺少 core=1 字段：每份答卷至少写入 %1 中一项")
                              .arg(coreCandidates.join(QStringLiteral("、"))));
        }
    }

    return errors;
}

bool validateSheetForSubmit(const FieldDictionary &dictionary,
                            const QString &scaleCode,
                            const ScaleAnswerSheet &sheet,
                            QStringList *errors)
{
    const QStringList found = validateSheetAnswers(dictionary, scaleCode, sheet, true);
    if (errors)
        errors->append(found);
    return found.isEmpty();
}

QVector<ScaleResultRow> toResultRows(const FieldDictionary &dictionary,
                                     const QString &scaleCode,
                                     const ScaleAnswerSheet &sheet,
                                     const ScaleResponseRow &response,
                                     QStringList *errors)
{
    if (response.scaleCode != scaleCode) {
        appendError(errors, QStringLiteral("响应头 scale_code“%1”与页面量表“%2”不一致")
                                .arg(response.scaleCode, scaleCode));
        return {};
    }
    if (!checkResponseContext(response, errors))
        return {};

    const QStringList validationErrors = validateSheetAnswers(dictionary, scaleCode, sheet, false);
    if (!validationErrors.isEmpty()) {
        if (errors)
            errors->append(validationErrors);
        return {};
    }

    const QVector<ScaleResultRow> allRows = sheet.resultRows(response);
    QVector<ScaleResultRow> rows;
    rows.reserve(allRows.size());
    for (const ScaleResultRow &row : allRows) {
        if (isLocalOnlyField(scaleCode, row.fieldCode))
            continue;
        rows.append(row);
    }
    return rows;
}

QVector<ScaleResultRecord> toResultRecords(const FieldDictionary &dictionary,
                                           const QString &scaleCode,
                                           const ScaleAnswerSheet &sheet,
                                           const ScaleResponseRow &response,
                                           QStringList *errors)
{
    const QVector<ScaleResultRow> rows = toResultRows(dictionary, scaleCode, sheet, response, errors);
    QVector<ScaleResultRecord> records;
    records.reserve(rows.size());
    for (const ScaleResultRow &row : rows) {
        ScaleResultRecord record;
        record.hospitalId = row.hospitalId;
        record.responseId = row.responseId;
        record.fieldCode = row.fieldCode;
        record.occurrenceKey = row.occurrenceKey;
        record.purpose = row.purpose;
        record.valueType = row.valueType;
        record.valueJson = row.valueJson;
        record.answerState = row.answerState;
        record.optionCode = row.optionCode;
        records.append(record);
    }
    return records;
}

bool fromResultRecords(const FieldDictionary &dictionary,
                       const QString &scaleCode,
                       const QVector<ScaleResultRecord> &records,
                       ScaleAnswerSheet *sheet,
                       QStringList *errors)
{
    if (!sheet) {
        appendError(errors, QStringLiteral("输出参数 sheet 为空"));
        return false;
    }
    const QVector<FieldSpec> fields = dictionary.fieldsOf(scaleCode);
    if (fields.isEmpty()) {
        appendError(errors, QStringLiteral("字典中没有量表“%1”").arg(scaleCode));
        return false;
    }

    ScaleAnswerSheet built(fields);
    QSet<QString> seen;
    bool ok = true;
    auto fail = [&](const QString &message) {
        appendError(errors, message);
        ok = false;
    };

    for (const ScaleResultRecord &record : records) {
        const FieldSpec *spec = dictionary.field(scaleCode, record.fieldCode);
        if (!spec) {
            fail(QStringLiteral("统一明细含未知字段“%1”").arg(record.fieldCode));
            continue;
        }
        if (isLocalOnlyField(scaleCode, record.fieldCode)) {
            fail(fieldPrefix(record.fieldCode) + QStringLiteral("仅本地记录，不应出现在统一结果明细中"));
            continue;
        }
        if (!record.occurrenceKey.isEmpty() && record.occurrenceKey != QLatin1String("default")) {
            fail(fieldPrefix(record.fieldCode) + QStringLiteral("E 字段路径已含实例序号，occurrence_key 应为 default"));
            continue;
        }
        const QString seenKey = record.fieldCode + QLatin1Char('\n')
            + (record.occurrenceKey.isEmpty() ? QStringLiteral("default") : record.occurrenceKey);
        if (seen.contains(seenKey)) {
            fail(fieldPrefix(record.fieldCode) + QStringLiteral("重复明细行"));
            continue;
        }
        seen.insert(seenKey);

        if (record.purpose != spec->purpose)
            fail(fieldPrefix(record.fieldCode) + QStringLiteral("purpose 与字典不一致"));
        if (record.valueType != spec->valueType)
            fail(fieldPrefix(record.fieldCode) + QStringLiteral("value_type 与字典不一致"));

        AnswerState state = AnswerState::Answered;
        if (!parseAnswerState(record.answerState, &state)) {
            fail(fieldPrefix(record.fieldCode) + QStringLiteral("answer_state“%1”不是公共 13 态")
                                                    .arg(record.answerState));
            continue;
        }

        FieldAnswer answer;
        answer.fieldCode = record.fieldCode;
        answer.occurrenceKey = record.occurrenceKey.isEmpty()
            ? QStringLiteral("default")
            : record.occurrenceKey;
        answer.collected = true;
        answer.state = state;
        answer.optionCode = record.optionCode;

        if (state == AnswerState::Answered) {
            if (record.valueJson.isEmpty()) {
                fail(fieldPrefix(record.fieldCode) + QStringLiteral("answered 必须带 JSON 值"));
                continue;
            }
            // QJsonDocument 的顶层只能是 object/array；用单元素数组包一层，
            // 就能同时解析字符串、数字、数组与 null。
            QJsonParseError parseError;
            const QByteArray wrapped = QByteArrayLiteral("[") + record.valueJson.toUtf8() + QByteArrayLiteral("]");
            const QJsonDocument doc = QJsonDocument::fromJson(wrapped, &parseError);
            if (parseError.error != QJsonParseError::NoError || !doc.isArray()
                || doc.array().size() != 1) {
                fail(fieldPrefix(record.fieldCode) + QStringLiteral("value 不是合法 JSON：")
                                                        + parseError.errorString());
                continue;
            }
            answer.value = doc.array().at(0);
        } else {
            if (!record.valueJson.isEmpty()) {
                fail(fieldPrefix(record.fieldCode) + QStringLiteral("缺失状态的 value 必须为 SQL NULL"));
                continue;
            }
            answer.value = QJsonValue();
        }

        const ValidationFeedback feedback = validateAnswer(*spec, answer);
        if (!feedback.ok) {
            fail(fieldPrefix(record.fieldCode) + feedback.message);
            continue;
        }

        const int index = built.indexOf(record.fieldCode);
        if (index < 0) {
            fail(fieldPrefix(record.fieldCode) + QStringLiteral("不在量表字段内"));
            continue;
        }
        built.setAnswerAt(index, answer);
    }

    if (ok)
        *sheet = built;
    return ok;
}

} // namespace neuropsych
} // namespace ads
