#include "ScaleQueryWindow.h"

#include "ScaleQueryPage.h"
#include "ScaleStatPage.h"
#include "services/servicecontracts.h"
#include "ui/theme/Theme.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>

ScaleQueryWindow::ScaleQueryWindow(ads::IAssessmentService *service, bool embedded, QWidget *parent)
    : QWidget(parent)
{
    setup(service, embedded);
}

ScaleQueryWindow::ScaleQueryWindow(bool embedded, QWidget *parent)
    : QWidget(parent)
{
    setup(nullptr, embedded);
}

bool ScaleQueryWindow::hasDataSource() const
{
    return m_gateway && m_gateway->isAvailable();
}

void ScaleQueryWindow::setActivationHandler(std::function<void(const QString &)> handler)
{
    m_activation = std::move(handler);
}

void ScaleQueryWindow::triggerOpenScale(const QString &patientUuid)
{
    if (m_activation && !patientUuid.isEmpty())
        m_activation(patientUuid);
}

void ScaleQueryWindow::setup(ads::IAssessmentService *service, bool embedded)
{
    m_gateway = new AssessmentQueryGateway(service);
    m_embedded = embedded;

    setObjectName(QStringLiteral("contentArea"));

    m_stack = new QStackedWidget(this);
    m_stack->setObjectName(QStringLiteral("contentArea"));

    m_queryPage = new ScaleQueryPage(m_gateway, this);
    m_statPage = new ScaleStatPage(m_gateway, this);

    m_stack->addWidget(m_queryPage);
    m_stack->addWidget(m_statPage);

    if (m_embedded) {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        layout->addWidget(buildTabStrip());
        layout->addWidget(m_stack, 1);
    } else {
        setWindowTitle(QStringLiteral("老年痴呆症量表输入系统 · 查询统计"));
        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        layout->addWidget(buildSideBar());
        layout->addWidget(m_stack, 1);
    }

    connect(m_queryPage, &ScaleQueryPage::openScaleRequested,
            this, &ScaleQueryWindow::triggerOpenScale);
    connect(m_statPage, &ScaleStatPage::openScaleRequested,
            this, &ScaleQueryWindow::triggerOpenScale);

    if (m_nav) {
        connect(m_nav, &QListWidget::currentRowChanged, this, [this](int row) {
            if (row < 0 || row > 1)
                return;
            if (row == 0)
                m_queryPage->refresh();
            else
                m_statPage->refresh();
            m_stack->setCurrentIndex(row);
        });
    }

    m_stack->setCurrentIndex(0);
}

QWidget *ScaleQueryWindow::buildSideBar()
{
    auto *sideBar = new QFrame(this);
    sideBar->setObjectName(QStringLiteral("sideBar"));
    sideBar->setFixedWidth(Theme::Size::SideBarWidth);

    auto *layout = new QVBoxLayout(sideBar);
    layout->setContentsMargins(16, 20, 16, 16);
    layout->setSpacing(12);

    auto *title = new QLabel(QStringLiteral("量表输入系统"), sideBar);
    title->setObjectName(QStringLiteral("pageTitle"));

    auto *subtitle = new QLabel(QStringLiteral("查询统计模块 · B"), sideBar);
    subtitle->setObjectName(QStringLiteral("muted"));

    m_nav = new QListWidget(sideBar);
    m_nav->setObjectName(QStringLiteral("navList"));
    m_nav->addItem(QStringLiteral("量表查询"));
    m_nav->addItem(QStringLiteral("量表统计"));
    m_nav->setCurrentRow(0);
    m_nav->setFocusPolicy(Qt::NoFocus);

    auto *footnote = new QLabel(
        QStringLiteral("答卷来源：\nIAssessmentService\n未注册时读统一库"), sideBar);
    footnote->setObjectName(QStringLiteral("muted"));
    footnote->setWordWrap(true);

    layout->addWidget(title);
    layout->addWidget(subtitle);
    layout->addSpacing(8);
    layout->addWidget(m_nav);
    layout->addStretch(1);
    layout->addWidget(footnote);

    return sideBar;
}

QWidget *ScaleQueryWindow::buildTabStrip()
{
    auto *bar = new QFrame(this);
    bar->setObjectName(QStringLiteral("subNavBar"));

    auto *layout = new QHBoxLayout(bar);
    layout->setContentsMargins(24, 12, 24, 0);
    layout->setSpacing(6);

    m_tabs = new QButtonGroup(this);
    m_tabs->setExclusive(true);

    const QStringList titles{QStringLiteral("量表查询"), QStringLiteral("量表统计")};
    for (int i = 0; i < titles.size(); ++i) {
        auto *button = new QPushButton(titles.at(i), bar);
        button->setObjectName(QStringLiteral("segButton"));
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setFocusPolicy(Qt::NoFocus);
        m_tabs->addButton(button, i);
        layout->addWidget(button);
    }
    layout->addStretch(1);

    m_tabs->button(0)->setChecked(true);

    connect(m_tabs, &QButtonGroup::idClicked, this, [this](int id) {
        if (id == 0)
            m_queryPage->refresh();
        else
            m_statPage->refresh();
        m_stack->setCurrentIndex(id);
    });

    return bar;
}

void ScaleQueryWindow::syncNav(int index)
{
    if (m_nav && index >= 0 && index <= 1)
        m_nav->setCurrentRow(index);

    if (m_tabs) {
        m_tabs->setExclusive(false);
        const QList<QAbstractButton *> buttons = m_tabs->buttons();
        for (QAbstractButton *button : buttons)
            button->setChecked(m_tabs->id(button) == index);
        m_tabs->setExclusive(true);
    }
}

void ScaleQueryWindow::showQuery()
{
    m_queryPage->refresh();
    m_stack->setCurrentIndex(0);
    syncNav(0);
}

void ScaleQueryWindow::showStat()
{
    m_statPage->refresh();
    m_stack->setCurrentIndex(1);
    syncNav(1);
}

void ScaleQueryWindow::refreshAll()
{
    m_queryPage->refresh();
    m_statPage->refresh();
}

ScaleQueryPage *ScaleQueryWindow::queryPage() const
{
    return m_queryPage;
}

ScaleStatPage *ScaleQueryWindow::statPage() const
{
    return m_statPage;
}
