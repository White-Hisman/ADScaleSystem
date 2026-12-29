#ifndef ADS_SCALEQUERYWINDOW_H
#define ADS_SCALEQUERYWINDOW_H

// 查询统计模块的界面壳（B，第六阶段）：包含「量表查询」与「量表统计」两页。
// 与患者模块同一做法：嵌入主窗口时用顶部切换条，独立运行时用侧栏，
// 便于单独验收界面与批量截图。

#include <QWidget>

#include <functional>

namespace ads {
class IAssessmentService;
}

class AssessmentQueryGateway;
class ScaleQueryPage;
class ScaleStatPage;

class QButtonGroup;
class QListWidget;
class QStackedWidget;

class ScaleQueryWindow : public QWidget
{
    Q_OBJECT

public:
    explicit ScaleQueryWindow(ads::IAssessmentService *service, bool embedded = false,
                              QWidget *parent = nullptr);
    explicit ScaleQueryWindow(bool embedded = false, QWidget *parent = nullptr);

    void showQuery();
    void showStat();
    void refreshAll();

    ScaleQueryPage *queryPage() const;
    ScaleStatPage *statPage() const;

    bool hasDataSource() const;

    // 跨模块跳转由外部注入（患者详情页与查询页共用同一口径），
    // 界面层不直接依赖 ModuleContext。
    void setActivationHandler(std::function<void(const QString &)> handler);
    void triggerOpenScale(const QString &patientUuid);

private:
    void setup(ads::IAssessmentService *service, bool embedded);
    QWidget *buildSideBar();
    QWidget *buildTabStrip();
    void syncNav(int index);

    AssessmentQueryGateway *m_gateway = nullptr;
    ScaleQueryPage *m_queryPage = nullptr;
    ScaleStatPage *m_statPage = nullptr;
    QStackedWidget *m_stack = nullptr;
    QListWidget *m_nav = nullptr;
    QButtonGroup *m_tabs = nullptr;
    bool m_embedded = false;
    std::function<void(const QString &)> m_activation;
};

#endif
