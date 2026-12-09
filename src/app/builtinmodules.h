#ifndef ADS_BUILTINMODULES_H
#define ADS_BUILTINMODULES_H

#include "app/imodule.h"

namespace ads {

// 概览页模块：展示系统状态、模块清单与阶段说明。
class HomeModule : public IModule
{
public:
    QString id() const override { return QStringLiteral("home"); }
    QString title() const override { return QStringLiteral("概览"); }
    ModuleCategory category() const override { return ModuleCategory::Overview; }
    ModuleStatus status() const override { return ModuleStatus::Available; }
    QString owner() const override { return QStringLiteral("A"); }
    QString plannedPhase() const override { return QStringLiteral("第三阶段（已实现）"); }
    QString description() const override { return QStringLiteral("系统概览、阶段状态与模块入口。"); }
    QWidget *createWidget(ModuleContext *context, QWidget *parent = nullptr) override;
};

// 医院管理模块（A 负责，阶段三提供演示实现）。
class HospitalModule : public IModule
{
public:
    QString id() const override { return QStringLiteral("hospital"); }
    QString title() const override { return QStringLiteral("医院管理"); }
    ModuleCategory category() const override { return ModuleCategory::System; }
    ModuleStatus status() const override { return ModuleStatus::InProgress; }
    QString owner() const override { return QStringLiteral("A"); }
    QString plannedPhase() const override { return QStringLiteral("第三阶段（演示实现，待接入数据库）"); }
    QString description() const override { return QStringLiteral("维护医院档案；当前为内存演示数据。"); }
    QWidget *createWidget(ModuleContext *context, QWidget *parent = nullptr) override;
};

// 随访管理模块（A 负责，阶段三提供演示实现）。
class VisitModule : public IModule
{
public:
    QString id() const override { return QStringLiteral("visit"); }
    QString title() const override { return QStringLiteral("随访管理"); }
    ModuleCategory category() const override { return ModuleCategory::Visit; }
    ModuleStatus status() const override { return ModuleStatus::InProgress; }
    QString owner() const override { return QStringLiteral("A"); }
    QString plannedPhase() const override { return QStringLiteral("第三阶段（演示实现，待接入数据库）"); }
    QString description() const override { return QStringLiteral("管理基线与后续随访；当前为内存演示数据。"); }
    QWidget *createWidget(ModuleContext *context, QWidget *parent = nullptr) override;
};

// 系统设置模块（A 负责）。
class SettingsModule : public IModule
{
public:
    QString id() const override { return QStringLiteral("settings"); }
    QString title() const override { return QStringLiteral("系统设置"); }
    ModuleCategory category() const override { return ModuleCategory::System; }
    ModuleStatus status() const override { return ModuleStatus::Available; }
    QString owner() const override { return QStringLiteral("A"); }
    QString plannedPhase() const override { return QStringLiteral("第三阶段（已实现）"); }
    QString description() const override { return QStringLiteral("查看数据库路径、当前医院与操作人员配置。"); }
    QWidget *createWidget(ModuleContext *context, QWidget *parent = nullptr) override;
};

} // namespace ads

// 神经心理量表模块（E 负责）
class NeuropsychModule : public IModule
{
public:
    QString id() const override { return QStringLiteral("e_neuropsych"); }
    QString title() const override { return QStringLiteral("神经心理量表"); }
    ModuleCategory category() const override { return ModuleCategory::Scale; }
    ModuleStatus status() const override { return ModuleStatus::InProgress; }
    QString owner() const override { return QStringLiteral("E"); }
    QString plannedPhase() const override { return QStringLiteral("第三阶段开发中"); }
    QString description() const override { return QStringLiteral("MMSE、CDR、ADAS-Cog 等神经心理量表录入。"); }
    QWidget* createWidget(ModuleContext* context, QWidget* parent = nullptr) override;
};

} // namespace ads

#endif // ADS_BUILTINMODULES_H
