#include "app/builtinmodules.h"
#include "app/mainwindow.h"
#include "app/moduleregistry.h"
#include "app/modulecontext.h"
#include "app/placeholdermodule.h"
#include "common/appconstants.h"
#include "common/appsettings.h"
#include "data/DbConnection.h"
#include "data/ScaleStore.h"
#include "roles/RoleDb.h"
#include "roles/RoleVisitService.h"
#include "roles/RoleWindow.h"
#include "roles/ShellUtil.h"
#include "scales/clinical/ClinicalModule.h"
#include "scales/neuropsych/e_neuropsych_module.h"
#include "services/SqlAssessmentService.h"
#include "services/SqlPatientService.h"
#include "services/demoservices.h"

#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QStandardPaths>

namespace {

// 注册量表类模块（D / E）。
// 医生工作站的 10 个页面由 A 的 DoctorShell 提供，这里只注册量表录入入口，
// 由 RoleWindow 在医生登录后追加到导航末尾。
void registerScaleModules(ads::ModuleRegistry *registry)
{
    // D：临床资料与量表。
    registry->registerModule(new ads::ClinicalModule());
    // E：神经心理量表。
    registry->registerModule(new ads::ENeuropsychModule());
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
    context->registerService<ads::IVisitService>(new ads::RoleVisitService(context));
    context->registerService<ads::IAssessmentService>(new ads::SqlAssessmentService(context));
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QCoreApplication::setOrganizationName(QString::fromLatin1(ads::kOrganizationName));
    QCoreApplication::setApplicationName(QString::fromLatin1(ads::kApplicationName));
    QCoreApplication::setApplicationVersion(QString::fromLatin1(ads::kApplicationVersion));

    // 主题：B 的 app.qss 一个字节都不改，由 ThemeEngine 按 Radix Colors 色阶重写，
    // 因此 B / D / E 的页面与 A 的角色界面风格一致。
    applyTheme(&app);

    // 启动期一次性安装统一结果表：本地基础表仍由 DbConnection 的幂等
    // schema.sql 初始化；发布包 sqlite.sql 由 ScaleStore 按"两表均已存在
    // 则跳过"的幂等保护执行，不并入 schema.sql，不重复建表。
    const QString dbPath =
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
        + QStringLiteral("/") + QString::fromLatin1(ads::kDefaultDatabaseFileName);
    QDir().mkpath(QFileInfo(dbPath).absolutePath());

    ads::DbConnection &db = ads::DbConnection::instance();
    if (!db.open(dbPath)) {
        qCritical() << "[db] 本地数据库初始化失败：" << db.lastError();
        QMessageBox::critical(nullptr, QStringLiteral("数据库初始化失败"), db.lastError());
        return 1;
    }

    // A 的迁移补丁（账号 / 审计 / 待填任务 / 答案提供者）与量表字典装载。
    // 只新增表，不改 C 的 schema.sql 与 scale_schema.sql。
    RoleDb roleDb;
    QString roleErr;
    if (!roleDb.initialize(dbPath, &roleErr)) {
        qCritical() << "[db] 角色数据层初始化失败：" << roleErr;
        QMessageBox::critical(nullptr, QStringLiteral("数据层初始化失败"), roleErr);
        return 1;
    }
    qInfo() << "[db]" << dbPath << "迁移：" << roleDb.appliedMigrations();

    ads::AppSettings settings;
    settings.setDemoMode(false);

    ads::ModuleContext context;
    context.setSettings(&settings);

    ads::ModuleRegistry registry;
    context.setRegistry(&registry);

    registerDemoServices(&context);
    registerDataServices(&context);
    registerScaleModules(&registry);

    // 登录是强制的：启动后一律先显示登录页，没有跳过入口。
    // 医生登录后进入 A 的 DoctorShell；D / E 的量表模块由 RoleWindow 追加到导航末尾。
    RoleWindow window(&roleDb, &context, &registry);
    window.show();

    return QApplication::exec();
}
