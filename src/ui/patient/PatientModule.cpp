#include "ui/patient/PatientModule.h"

#include "ui/patient/PatientModuleWindow.h"
#include "ui/theme/Theme.h"

namespace ads {

QWidget *PatientModule::createWidget(ModuleContext *context, QWidget *parent)
{
    Q_UNUSED(context)

    auto *page = new PatientModuleWindow(true, parent);
    // 主题只在患者模块子树内生效，避免影响主窗口与其他成员的页面。
    page->setStyleSheet(Theme::styleSheet());
    return page;
}

} // namespace ads