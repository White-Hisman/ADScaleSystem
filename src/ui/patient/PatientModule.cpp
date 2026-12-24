#include "ui/patient/PatientModule.h"

#include "app/modulecontext.h"
#include "services/servicecontracts.h"
#include "ui/patient/PatientModuleWindow.h"
#include "ui/theme/Theme.h"

namespace ads {

QWidget *PatientModule::createWidget(ModuleContext *context, QWidget *parent)
{
    // B-01 整改：患者数据统一经 ModuleContext 注入的 IPatientService 读写，
    // 服务由 C 的数据层注册；未注册时界面明确提示“未接入患者数据服务”。
    IPatientService *service = context ? context->service<IPatientService>() : nullptr;

    auto *page = new PatientModuleWindow(service, true, parent);
    // 主题只在患者模块子树内生效，避免影响主窗口与其他成员的页面。
    page->setStyleSheet(Theme::styleSheet());
    return page;
}

} // namespace ads
