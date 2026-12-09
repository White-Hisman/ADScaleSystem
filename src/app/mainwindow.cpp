#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "app/builtinmodules.h"
#include "app/homepage.h"
#include "app/imodule.h"
#include "app/moduleregistry.h"
#include "app/modulecontext.h"
#include "app/placeholderpage.h"
#include "common/appconstants.h"
#include "common/appsettings.h"
#include "common/apptypes.h"

#include <QAction>
#include <QBrush>
#include <QColor>
#include <QFont>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QToolBar>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

namespace ads {
namespace {
QString statusColor(ModuleStatus status)
{
    switch (status) {
    case ModuleStatus::Available:  return QStringLiteral("#137333");
    case ModuleStatus::InProgress: return QStringLiteral("#b06000");
    case ModuleStatus::Planned:    return QStringLiteral("#5f6368");
    case ModuleStatus::Disabled:   return QStringLiteral("#9aa0a6");
    }
    return QStringLiteral("#202124");
}
} // namespace

MainWindow::MainWindow(ModuleContext *context, ModuleRegistry *registry, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_context(context)
    , m_registry(registry)
{
    ui->setupUi(this);

    setWindowTitle(QStringLiteral("老年痴呆症量表输入系统 — 第三阶段框架 (v%1)")
                       .arg(QString::fromLatin1(kApplicationVersion)));
    resize(1120, 720);
    setMinimumSize(900, 580);

    buildUi();
    buildMenuAndToolbar();
    buildStatusBar();
    reloadNavigation();

    if (m_context) {
        connect(m_context, &ModuleContext::activateModuleRequested,
                this, &MainWindow::activateModule);
        connect(m_context, &ModuleContext::statusMessageRequested,
                this, &MainWindow::onStatusMessage);
    }

    activateModule(QStringLiteral("home"));
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::buildUi()
{
    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // 顶部标题条
    auto *titleBar = new QLabel(
        QStringLiteral("ADScaleSystem  ·  系统框架与模块导航"), central);
    titleBar->setObjectName(QStringLiteral("appTitleBar"));
    titleBar->setContentsMargins(20, 12, 20, 12);
    QFont titleFont = titleBar->font();
    titleFont.setPointSize(13);
    titleFont.setBold(true);
    titleBar->setFont(titleFont);
    layout->addWidget(titleBar);

    auto *body = new QWidget(central);
    auto *bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    m_navTree = new QTreeWidget(body);
    m_navTree->setObjectName(QStringLiteral("navTree"));
    m_navTree->setHeaderHidden(true);
    m_navTree->setRootIsDecorated(true);
    m_navTree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_navTree->setMinimumWidth(210);
    m_navTree->setMaximumWidth(260);
    m_navTree->setIndentation(14);
    connect(m_navTree, &QTreeWidget::itemClicked,
            this, &MainWindow::onNavigateTreeClicked);
    bodyLayout->addWidget(m_navTree);

    m_pages = new QStackedWidget(body);
    m_pages->setObjectName(QStringLiteral("pageStack"));
    bodyLayout->addWidget(m_pages, 1);

    layout->addWidget(body, 1);
    setCentralWidget(central);
}

void MainWindow::buildMenuAndToolbar()
{
    auto *fileMenu = menuBar()->addMenu(QStringLiteral("文件(&F)"));

    auto *homeAction = new QAction(QStringLiteral("概览"), this);
    homeAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+H")));
    connect(homeAction, &QAction::triggered, this, &MainWindow::onHomeTriggered);
    fileMenu->addAction(homeAction);

    auto *refreshAction = new QAction(QStringLiteral("刷新模块清单"), this);
    refreshAction->setShortcut(QKeySequence(QStringLiteral("F5")));
    connect(refreshAction, &QAction::triggered, this, &MainWindow::onRefreshTriggered);
    fileMenu->addAction(refreshAction);
    fileMenu->addSeparator();

    auto *quitAction = new QAction(QStringLiteral("退出(&Q)"), this);
    quitAction->setShortcut(QKeySequence::Quit);
    connect(quitAction, &QAction::triggered, this, &QWidget::close);
    fileMenu->addAction(quitAction);

    auto *helpMenu = menuBar()->addMenu(QStringLiteral("帮助(&H)"));
    auto *aboutAction = new QAction(QStringLiteral("关于"), this);
    connect(aboutAction, &QAction::triggered, this, &MainWindow::onAboutTriggered);
    helpMenu->addAction(aboutAction);

    auto *toolbar = addToolBar(QStringLiteral("主工具栏"));
    toolbar->setObjectName(QStringLiteral("mainToolBar"));
    toolbar->setMovable(false);
    toolbar->addAction(homeAction);
    toolbar->addAction(refreshAction);
    toolbar->addSeparator();
    toolbar->addAction(aboutAction);
}

void MainWindow::buildStatusBar()
{
    m_statusLabel = new QLabel(QStringLiteral("就绪"), this);
    m_moduleCountLabel = new QLabel(this);
    statusBar()->addWidget(m_statusLabel, 1);
    statusBar()->addPermanentWidget(m_moduleCountLabel);
}

void MainWindow::reloadNavigation()
{
    if (!m_navTree || !m_registry) {
        return;
    }
    m_navTree->clear();

    const QVector<ModuleCategory> categories{
        ModuleCategory::Overview, ModuleCategory::Patient,  ModuleCategory::Visit,
        ModuleCategory::Scale,    ModuleCategory::Query,    ModuleCategory::DataManagement,
        ModuleCategory::System};

    for (ModuleCategory category : categories) {
        const QVector<IModule *> modules = m_registry->modulesInCategory(category);
        if (modules.isEmpty()) {
            continue;
        }
        auto *group = new QTreeWidgetItem(m_navTree);
        group->setText(0, moduleCategoryName(category));
        group->setData(0, Qt::UserRole, QStringLiteral("__category__"));
        QFont groupFont = group->font(0);
        groupFont.setBold(true);
        group->setFont(0, groupFont);
        group->setForeground(0, QBrush(QColor(QStringLiteral("#3c4043"))));
        group->setFlags(group->flags() & ~Qt::ItemIsSelectable);

        for (IModule *module : modules) {
            auto *item = new QTreeWidgetItem(group);
            item->setText(0, module->title());
            item->setData(0, Qt::UserRole, module->id());
            item->setToolTip(0, QStringLiteral("%1\n状态：%2\n负责人：%3\n%4")
                                    .arg(module->description(),
                                         moduleStatusName(module->status()),
                                         module->owner(), module->plannedPhase()));
            item->setForeground(0, QBrush(QColor(statusColor(module->status()))));
        }
        group->setExpanded(true);
    }

    if (m_moduleCountLabel) {
        const int total = m_registry->count();
        m_moduleCountLabel->setText(QStringLiteral("模块总数：%1").arg(total));
    }
}

void MainWindow::selectNavItem(const QString &moduleId)
{
    if (!m_navTree) {
        return;
    }
    QTreeWidgetItemIterator it(m_navTree);
    while (*it) {
        QTreeWidgetItem *item = *it;
        if (item->data(0, Qt::UserRole).toString() == moduleId) {
            m_navTree->setCurrentItem(item);
            return;
        }
        ++it;
    }
}

bool MainWindow::activateModule(const QString &moduleId)
{
    if (!m_registry || !m_pages) {
        return false;
    }
    IModule *module = m_registry->find(moduleId);
    if (!module) {
        onStatusMessage(QStringLiteral("未找到模块：%1").arg(moduleId));
        return false;
    }

    QWidget *page = m_pageCache.value(moduleId, nullptr);
    if (!page) {
        page = module->createWidget(m_context, m_pages);
        if (!page) {
            return false;
        }
        if (auto *placeholder = qobject_cast<PlaceholderPage *>(page)) {
            connect(placeholder, &PlaceholderPage::backRequested,
                    this, &MainWindow::onHomeTriggered);
        }
        if (auto *home = qobject_cast<HomePage *>(page)) {
            connect(home, &HomePage::openModuleRequested,
                    this, &MainWindow::activateModule);
        }
        m_pageCache.insert(moduleId, page);
        m_pages->addWidget(page);
    }

    m_pages->setCurrentWidget(page);
    selectNavItem(moduleId);
    onStatusMessage(QStringLiteral("当前模块：%1（%2）")
                        .arg(module->title(), moduleStatusName(module->status())));
    return true;
}

QWidget *MainWindow::widgetFor(IModule *module)
{
    if (!module) {
        return nullptr;
    }
    QWidget *page = m_pageCache.value(module->id(), nullptr);
    if (!page) {
        page = module->createWidget(m_context, m_pages);
        if (page) {
            m_pageCache.insert(module->id(), page);
            m_pages->addWidget(page);
        }
    }
    return page;
}

void MainWindow::onNavigateTreeClicked(QTreeWidgetItem *item, int column)
{
    Q_UNUSED(column);
    if (!item) {
        return;
    }
    const QString id = item->data(0, Qt::UserRole).toString();
    if (id.isEmpty() || id == QStringLiteral("__category__")) {
        return;
    }
    activateModule(id);
}

void MainWindow::onHomeTriggered()
{
    activateModule(QStringLiteral("home"));
}

void MainWindow::onRefreshTriggered()
{
    reloadNavigation();
    m_pageCache.clear();
    while (m_pages->count() > 0) {
        QWidget *widget = m_pages->widget(0);
        m_pages->removeWidget(widget);
        widget->deleteLater();
    }
    activateModule(QStringLiteral("home"));
    onStatusMessage(QStringLiteral("模块清单已刷新"));
}

void MainWindow::onStatusMessage(const QString &message)
{
    if (m_statusLabel) {
        m_statusLabel->setText(message);
    }
}

void MainWindow::onAboutTriggered()
{
    QMessageBox::about(
        this,
        QStringLiteral("关于 ADScaleSystem"),
        QStringLiteral("老年痴呆症量表输入系统 — 第三阶段框架\n\n"
                       "版本：%1\n"
                       "技术栈：Qt 6 Widgets / C++ / CMake / SQLite（待接入）\n\n"
                       "本次交付：可运行 Qt 工程、主窗口框架、模块接口说明。\n"
                       "患者与量表业务由 B/C/D/E 通过模块接口接入。\n\n"
                       "所有内置演示数据均为虚构数据。")
            .arg(QString::fromLatin1(kApplicationVersion)));
}

} // namespace ads
