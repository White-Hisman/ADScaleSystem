#ifndef ADS_HOMEPAGE_H
#define ADS_HOMEPAGE_H

#include <QWidget>

class QLabel;
class QPushButton;
class QTableWidget;

namespace ads {

class ModuleContext;
class ModuleRegistry;

// 首页：概览、阶段说明和模块清单，明确区分可用/开发中/计划中。
class HomePage : public QWidget
{
    Q_OBJECT

public:
    explicit HomePage(ModuleContext *context, ModuleRegistry *registry, QWidget *parent = nullptr);

signals:
    void openModuleRequested(const QString &moduleId);

private slots:
    void openSelected();

private:
    void buildUi();
    void reloadModules();

    ModuleContext *m_context = nullptr;
    ModuleRegistry *m_registry = nullptr;
    QLabel *m_header = nullptr;
    QLabel *m_dbInfo = nullptr;
    QTableWidget *m_table = nullptr;
    QPushButton *m_open = nullptr;
};

} // namespace ads

#endif // ADS_HOMEPAGE_H
