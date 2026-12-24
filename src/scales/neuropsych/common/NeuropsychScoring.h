#ifndef ADS_NEUROPSYCH_SCORING_H
#define ADS_NEUROPSYCH_SCORING_H

#include "ui/forms/AnswerValue.h"

#include <QString>

namespace ads {
namespace neuropsych {

//! 按已确认的量表评分规则回填派生字段。
//!
//! 当前只实现数据字典与 E 侧数据字典均明确写出的规则：
//!   MMSE：30 个 score_01..score_30 全部为有效作答（0 或 1）时，
//!         total = 所有有效得分之和（满分 30）。
//!
//! 其他量表的 derived/rating 字段（CDR 分级、ADAS-Cog 总分等）在现有
//! 字典中没有逐项可复核的计算公式，按“不自行修改量表含义或评分规则”
//! 的约定，由评定者按字典字段录入，不在通用适配层擅自计算。
//! 返回 true 表示本次确实回填/更新了派生字段。
bool recalculateDerived(const QString &scaleCode,
                        ScaleAnswerSheet *sheet,
                        QString *message = nullptr);

} // namespace neuropsych
} // namespace ads

#endif // ADS_NEUROPSYCH_SCORING_H
