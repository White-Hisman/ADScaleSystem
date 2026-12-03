#ifndef ADS_PLACEHOLDERMODULE_H
#define ADS_PLACEHOLDERMODULE_H

#include "app/imodule.h"

namespace ads {

// 未完成模块的统一实现：不提供空白页，而是显示职责、状态与计划阶段。
class PlaceholderModule : public IModule
{
public:
    PlaceholderModule(QString id,
                      QString title,
                      ModuleCategory category,
                      QString owner,
                      QString plannedPhase,
                      QString description);

    QString id() const override { return m_id; }
    QString title() const override { return m_title; }
    ModuleCategory category() const override { return m_category; }
    ModuleStatus status() const override { return ModuleStatus::Planned; }
    QString owner() const override { return m_owner; }
    QString plannedPhase() const override { return m_plannedPhase; }
    QString description() const override { return m_description; }

    QWidget *createWidget(ModuleContext *context, QWidget *parent = nullptr) override;

private:
    QString m_id;
    QString m_title;
    ModuleCategory m_category;
    QString m_owner;
    QString m_plannedPhase;
    QString m_description;
};

} // namespace ads

#endif // ADS_PLACEHOLDERMODULE_H
