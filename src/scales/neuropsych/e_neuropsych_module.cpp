#include "e_neuropsych_module.h"
#include "scales/neuropsych/ess/EssPage.h"

namespace ads {

QString ENeuropsychModule::id() const
{
    return "scale-neuro";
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
    return "第五阶段";
}

QString ENeuropsychModule::description() const
{
    return "ESS（SC16）已实现；MMSE、CDR、ADAS-Cog 等量表待后续补齐。";
}

QWidget* ENeuropsychModule::createWidget(ModuleContext* ctx, QWidget* parent)
{
    // ESS（SC16）是 E 模块第一个落地量表；其余量表沿用同一“数据 + 页面”结构扩展。
    return new EssPage(ctx, parent);
}

}
