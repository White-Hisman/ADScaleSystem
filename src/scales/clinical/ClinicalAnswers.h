#pragma once

#include "services/servicecontracts.h"
#include "common/apptypes.h"
#include <QVariantMap>

struct FieldSpec;

namespace clinical {

// 分区保留自己的本地答案；正式写入时三张基线表共享一份答卷。
using Sections = QMap<QString, QVariantMap>;
using Results = QVector<ads::AssessmentResultRow>;

// 未采集返回空串，只有明确留白才写 blank。
QString publicAnswerState(ads::AnswerStatus status, const FieldSpec &spec, const QString &option);

bool encodeAnswers(const QString &scale, const Sections &sections, bool submit,
                   Results &results, QString &error);
bool decodeAnswers(const QString &scale, const Results &rows, Sections &sections, QString &error);

} // namespace clinical
