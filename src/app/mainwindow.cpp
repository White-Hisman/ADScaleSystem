#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "ui/theme/Theme.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    setObjectName(QStringLiteral("mainWindow"));
    setWindowTitle(QStringLiteral("老年痴呆症量表输入系统"));
    resize(Theme::Size::WindowWidth, Theme::Size::WindowHeight);
    setMinimumSize(Theme::Size::WindowMinWidth, Theme::Size::WindowMinHeight);

    if (QWidget *central = centralWidget()) {
        central->setObjectName(QStringLiteral("contentArea"));
    }
}

MainWindow::~MainWindow()
{
    delete ui;
}
