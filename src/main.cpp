#include "app/builtinmodules.h"
#include "app/mainwindow.h"
#include "app/moduleregistry.h"
#include "app/modulecontext.h"
#include "app/placeholdermodule.h"
#include "common/appconstants.h"
#include "common/appsettings.h"
#include "data/DbConnection.h"
#include "data/ScaleStore.h"
#include "scales/clinical/ClinicalModule.h"
#include "scales/neuropsych/e_neuropsych_module.h"
#include "services/SqlAssessmentService.h"
#include "services/SqlPatientService.h"
#include "services/demoservices.h"
#include "ui/patient/PatientModule.h"
#include "ui/query/ScaleQueryModule.h"

#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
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

    // ---- 占位模块（未实现，明确标注负责人与计划阶段）----
    registry->registerModule(new ads::PlaceholderModule(
        QStringLiteral("patient"), QStringLiteral("患者管理"), ads::ModuleCategory::Patient,
        QStringLiteral("B"), QStringLiteral("第三阶段~第四阶段"),
        QStringLiteral("患者列表、新增、编辑、详情与查询。")));
    registry->registerModule(new ads::PlaceholderModule(
        QStringLiteral("scale-clinical"), QStringLiteral("临床资料与量表"), ads::ModuleCategory::Scale,
        QStringLiteral("D"), QStringLiteral("第四阶段~第五阶段"),
        QStringLiteral("一般资料、既往史、SCD、HAMD、HAMA、GDS 等临床量表录入。")));
    registry->registerModule(new ads::PlaceholderModule(
        QStringLiteral("scale-neuro"), QStringLiteral("神经心理量表"), ads::ModuleCategory::Scale,
        QStringLiteral("E"), QStringLiteral("第五阶段"),
        QStringLiteral("MMSE、AVLT、MoCA-B、CDR、ADAS-Cog 等量表及计时评分录入。")));
    registry->registerModule(new ads::PlaceholderModule(
        QStringLiteral("query"), QStringLiteral("查询统计"), ads::ModuleCategory::Query,
        QStringLiteral("C"), QStringLiteral("第六阶段"),
        QStringLiteral("按患者、随访、量表记录多条件查询与基础统计。")));
    registry->registerModule(new ads::PlaceholderModule(
        QStringLiteral("data-exchange"), QStringLiteral("导入导出与备份"), ads::ModuleCategory::DataManagement,
        QStringLiteral("C"), QStringLiteral("第六阶段"),
        QStringLiteral("CSV 导出、备份恢复、多医院按全局 ID 合并。")));

    // 真实模块在占位模块之后注册：同 id 覆盖占位，导航顺序保持不变。
    // B：患者管理（界面完成，待接入数据库）。
    registry->registerModule(new ads::PatientModule());
    // D：临床资料与量表（第四阶段交付一般资料、既往史、个人史、SCD-Q9、HAMD、HAMA）。
    registry->registerModule(new ads::ClinicalModule());
    // E：神经心理量表（第五阶段交付 ESS 页面与统一答案适配层）。
    // 模块 id 统一为 scale-neuro，覆盖上方占位入口，导航中不出现重复项。
    registry->registerModule(new ads::ENeuropsychModule());
    // B：查询统计（第六阶段交付量表查询与量表统计页面）。
    // CSV 导出、备份恢复与多医院合并仍由 C 在数据层实现（data-exchange 入口）。
    registry->registerModule(new ads::ScaleQueryModule());
}

// 注册演示服务。C 的真实数据访问实现随后注册同名接口，自动覆盖这些演示服务。
void registerDemoServices(ads::ModuleContext *context)
{
    context->registerService<ads::IHospitalService>(new ads::DemoHospitalService());
    context->registerService<ads::IVisitService>(new ads::DemoVisitService());
    context->registerService<ads::IPatientService>(new ads::DemoPatientService());
}

// 注册 C 的真实数据服务（第六阶段 C-02 / C-03 整改）。
// 说明：registerService<T>() 按接口名登记，因此这里显式写接口类型，
//       实现类才能覆盖上一步注册的同名演示服务。
//       两者都直接读写 SQLite，前提是数据库已打开、本地基础表与统一结果表已就绪。
void registerDataServices(ads::ModuleContext *context)
{
    if (!ads::DbConnection::instance().isOpen()) {
        qWarning() << "[db] 数据库未打开，患者与量表服务退回演示实现。";
        return;
    }
    context->registerService<ads::IPatientService>(new ads::SqlPatientService(context));
    context->registerService<ads::IAssessmentService>(new ads::SqlAssessmentService(context));
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QCoreApplication::setOrganizationName(QString::fromLatin1(ads::kOrganizationName));
    QCoreApplication::setApplicationName(QString::fromLatin1(ads::kApplicationName));
    QCoreApplication::setApplicationVersion(QString::fromLatin1(ads::kApplicationVersion));

    // 统一的界面字体与全局样式表，避免不同平台默认字体差异过大，
    // 并保证患者管理、临床资料、神经心理量表与通用表单控件页面风格一致。
    QFont font = app.font();
    if (!font.family().isEmpty()) {
        app.setFont(font);
    }
    QFile qss(QStringLiteral(":/styles/app.qss"));
    if (qss.open(QIODevice::ReadOnly | QIODevice::Text)) {
        app.setStyleSheet(QString::fromUtf8(qss.readAll()));
        qss.close();
    }

    // 启动期一次性安装统一结果表：本地基础表仍由 DbConnection 的幂等
    // schema.sql 初始化；发布包 sqlite.sql 由 ScaleStore 按"两表均已存在
    // 则跳过"的幂等保护执行，不并入 schema.sql，不重复建表。
    const QString dbPath =
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
        + QStringLiteral("/") + QString::fromLatin1(ads::kDefaultDatabaseFileName);
    ads::DbConnection &db = ads::DbConnection::instance();
    if (db.open(dbPath)) {
        QString schemaError;
        ads::ScaleStore store;
        if (!store.installUnifiedSchema(&schemaError)) {
            qWarning() << "[db] 统一结果表安装失败：" << schemaError;
        }
    } else {
        qWarning() << "[db] 本地数据库初始化失败：" << db.lastError();
    }

    ads::AppSettings settings;
    settings.setDemoMode(true); // 量表页面仍为演示模式，统一结果表已就绪

    ads::ModuleContext context;
    context.setSettings(&settings);

    ads::ModuleRegistry registry;
    context.setRegistry(&registry);

    registerDemoServices(&context);
    registerDataServices(&context);
    registerModules(&registry);

    ads::MainWindow window(&context, &registry);
    window.show();

    return QApplication::exec();
}
