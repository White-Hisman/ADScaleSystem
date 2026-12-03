#ifndef ADS_APPTYPES_H
#define ADS_APPTYPES_H

#include <QString>

namespace ads {

// 模块所在的功能分类，用于主导航分组。
enum class ModuleCategory {
    Overview,       // 概览
    Patient,        // 患者管理
    Visit,          // 随访管理
    Scale,          // 量表录入
    Query,          // 查询统计
    DataManagement, // 数据管理
    System          // 系统设置
};

// 模块交付状态。MainWindow 会据此在导航和占位页上明确标注实现情况。
enum class ModuleStatus {
    Available,   // 已实现，可正常使用
    InProgress,  // 开发中，入口可用但功能未完成
    Planned,     // 计划中，由对应负责人后续阶段实现
    Disabled     // 已停用
};

// 量表记录状态。
enum class RecordStatus {
    NotStarted, // 未开始
    Draft,      // 草稿
    Submitted   // 已提交
};

// 题项答案状态。有效答案 0 与未填写必须区分。
enum class AnswerStatus {
    Unfilled,      // 未填写
    NotApplicable, // 不适用
    NotExamined,   // 未查
    Valid          // 有效答案（包括数值 0）
};

// 答案提供者类型。
enum class RespondentType {
    Patient,   // 患者自评
    Informant, // 家属/知情者
    Clinician  // 医务人员评定
};

// 随访类型。
enum class VisitType {
    Baseline, // 基线
    FollowUp  // 随访
};

QString moduleCategoryName(ModuleCategory category);
QString moduleStatusName(ModuleStatus status);
QString recordStatusName(RecordStatus status);
QString answerStatusName(AnswerStatus status);
QString respondentTypeName(RespondentType type);
QString visitTypeName(VisitType type);

} // namespace ads

#endif // ADS_APPTYPES_H
