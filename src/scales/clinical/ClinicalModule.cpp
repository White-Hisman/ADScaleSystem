#include "ClinicalModule.h"
#include "ClinicalModulePage.h"

namespace ads {

QWidget *ClinicalModule::createWidget(ModuleContext *context, QWidget *parent)
{
    // 由主窗口在首次激活时调用并缓存，context 的生命周期长于本页面。
    return new ClinicalModulePage(context, parent);
}

} // namespace ads
