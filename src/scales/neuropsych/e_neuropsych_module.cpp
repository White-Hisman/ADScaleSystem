#include "e_neuropsych_module.h"
#include "app/placeholderpage.h"

namespace ads {

QString ENeuropsychModule::id() const
{
    return "e_neuropsych";
}

QString ENeuropsychModule::title() const
{
    return "神经心理量表";
}

ModuleCategory ENeuropsychModule::category() const
{
    return ModuleCategory::Scale;
}

ModuleStatus ENeuropsychModule::status() const
{
    return ModuleStatus::InProgress;
}

QString ENeuropsychModule::owner() const
{
    return "E";
}

QString ENeuropsychModule::plannedPhase() const
{
    return "Phase3";
}

QWidget* ENeuropsychModule::createPage(ModuleContext* ctx)
{
    // 暂时先用占位页面，后面替换成 MMSE 表单
    return new PlaceholderPage(ctx, this);
}

}
