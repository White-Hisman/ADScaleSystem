#include "FieldEditors.h"
#include "FormWidgets.h"
#include "PagedForm.h"
#include "ScaleFormWorkbench.h"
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

void shoot(const QString &dirPath)
{
    QDir().mkpath(dirPath);

    FormsWorkbenchWindow window;
    window.loadDictionaryFromResource();
    window.resize(Theme::Size::WindowWidth, Theme::Size::WindowHeight);
    window.show();

    window.showPage(0);
    window.fillGdsSample();
    capture(&window, dirPath + QStringLiteral("/f1_paged_form.png"));

    PagedFormView *form = window.formView();
    if (FieldRow *row = form->rowOf(QStringLiteral("q1_score"))) {
        if (auto *editor = dynamic_cast<NumberEditor *>(row->editor()))
            editor->setNumericValue(5.0);
    }
    form->submit();
    capture(&window, dirPath + QStringLiteral("/f2_validation_error.png"));

    window.fillGdsScores();
    form->goToPage(6);
    form->submit();
    capture(&window, dirPath + QStringLiteral("/f6_submitted.png"));

    window.showPage(1);
    window.fillTypeSample();
    window.setTypePageScroll(0);
    capture(&window, dirPath + QStringLiteral("/f3_type_adapters.png"));

    window.setTypePageScroll(100);
    capture(&window, dirPath + QStringLiteral("/f4_missing_states.png"));

    window.showPage(2);
    window.fillMatrixSample();
    capture(&window, dirPath + QStringLiteral("/f5_matrix.png"));
}

}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    Theme::apply(&app);

    const QStringList args = app.arguments();
    const int shotAt = args.indexOf(QStringLiteral("--shots"));
    if (shotAt > 0 && shotAt + 1 < args.size()) {
        shoot(args.at(shotAt + 1));
        return 0;
    }

    FormsWorkbenchWindow window;
    window.loadDictionaryFromResource();
    window.resize(Theme::Size::WindowWidth, Theme::Size::WindowHeight);
    window.show();

    return QApplication::exec();
}
