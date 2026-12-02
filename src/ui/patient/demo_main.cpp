#include "PatientFormPage.h"
#include "PatientModuleWindow.h"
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

}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    Theme::apply(&app);

    const QStringList args = app.arguments();
    const int shotAt = args.indexOf(QStringLiteral("--shots"));

    PatientModuleWindow window;
    window.resize(Theme::Size::WindowWidth, Theme::Size::WindowHeight);
    window.setMinimumSize(Theme::Size::WindowMinWidth, Theme::Size::WindowMinHeight);
    window.show();

    if (shotAt > 0 && shotAt + 1 < args.size()) {
        const QString dirPath = args.at(shotAt + 1);
        QDir().mkpath(dirPath);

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

        return 0;
    }

    return QApplication::exec();
}
