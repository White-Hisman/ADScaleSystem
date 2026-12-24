#include "e_neuropsych_module.h"
#include "scales/neuropsych/common/NeuropsychModulePage.h"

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
    return "第五阶段~第六阶段";
}

QString ENeuropsychModule::description() const
{
    return "17 个公共量表已接入字典驱动分页录入、草稿/提交与统一结果库写入；"
           "保留 ESS 专用适配层作为回归样例。";
}

QWidget* ENeuropsychModule::createWidget(ModuleContext* ctx, QWidget* parent)
{
    return new neuropsych::NeuropsychModulePage(ctx, parent);
}

}
