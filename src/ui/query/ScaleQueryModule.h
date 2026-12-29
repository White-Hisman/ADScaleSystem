#ifndef ADS_SCALEQUERYMODULE_H
#define ADS_SCALEQUERYMODULE_H

#include "app/imodule.h"

namespace ads {

// 查询统计模块（B）：向主窗口注册 id=query，覆盖 A 第三阶段的同名占位模块。
// 界面提供量表查询与量表统计两页；答卷数据经 IAssessmentService 读取，
// 服务未注册时按 C 的 ScaleStore 直读统一结果库（见 AssessmentQueryGateway）。
// CSV 导出、备份恢复与多医院合并仍由 C 在数据层实现。
class ScaleQueryModule : public IModule
{
public:
    QString id() const override { return QStringLiteral("query"); }
    QString title() const override { return QStringLiteral("查询统计"); }
    ModuleCategory category() const override { return ModuleCategory::Query; }
    ModuleStatus status() const override { return ModuleStatus::InProgress; }
    QString owner() const override { return QStringLiteral("B"); }
    QString plannedPhase() const override { return QStringLiteral("第六阶段（界面完成，导出由 C 提供）"); }
    QString description() const override
    {
        return QStringLiteral("按患者、量表编码、评估日期与状态查询答卷，并按量表编码统计。");
    }

    QWidget *createWidget(ModuleContext *context, QWidget *parent = nullptr) override;
};

} // namespace ads

#endif // ADS_SCALEQUERYMODULE_H
