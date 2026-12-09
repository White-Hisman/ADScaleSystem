#ifndef E_NEUROPSYCH_MODULE_H
#define E_NEUROPSYCH_MODULE_H

#include "app/imodule.h"
#include "app/modulecontext.h"

namespace ads {

class ENeuropsychModule : public IModule
{
public:
    QString id() const override;
    QString title() const override;
    ModuleCategory category() const override;
    ModuleStatus status() const override;
    QString owner() const override;
    QString plannedPhase() const override;
    QWidget* createPage(ModuleContext* ctx) override;
};

}

#endif
