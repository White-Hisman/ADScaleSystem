#include "EssData.h"

namespace ads {
namespace ess {
namespace {

// 题项文字取自 ESS 中文常用版本，顺序对应 ess_q1..ess_q8。
const char *const kItemTexts[kItemCount] = {
    "坐着阅读时",
    "看电视时",
    "在公共场所坐着不动时（如剧场、开会）",
    "连续乘车 1 小时以上（不含私家车）",
    "下午躺下休息时",
    "坐着与人交谈时",
    "午餐后安静坐着时（未饮酒）",
    "开车遇红灯或堵车等待的几分钟内"
};

} // namespace

QString itemText(int index)
{
    if (index < 0 || index >= kItemCount)
        return QString();
    return QString::fromUtf8(kItemTexts[index]);
}

QString scoreOptionText(int score)
{
    switch (score) {
    case 0: return QStringLiteral("0 从不");
    case 1: return QStringLiteral("1 很少");
    case 2: return QStringLiteral("2 有时");
    case 3: return QStringLiteral("3 经常");
    default: return QString();
    }
}

QString totalScoreReference(int score)
{
    if (score <= 8)
        return QStringLiteral("0–8 分：无或轻度日间嗜睡");
    if (score <= 15)
        return QStringLiteral("9–15 分：中度日间嗜睡");
    return QStringLiteral("16–24 分：重度日间嗜睡");
}

ItemAnswer answerFromCode(int code)
{
    ItemAnswer answer;
    if (code >= 0 && code <= kMaxItemScore) {
        answer.status = AnswerStatus::Valid;
        answer.score = code;
        return answer;
    }

    switch (static_cast<AnswerCode>(code)) {
    case AnswerCode::NotApplicable:
        answer.status = AnswerStatus::NotApplicable;
        break;
    case AnswerCode::NotExamined:
        answer.status = AnswerStatus::NotExamined;
        break;
    case AnswerCode::Unfilled:
    default:
        answer.status = AnswerStatus::Unfilled;
        break;
    }
    return answer;
}

int codeFromAnswer(const ItemAnswer &answer)
{
    if (answer.status == AnswerStatus::Valid)
        return qBound(0, answer.score, kMaxItemScore);

    switch (answer.status) {
    case AnswerStatus::NotApplicable:
        return static_cast<int>(AnswerCode::NotApplicable);
    case AnswerStatus::NotExamined:
        return static_cast<int>(AnswerCode::NotExamined);
    case AnswerStatus::Unfilled:
    default:
        return static_cast<int>(AnswerCode::Unfilled);
    }
}

int Record::validCount() const
{
    int count = 0;
    for (const ItemAnswer &answer : answers) {
        if (answer.status == AnswerStatus::Valid)
            ++count;
    }
    return count;
}

int Record::totalScore() const
{
    int total = 0;
    for (const ItemAnswer &answer : answers) {
        if (answer.status == AnswerStatus::Valid)
            total += qBound(0, answer.score, kMaxItemScore);
    }
    return total;
}

QStringList validateForSubmit(const Record &record)
{
    QStringList errors;
    for (int i = 0; i < kItemCount; ++i) {
        const ItemAnswer &answer = record.answers[i];
        if (answer.status == AnswerStatus::Unfilled) {
            errors << QStringLiteral("第 %1 题（%2）未填写").arg(i + 1).arg(itemText(i));
        } else if (answer.status == AnswerStatus::Valid
                   && (answer.score < 0 || answer.score > kMaxItemScore)) {
            errors << QStringLiteral("第 %1 题得分不在 0–3 范围内").arg(i + 1);
        }
    }
    if (!errors.isEmpty())
        return errors;

    if (record.validCount() == 0)
        errors << QStringLiteral("至少需要 1 个有效答案才能提交（0 分也是有效答案）");
    return errors;
}

} // namespace ess
} // namespace ads
