#ifndef ADS_CLINICALMODULE_H
#define ADS_CLINICALMODULE_H

#include "app/imodule.h"

namespace ads {

/*!
 * 临床资料与量表模块（D 负责）。
 *
 * 第四阶段交付一般资料、既往史、个人史、SCD-Q9、HAMD 和 HAMA。
 * 第五阶段接入统一库，扩展 GDS、情景、检查与诊断、现病史及结构性访谈。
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
        return QStringLiteral("第五阶段 · 临床资料与量表");
    }
    QString description() const override
    {
        return QStringLiteral("知情同意、一般资料、既往史、个人史、"
                              "现病史、结构性访谈、SCD-Q9、HAMD、HAMA、GDS、情景选择题、检查与诊断及随访。");
    }

    QWidget *createWidget(ModuleContext *context, QWidget *parent = nullptr) override;
};

} // namespace ads

#endif // ADS_CLINICALMODULE_H
