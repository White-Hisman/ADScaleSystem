#ifndef ADS_ESSDATA_H
#define ADS_ESSDATA_H

#include "common/apptypes.h"

#include <QString>
#include <QStringList>

namespace ads {
namespace ess {

// SC16 爱泼沃斯嗜睡量表（ESS）：8 个题项，每题 0–3 分，总分 0–24。
// 题项字段与评分口径见 docs/system-design/e-neuropsych-datadict-score.md。
constexpr int kItemCount = 8;
constexpr int kMaxItemScore = 3;
constexpr int kMaxTotalScore = kItemCount * kMaxItemScore;

// 下拉框与数据层共用的答案编码：0–3 为有效答案（0 也是有效答案），
// 负值与 AnswerStatus 的非有效状态一一对应。
enum class AnswerCode {
    Unfilled = -1,
    NotApplicable = -2,
    NotExamined = -3
};

struct ItemAnswer
{
    AnswerStatus status = AnswerStatus::Unfilled;
    int score = 0; //!< 仅 status == Valid 时有效
};

// 一份 ESS 记录的完整数据。患者/随访 ID 暂用文本，与 A 的 PatientRecord 对齐后再换成 uuid。
struct Record
{
    QString scaleCode = QStringLiteral("SC16");
    QString scaleVersion = QStringLiteral("1.0");
    QString patientId;
    QString followupId;
    RespondentType respondent = RespondentType::Patient;
    QString inputOperator;
    QString rater;
    RecordStatus status = RecordStatus::NotStarted;

    ItemAnswer answers[kItemCount];

    bool isLocked() const { return status == RecordStatus::Submitted; }
    int validCount() const;
    int totalScore() const; //!< 只累加有效答案
};

QString itemText(int index);
QString scoreOptionText(int score);
QString totalScoreReference(int score);

ItemAnswer answerFromCode(int code);
int codeFromAnswer(const ItemAnswer &answer);

//! 提交前校验：每题须已作答（有效/不适用/未查），且至少 1 个有效答案。
QStringList validateForSubmit(const Record &record);

} // namespace ess
} // namespace ads

#endif // ADS_ESSDATA_H
