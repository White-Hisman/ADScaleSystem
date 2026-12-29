#ifndef ADS_NEUROPSYCH_TEST_SUPPORT_H
#define ADS_NEUROPSYCH_TEST_SUPPORT_H

#include "ui/forms/AnswerValue.h"
#include "ui/forms/FieldSpec.h"

#include <QJsonArray>
#include <QJsonValue>
#include <QString>

namespace e_selftest {

//! 为任意 FieldSpec 造一个合法“已作答”样例（全部为虚构测试数据）。
inline FieldAnswer sampleAnswerFor(const FieldSpec &spec)
{
    FieldAnswer answer;
    answer.fieldCode = spec.fieldCode;
    answer.occurrenceKey = QStringLiteral("default");
    answer.collected = true;
    answer.state = AnswerState::Answered;

    if (spec.valueType == QLatin1String("choice")) {
        for (const FieldOption &option : spec.options) {
            if (!option.isMissing()) {
                answer.value = QJsonValue(option.code);
                break;
            }
        }
        if (answer.value.isUndefined())
            answer.value = QJsonValue(QStringLiteral("1"));
    } else if (spec.valueType == QLatin1String("choices")) {
        QJsonArray array;
        for (const FieldOption &option : spec.options) {
            if (!option.isMissing()) {
                array.append(option.code);
                break;
            }
        }
        if (array.isEmpty())
            array.append(QStringLiteral("样例选项"));
        answer.value = array;
    } else if (spec.valueType == QLatin1String("number")) {
        double value = 0.0;
        if (spec.hasMinimum)
            value = spec.minimum;
        if (spec.hasMaximum && value > spec.maximum)
            value = spec.maximum;
        answer.value = QJsonValue(value);
    } else if (spec.valueType == QLatin1String("text")) {
        answer.value = QJsonValue(QStringLiteral("虚构样例文本"));
    } else if (spec.valueType == QLatin1String("texts")) {
        answer.value = QJsonArray{QStringLiteral("虚构词一"), QStringLiteral("虚构词二")};
    } else if (spec.valueType == QLatin1String("date")) {
        answer.value = QJsonValue(QStringLiteral("2026-12-24"));
    } else if (spec.valueType == QLatin1String("time")) {
        answer.value = QJsonValue(QStringLiteral("09:30:00"));
    } else if (spec.valueType == QLatin1String("duration")) {
        answer.value = QJsonValue(42.0);
    }
    return answer;
}

} // namespace e_selftest

#endif // ADS_NEUROPSYCH_TEST_SUPPORT_H
