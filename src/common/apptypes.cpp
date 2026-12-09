#include "apptypes.h"

namespace ads {

QString moduleCategoryName(ModuleCategory category)
{
    switch (category) {
    case ModuleCategory::Overview:       return QStringLiteral("概览");
    case ModuleCategory::Patient:        return QStringLiteral("患者管理");
    case ModuleCategory::Visit:          return QStringLiteral("随访管理");
    case ModuleCategory::Scale:          return QStringLiteral("量表录入");
    case ModuleCategory::Query:          return QStringLiteral("查询统计");
    case ModuleCategory::DataManagement: return QStringLiteral("数据管理");
    case ModuleCategory::System:         return QStringLiteral("系统设置");
    }
    return QString();
}

QString moduleStatusName(ModuleStatus status)
{
    switch (status) {
    case ModuleStatus::Available:   return QStringLiteral("可用");
    case ModuleStatus::InProgress:  return QStringLiteral("开发中");
    case ModuleStatus::Planned:     return QStringLiteral("计划中");
    case ModuleStatus::Disabled:    return QStringLiteral("已停用");
    }
    return QString();
}

QString recordStatusName(RecordStatus status)
{
    switch (status) {
    case RecordStatus::NotStarted: return QStringLiteral("未开始");
    case RecordStatus::Draft:      return QStringLiteral("草稿");
    case RecordStatus::Submitted:  return QStringLiteral("已提交");
    }
    return QString();
}

QString answerStatusName(AnswerStatus status)
{
    switch (status) {
    case AnswerStatus::Unfilled:      return QStringLiteral("未填写");
    case AnswerStatus::NotApplicable: return QStringLiteral("不适用");
    case AnswerStatus::NotExamined:   return QStringLiteral("未查");
    case AnswerStatus::Valid:         return QStringLiteral("有效答案");
    }
    return QString();
}

QString respondentTypeName(RespondentType type)
{
    switch (type) {
    case RespondentType::Patient:   return QStringLiteral("患者");
    case RespondentType::Informant: return QStringLiteral("家属/知情者");
    case RespondentType::Clinician: return QStringLiteral("医务人员");
    }
    return QString();
}

QString visitTypeName(VisitType type)
{
    switch (type) {
    case VisitType::Baseline: return QStringLiteral("基线");
    case VisitType::FollowUp: return QStringLiteral("随访");
    }
    return QString();
}

} // namespace ads
