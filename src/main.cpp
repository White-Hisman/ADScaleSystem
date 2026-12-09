#include "app/builtinmodules.h"
#include "app/mainwindow.h"
#include "app/moduleregistry.h"
#include "app/modulecontext.h"
#include "app/placeholdermodule.h"
#include "common/appconstants.h"
#include "common/appsettings.h"
#include "scales/clinical/ClinicalModule.h"
#include "services/demoservices.h"
#include "ui/patient/PatientModule.h"
#include "scales/neuropsych/e_neuropsych_module.h"

#include <QApplication>
#include <QDir>
#include <QFont>
#include <QStandardPaths>

namespace {

// 注册第三阶段所有模块入口。
// 已实现模块：概览、医院管理、随访管理、系统设置（A），患者管理（B）。
// 占位模块：由 C/D/E 在后续阶段实现，届时在自己的分支调用
//           registry->registerModule(new 真实模块) 覆盖相同 id 即可。
void registerModules(ads::ModuleRegistry *registry)
{
    registry->registerModule(new ads::HomeModule());
    registry->registerModule(new ads::HospitalModule());
    registry->registerModule(new ads::VisitModule());
    registry->registerModule(new ads::SettingsModule());
    registry->registerModule(new ads::PatientModule());

    // D：临床资料与量表。用相同 id 覆盖占位模块，主窗口导航无需改动。
    // 第三阶段只交付一般资料页面初版，其余量表在第四、五阶段补齐。
    registry->registerModule(new ads::ClinicalModule());
    registry->registerModule(new ads::ENeuropsychModule());

    // ---- 占位模块（未实现，明确标注负责人与计划阶段）----
    registry->registerModule(new ads::PlaceholderModule(
        QStringLiteral("patient"), QStringLiteral("患者管理"), ads::ModuleCategory::Patient,
        QStringLiteral("B"), QStringLiteral("第三阶段~第四阶段"),
        QStringLiteral("患者列表、新增、编辑、详情与查询。")));
        QStringLiteral("scale-clinical"), QStringLiteral("临床资料与量表"), ads::ModuleCategory::Scale,
        QStringLiteral("D"), QStringLiteral("第四阶段~第五阶段"),
        QStringLiteral("一般资料、既往史、SCD、HAMD、HAMA、GDS 等临床量表录入。")));
    //registry->registerModule(new ads::PlaceholderModule(
        //QStringLiteral("scale-neuro"), QStringLiteral("神经心理量表"), ads::ModuleCategory::Scale,
        //QStringLiteral("E"), QStringLiteral("第五阶段"),
        //QStringLiteral("MMSE、AVLT、MoCA-B、CDR、ADAS-Cog 等量表及计时评分录入。")));
    registry->registerModule(new ads::PlaceholderModule(
        QStringLiteral("query"), QStringLiteral("查询统计"), ads::ModuleCategory::Query,
        QStringLiteral("C"), QStringLiteral("第六阶段"),
        QStringLiteral("按患者、随访、量表记录多条件查询与基础统计。")));
    registry->registerModule(new ads::PlaceholderModule(
        QStringLiteral("data-exchange"), QStringLiteral("导入导出与备份"), ads::ModuleCategory::DataManagement,
        QStringLiteral("C"), QStringLiteral("第六阶段"),
        QStringLiteral("CSV 导出、备份恢复、多医院按全局 ID 合并。")));
}

// 注册演示服务。C 的真实数据访问实现注册同名接口后会自动覆盖这些演示服务。
void registerDemoServices(ads::ModuleContext *context)
{
    context->registerService<ads::IHospitalService>(new ads::DemoHospitalService());
    context->registerService<ads::IVisitService>(new ads::DemoVisitService());
    context->registerService<ads::IPatientService>(new ads::DemoPatientService());
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QCoreApplication::setOrganizationName(QString::fromLatin1(ads::kOrganizationName));
    QCoreApplication::setApplicationName(QString::fromLatin1(ads::kApplicationName));
    QCoreApplication::setApplicationVersion(QString::fromLatin1(ads::kApplicationVersion));

    // 统一的界面字体，避免不同平台默认字体差异过大。
    QFont font = app.font();
    if (!font.family().isEmpty()) {
        app.setFont(font);
    }

    ads::AppSettings settings;
    settings.setDemoMode(true); // 第三阶段：尚未接入 SQLite，明确处于演示模式

    ads::ModuleContext context;
    context.setSettings(&settings);

    ads::ModuleRegistry registry;
    context.setRegistry(&registry);

    registerDemoServices(&context);
    registerModules(&registry);

    ads::MainWindow window(&context, &registry);
    window.show();

    return QApplication::exec();
}
