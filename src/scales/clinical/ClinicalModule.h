#ifndef ADS_CLINICALMODULE_H
#define ADS_CLINICALMODULE_H

#include "app/imodule.h"

namespace ads {

/*!
 * 临床资料与量表模块（D 负责）。
 *
 * 第四阶段交付一般资料、既往史、个人史、SCD-Q9、HAMD 和 HAMA。
 * 使用主程序患者与随访服务，正式结果库接入由后续阶段完成。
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
        return QStringLiteral("第四阶段 · 首批临床表单");
    }
    QString description() const override
    {
        return QStringLiteral("知情同意、一般资料、既往史、个人史、"
                              "SCD-Q9、HAMD 和 HAMA 录入与回看。");
    }

    QWidget *createWidget(ModuleContext *context, QWidget *parent = nullptr) override;
};

} // namespace ads

#endif // ADS_CLINICALMODULE_H
