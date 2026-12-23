#ifndef PATIENTMODULE_H
#define PATIENTMODULE_H

#include "app/imodule.h"

namespace ads {

// 患者管理模块（B）：向主窗口注册 id=patient，覆盖同名占位模块。
// 界面由 PatientModuleWindow 承载，数据经 PatientStore 提供；
// 待 C 的 SQLite 数据层落地后，只需替换 PatientStore 的实现。
class PatientModule : public IModule
{
public:
    QString id() const override { return QStringLiteral("patient"); }
    QString title() const override { return QStringLiteral("患者管理"); }
    ModuleCategory category() const override { return ModuleCategory::Patient; }
    ModuleStatus status() const override { return ModuleStatus::InProgress; }
    QString owner() const override { return QStringLiteral("B"); }
    QString plannedPhase() const override { return QStringLiteral("第三阶段（界面完成，待接入数据库）"); }
    QString description() const override
    {
        return QStringLiteral("患者列表、新增、编辑、详情与查询；当前为内存示例数据。");
    }

    QWidget *createWidget(ModuleContext *context, QWidget *parent = nullptr) override;
};

} // namespace ads

#endif // PATIENTMODULE_H