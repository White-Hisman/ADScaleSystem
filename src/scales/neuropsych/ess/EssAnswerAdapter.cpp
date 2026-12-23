#include "EssAnswerAdapter.h"

#include <QJsonValue>

namespace ads {
namespace ess {
namespace {

const char *const kCanonicalFieldCodes[kItemCount] = {
    "situations[q1].response",
    "situations[q2].response",
    "situations[q3].response",
    "situations[q4].response",
    "situations[q5].response",
    "situations[q6].response",
    "situations[q7].response",
    "situations[q8].response"
};

//! 仅用于兼容 docs/system-design 与 tests/data 中的本地字段名。
const char *const kLegacyFieldCodes[kItemCount] = {
    "ess_q1_sitting_read",
    "ess_q2_watching_tv",
    "ess_q3_sitting_public",
    "ess_q4_car_passenger",
    "ess_q5_lying_afternoon",
    "ess_q6_sitting_talking",
    "ess_q7_sitting_after_lunch",
    "ess_q8_car_stopped"
};

void appendError(QStringList *errors, const QString &message)
{
    if (errors)
        errors->append(message);
}

QString itemPrefix(int index)
{
    return QStringLiteral("第 %1 题：").arg(index + 1);
}

bool isValidResponseContext(const ScaleResponseRow &response, QStringList *errors)
{
    bool ok = true;
    if (response.hospitalId.trimmed().isEmpty()) {
        appendError(errors, QStringLiteral("hospitalId 不能为空"));
        ok = false;
    }
    if (response.responseId.trimmed().isEmpty()) {
        appendError(errors, QStringLiteral("responseId 不能为空"));
        ok = false;
    }
    if (response.assessmentDate.trimmed().isEmpty()) {
        appendError(errors, QStringLiteral("assessmentDate 不能为空"));
        ok = false;
    }
    if (response.revision < 1) {
        appendError(errors, QStringLiteral("revision 必须大于等于 1"));
        ok = false;
    }
    return ok;
}

} // namespace

QString canonicalScaleCode()
{
    return QStringLiteral("ess");
}

QString fieldCodeForIndex(int index)
{
    if (index < 0 || index >= kItemCount)
        return QString();
    return QString::fromLatin1(kCanonicalFieldCodes[index]);
}

int indexForFieldCode(const QString &fieldCode)
{
    for (int index = 0; index < kItemCount; ++index) {
        if (fieldCode == QLatin1String(kCanonicalFieldCodes[index])
            || fieldCode == QLatin1String(kLegacyFieldCodes[index])) {
            return index;
        }
    }
    return -1;
}

FieldAnswer toFieldAnswer(int index, const ItemAnswer &item)
{
    FieldAnswer answer;
    answer.fieldCode = fieldCodeForIndex(index);
    answer.occurrenceKey = QStringLiteral("default");
    answer.optionCode.clear();
    answer.value = QJsonValue();

    switch (item.status) {
    case AnswerStatus::Valid:
        answer.collected = true;
        answer.state = AnswerState::Answered;
        answer.value = QJsonValue(QString::number(item.score));
        break;
    case AnswerStatus::NotApplicable:
        answer.collected = true;
        answer.state = AnswerState::NotApplicable;
        break;
    case AnswerStatus::NotExamined:
        answer.collected = true;
        answer.state = AnswerState::NotTested;
        break;
    case AnswerStatus::Unfilled:
        answer.collected = false;
        answer.state = AnswerState::Blank;
        break;
    }

    return answer;
}

bool fromFieldAnswer(const FieldAnswer &answer,
                     int index,
                     ItemAnswer *item,
                     QString *error)
{
    if (!item) {
        if (error)
            *error = QStringLiteral("输出参数 item 为空");
        return false;
    }
    if (index < 0 || index >= kItemCount) {
        if (error)
            *error = QStringLiteral("题号 %1 越界，应为 0–7").arg(index);
        return false;
    }

    const QString canonicalCode = fieldCodeForIndex(index);
    if (!answer.fieldCode.isEmpty() && indexForFieldCode(answer.fieldCode) != index) {
        if (error) {
            *error = itemPrefix(index)
                + QStringLiteral("字段编码“%1”与统一编码“%2”不匹配")
                      .arg(answer.fieldCode, canonicalCode);
        }
        return false;
    }

    ItemAnswer converted;
    if (!answer.collected) {
        converted.status = AnswerStatus::Unfilled;
    } else if (answer.state == AnswerState::Answered) {
        if (!answer.optionCode.isEmpty()) {
            if (error)
                *error = itemPrefix(index) + QStringLiteral("已作答时 optionCode 必须为空");
            return false;
        }
        if (!answer.value.isString()) {
            if (error)
                *error = itemPrefix(index) + QStringLiteral("有效答案必须是字符串选项码");
            return false;
        }

        const QString code = answer.value.toString();
        static const QStringList allowedCodes = {
            QStringLiteral("0"), QStringLiteral("1"),
            QStringLiteral("2"), QStringLiteral("3")
        };
        if (!allowedCodes.contains(code)) {
            if (error) {
                *error = itemPrefix(index)
                    + QStringLiteral("选项码“%1”无效，ESS 只接受 \"0\"–\"3\"").arg(code);
            }
            return false;
        }

        converted.status = AnswerStatus::Valid;
        converted.score = code.toInt();
    } else if (answer.state == AnswerState::NotApplicable
               || answer.state == AnswerState::NotTested) {
        if (!answer.value.isNull() && !answer.value.isUndefined()) {
            if (error)
                *error = itemPrefix(index) + QStringLiteral("缺失状态的取值必须为 null");
            return false;
        }
        if (!answer.optionCode.isEmpty()) {
            if (error)
                *error = itemPrefix(index) + QStringLiteral("ESS 缺失状态不应填写 optionCode");
            return false;
        }

        converted.status = answer.state == AnswerState::NotApplicable
            ? AnswerStatus::NotApplicable
            : AnswerStatus::NotExamined;
    } else {
        if (error) {
            *error = itemPrefix(index)
                + QStringLiteral("不支持的 answer_state“%1”，ESS 只允许 %2")
                      .arg(answerStateCode(answer.state), QStringLiteral("answered/not_applicable/not_tested"));
        }
        return false;
    }

    *item = converted;
    if (error)
        error->clear();
    return true;
}

bool toAnswerSheet(const Record &record,
                   const FieldDictionary &dictionary,
                   ScaleAnswerSheet *sheet,
                   QStringList *errors)
{
    if (!sheet) {
        appendError(errors, QStringLiteral("输出参数 sheet 为空"));
        return false;
    }

    const QVector<FieldSpec> fields = dictionary.fieldsOf(canonicalScaleCode());
    if (fields.size() != kItemCount) {
        appendError(errors, QStringLiteral("字典中 ESS 字段数为 %1，应为 %2")
                                .arg(fields.size())
                                .arg(kItemCount));
        return false;
    }

    ScaleAnswerSheet built(fields);
    for (int index = 0; index < kItemCount; ++index) {
        const QString fieldCode = fieldCodeForIndex(index);
        const int fieldIndex = built.indexOf(fieldCode);
        if (fieldIndex < 0) {
            appendError(errors, QStringLiteral("字典缺少 ESS 字段“%1”").arg(fieldCode));
            return false;
        }

        const FieldAnswer answer = toFieldAnswer(index, record.answers[index]);
        const ValidationFeedback feedback = validateAnswer(built.specAt(fieldIndex), answer);
        if (!feedback.ok) {
            appendError(errors, itemPrefix(index) + feedback.message);
            return false;
        }
        built.setAnswerAt(fieldIndex, answer);
    }

    *sheet = built;
    return true;
}

bool fromAnswerSheet(const ScaleAnswerSheet &sheet,
                     Record *record,
                     QStringList *errors)
{
    if (!record) {
        appendError(errors, QStringLiteral("输出参数 record 为空"));
        return false;
    }

    Record restored = *record;
    for (int index = 0; index < kItemCount; ++index) {
        const QString fieldCode = fieldCodeForIndex(index);
        const int fieldIndex = sheet.indexOf(fieldCode);
        if (fieldIndex < 0) {
            appendError(errors, QStringLiteral("答卷缺少 ESS 字段“%1”").arg(fieldCode));
            return false;
        }

        const FieldAnswer answer = sheet.answerAt(fieldIndex);
        const ValidationFeedback feedback = validateAnswer(sheet.specAt(fieldIndex), answer);
        if (!feedback.ok) {
            appendError(errors, itemPrefix(index) + feedback.message);
            return false;
        }

        QString error;
        if (!fromFieldAnswer(answer, index, &restored.answers[index], &error)) {
            appendError(errors, error);
            return false;
        }
    }

    *record = restored;
    return true;
}

bool makeResponseRow(const Record &record,
                     const QString &hospitalId,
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

    ScaleResponseRow built;
    built.hospitalId = hospitalId;
    built.responseId = responseId;
    built.patientId = record.patientId;
    built.scaleCode = canonicalScaleCode();
    built.assessmentDate = assessmentDate;
    built.revision = revision;

    if (!isValidResponseContext(built, errors))
        return false;

    *response = built;
    return true;
}

QVector<ScaleResultRow> toResultRows(const Record &record,
                                     const FieldDictionary &dictionary,
                                     const ScaleResponseRow &response,
                                     QStringList *errors)
{
    if (!isValidResponseContext(response, errors))
        return {};

    ScaleAnswerSheet sheet;
    if (!toAnswerSheet(record, dictionary, &sheet, errors))
        return {};

    return sheet.resultRows(response);
}

} // namespace ess
} // namespace ads
