#include "PatientFormPage.h"
#include "PatientModuleWindow.h"
#include "services/demoservices.h"
#include "ui/theme/Theme.h"

#include <QApplication>
#include <QDir>
#include <QThread>

namespace {

void settle(int rounds)
{
    for (int index = 0; index < rounds; ++index) {
        QApplication::processEvents();
        QThread::msleep(40);
    }
}

void capture(QWidget *target, const QString &path)
{
    settle(6);
    target->grab().save(path);
}

void shootStandalone(const QString &dirPath)
{
    QDir().mkpath(dirPath);

    // 演示壳同样走服务通路：使用演示患者/医院服务（虚构数据），不直接读内存仓库。
    ads::DemoHospitalService hospitals;
    ads::DemoPatientService service;
    PatientModuleWindow window(&service, &hospitals);
    window.resize(Theme::Size::WindowWidth, Theme::Size::WindowHeight);
    window.setMinimumSize(Theme::Size::WindowMinWidth, Theme::Size::WindowMinHeight);
    window.show();

    window.showList();
    capture(&window, dirPath + QStringLiteral("/s1_list.png"));

    window.openCreate();
    capture(&window, dirPath + QStringLiteral("/s2_form_blank.png"));

    window.formPage()->submit();
    capture(&window, dirPath + QStringLiteral("/s3_form_error.png"));

    window.openEdit(QStringLiteral("AD2026-0003"));
    capture(&window, dirPath + QStringLiteral("/s4_form_edit.png"));

    window.openDetail(QStringLiteral("AD2026-0001"), 0);
    capture(&window, dirPath + QStringLiteral("/s5_detail.png"));

    window.showQuery();
    capture(&window, dirPath + QStringLiteral("/s6_query.png"));
}

// 嵌入模式：与 PatientModule::createWidget 一致，主题只在模块子树内生效。
void shootEmbedded(const QString &dirPath)
{
    QDir().mkpath(dirPath);

    ads::DemoHospitalService hospitals;
    ads::DemoPatientService service;
    PatientModuleWindow window(&service, &hospitals, true);
    window.setStyleSheet(Theme::styleSheet());
    window.resize(1120, 780);
    window.show();

    window.showList();
    capture(&window, dirPath + QStringLiteral("/e1_embedded_list.png"));

    window.showQuery();
    capture(&window, dirPath + QStringLiteral("/e2_embedded_query.png"));
}

}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    const QStringList args = app.arguments();
    const int embedAt = args.indexOf(QStringLiteral("--embedded-shots"));
    if (embedAt > 0 && embedAt + 1 < args.size()) {
        shootEmbedded(args.at(embedAt + 1));
        return 0;
    }

    Theme::apply(&app);

    const int shotAt = args.indexOf(QStringLiteral("--shots"));
    if (shotAt > 0 && shotAt + 1 < args.size()) {
        shootStandalone(args.at(shotAt + 1));
        return 0;
    }

    ads::DemoHospitalService hospitals;
    ads::DemoPatientService service;
    PatientModuleWindow window(&service, &hospitals);
    window.resize(Theme::Size::WindowWidth, Theme::Size::WindowHeight);
    window.setMinimumSize(Theme::Size::WindowMinWidth, Theme::Size::WindowMinHeight);
    window.show();

    return QApplication::exec();
}