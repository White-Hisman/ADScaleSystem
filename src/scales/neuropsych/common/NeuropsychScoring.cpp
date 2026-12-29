#include "NeuropsychScoring.h"

#include <QJsonValue>

namespace ads {
namespace neuropsych {

bool recalculateDerived(const QString &scaleCode,
                        ScaleAnswerSheet *sheet,
                        QString *message)
{
    if (!sheet)
        return false;
    if (message)
        message->clear();
    if (scaleCode != QLatin1String("mmse"))
        return false;

    double total = 0.0;
    int validItems = 0;
    for (int item = 1; item <= 30; ++item) {
        const QString code = QStringLiteral("score_%1").arg(item, 2, 10, QLatin1Char('0'));
        const int index = sheet->indexOf(code);
        if (index < 0)
            return false;
        const FieldAnswer answer = sheet->answerAt(index);
        if (!answer.collected || answer.state != AnswerState::Answered || !answer.value.isDouble())
            return false;
        const double value = answer.value.toDouble();
        if (value != 0.0 && value != 1.0)
            return false;
        total += value;
        ++validItems;
    }
    if (validItems != 30)
        return false;

    const int totalIndex = sheet->indexOf(QStringLiteral("total"));
    if (totalIndex < 0)
        return false;
    FieldAnswer answer;
    answer.fieldCode = QStringLiteral("total");
    answer.occurrenceKey = QStringLiteral("default");
    answer.collected = true;
    answer.state = AnswerState::Answered;
    answer.value = QJsonValue(total);
    sheet->setAnswerAt(totalIndex, answer);
    if (message)
        *message = QStringLiteral("MMSE 总分已按 30 个有效题项自动汇总为 %1").arg(total);
    return true;
}

} // namespace neuropsych
} // namespace ads
