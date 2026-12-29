#include "ui/query/ScaleQueryModule.h"

#include "app/modulecontext.h"
#include "services/servicecontracts.h"
#include "ui/query/ScaleQueryWindow.h"
#include "ui/theme/Theme.h"

namespace ads {

QWidget *ScaleQueryModule::createWidget(ModuleContext *context, QWidget *parent)
{
    IAssessmentService *service = context ? context->service<IAssessmentService>() : nullptr;

    auto *page = new ScaleQueryWindow(service, true, parent);
    // 主题只在查询统计模块子树内生效，避免影响主窗口与其他成员的页面。
    page->setStyleSheet(Theme::styleSheet());

    // 跨模块跳转：与患者详情页同一口径（moduleId + patientUuid）。
    if (context) {
        page->setActivationHandler([context](const QString &patientUuid) {
            context->requestActivation(QStringLiteral("scale-clinical"), patientUuid);
        });
    }

    return page;
}

} // namespace ads
