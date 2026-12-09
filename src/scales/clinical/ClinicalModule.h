#ifndef ADS_CLINICALMODULE_H
#define ADS_CLINICALMODULE_H

#include "app/imodule.h"

namespace ads {

/*!
 * 临床资料与量表模块（D 负责）。
 *
 * 第三阶段只交付“一般资料页面初版”，既往史、个人史、现病史、SCD-Q9、
 * HAMD、HAMA、GDS、化验与生物标记物在第四、五阶段实现，
 * 因此状态如实标为 InProgress，而不是 Available。
 *
 * 注册方式：在 main.cpp 中以 id "scale-clinical" 注册，覆盖 A 的占位模块；
 * 主窗口导航无需改动。
 */
class ClinicalModule : public IModule
{
public:
    QString id() const override { return QStringLiteral("scale-clinical"); }
    QString title() const override { return QStringLiteral("临床资料与量表"); }
    ModuleCategory category() const override { return ModuleCategory::Scale; }
    ModuleStatus status() const override { return ModuleStatus::InProgress; }
    QString owner() const override { return QStringLiteral("D"); }
    QString plannedPhase() const override
    {
        return QStringLiteral("第三阶段（一般资料初版）；第四、五阶段补齐量表");
    }
    QString description() const override
    {
        return QStringLiteral("知情同意、一般资料、既往史、个人史、现病史、"
                              "SCD-Q9、HAMD、HAMA、GDS 等临床资料录入。");
    }

    QWidget *createWidget(ModuleContext *context, QWidget *parent = nullptr) override;
};

} // namespace ads

#endif // ADS_CLINICALMODULE_H
