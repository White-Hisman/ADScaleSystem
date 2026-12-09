#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QHash>
#include <QMainWindow>
#include <QString>
#include <QVector>

class QAction;
class QLabel;
class QStackedWidget;
class QTreeWidget;
class QTreeWidgetItem;

namespace Ui {
class MainWindow;
}

namespace ads {
class ModuleContext;
class ModuleRegistry;
class IModule;

// 主窗口框架：
//  - 左侧按类别分组的模块导航（状态清晰可见）
//  - 右侧 QStackedWidget 承载各模块页面，页面按 id 懒加载并缓存
//  - 顶部菜单/工具栏，底部状态栏
// 所有模块通过 ModuleRegistry 注册，主窗口不直接依赖任何具体业务模块。
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(ModuleContext *context,
                        ModuleRegistry *registry,
                        QWidget *parent = nullptr);
    ~MainWindow() override;

    // 按 id 激活模块；返回 false 表示模块不存在。
    bool activateModule(const QString &moduleId);

public slots:
    void onNavigateTreeClicked(QTreeWidgetItem *item, int column);

private slots:
    void onHomeTriggered();
    void onRefreshTriggered();
    void onAboutTriggered();
    void onStatusMessage(const QString &message);

private:
    void buildUi();
    void buildMenuAndToolbar();
    void buildStatusBar();
    void reloadNavigation();
    QWidget *widgetFor(IModule *module);
    void selectNavItem(const QString &moduleId);

    Ui::MainWindow *ui = nullptr;
    ModuleContext *m_context = nullptr;
    ModuleRegistry *m_registry = nullptr;

    QTreeWidget *m_navTree = nullptr;
    QStackedWidget *m_pages = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_moduleCountLabel = nullptr;

    QHash<QString, QWidget *> m_pageCache;
    QVector<QString> m_navOrder; // 导航树顶层项对应的分类顺序
};

} // namespace ads

#endif // MAINWINDOW_H
