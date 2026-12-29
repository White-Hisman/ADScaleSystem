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
    // 建档医院编码来自医院服务（A 负责的 IHospitalService），避免出现
    // 「新患者 hospitalId 为空」——D 在联调说明中指出的缺口。
    IHospitalService *hospitals = context ? context->service<IHospitalService>() : nullptr;

    auto *page = new PatientModuleWindow(service, hospitals, true, parent);
    // 主题只在患者模块子树内生效，避免影响主窗口与其他成员的页面。
    page->setStyleSheet(Theme::styleSheet());

    // 跨模块跳转：患者详情 →「临床资料与量表」，载入当前患者（CO-07 / CO-18）。
    if (context) {
        page->setActivationHandler([context](const QString &patientUuid) {
            context->requestActivation(QStringLiteral("scale-clinical"), patientUuid);
        });
    }

    return page;
}

} // namespace ads
