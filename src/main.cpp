#include "mainwindow.h"

#include <QApplication>

#include "ui/theme/Theme.h"

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    Theme::apply(&a);
    MainWindow w;
    w.show();
    return QApplication::exec();
}
