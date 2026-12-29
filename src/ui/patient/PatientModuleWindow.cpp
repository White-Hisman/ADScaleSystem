#include "PatientModuleWindow.h"

#include "PatientDetailPage.h"
#include "PatientFormPage.h"
#include "PatientListPage.h"
#include "PatientQueryPage.h"
#include "PatientServiceAdapter.h"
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

PatientModuleWindow::PatientModuleWindow(ads::IPatientService *service, bool embedded, QWidget *parent)
    : QWidget(parent)
{
    setup(service, embedded);
}

PatientModuleWindow::PatientModuleWindow(bool embedded, QWidget *parent)
    : QWidget(parent)
{
    setup(nullptr, embedded);
}

bool PatientModuleWindow::hasPatientService() const
{
    return m_repo && m_repo->isAvailable();
}

void PatientModuleWindow::setup(ads::IPatientService *service, bool embedded)
{
    // 唯一的患者数据入口：由 ModuleContext 注入的 IPatientService。
    m_repo = new PatientServiceAdapter(service);
    m_embedded = embedded;

    setObjectName(QStringLiteral("contentArea"));

    m_stack = new QStackedWidget(this);
    m_stack->setObjectName(QStringLiteral("contentArea"));

    m_listPage = new PatientListPage(m_repo, this);
    m_queryPage = new PatientQueryPage(m_repo, this);
    m_formPage = new PatientFormPage(m_repo, this);
    m_detailPage = new PatientDetailPage(m_repo, this);

    m_stack->addWidget(m_listPage);
    m_stack->addWidget(m_queryPage);
    m_stack->addWidget(m_formPage);
    m_stack->addWidget(m_detailPage);

    // 服务未接入时的显式提示：界面不再静默显示空列表。
    m_serviceNotice = new QLabel(this);
    m_serviceNotice->setObjectName(QStringLiteral("errorSummary"));
    m_serviceNotice->setWordWrap(true);
    m_serviceNotice->setText(
        QStringLiteral("未接入患者数据服务（IPatientService）：患者列表、查询、新增、编辑与删除"
                       "均从服务读取，请由数据层注册患者服务后使用。"));
    m_serviceNotice->setVisible(!m_repo->isAvailable());

    if (m_embedded) {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        layout->addWidget(buildTabStrip());
        if (m_serviceNotice->isVisible())
            layout->addWidget(m_serviceNotice);
        layout->addWidget(m_stack, 1);
    } else {
        setWindowTitle(QStringLiteral("老年痴呆症量表输入系统 · 患者管理"));
        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        layout->addWidget(buildSideBar());
        auto *right = new QVBoxLayout();
        right->setContentsMargins(0, 0, 0, 0);
        right->setSpacing(0);
        if (m_serviceNotice->isVisible())
            right->addWidget(m_serviceNotice);
        right->addWidget(m_stack, 1);
        layout->addLayout(right, 1);
    }

    connect(m_listPage, &PatientListPage::addRequested, this, &PatientModuleWindow::openCreate);
    connect(m_listPage, &PatientListPage::editRequested, this, &PatientModuleWindow::openEdit);
    connect(m_listPage, &PatientListPage::detailRequested, this, [this](const QString &code) {
        openDetail(code, 0);
    });

    connect(m_queryPage, &PatientQueryPage::detailRequested, this, [this](const QString &code) {
        openDetail(code, 1);
    });

    connect(m_formPage, &PatientFormPage::cancelled, this, &PatientModuleWindow::backToList);
    connect(m_formPage, &PatientFormPage::saved, this, [this](const QString &code) {
        m_listPage->refresh();
        m_queryPage->refresh();
        openDetail(code, 0);
    });

    connect(m_detailPage, &PatientDetailPage::editRequested, this, &PatientModuleWindow::openEdit);
    connect(m_detailPage, &PatientDetailPage::removedRequested, this, &PatientModuleWindow::backToList);
    connect(m_detailPage, &PatientDetailPage::backRequested, this, [this]() {
        m_stack->setCurrentIndex(m_detailReturn);
        syncNav(m_detailReturn);
    });

    if (m_nav) {
        connect(m_nav, &QListWidget::currentRowChanged, this, [this](int row) {
            if (row >= 0 && row <= 1) {
                m_listPage->refresh();
                m_queryPage->refresh();
                m_stack->setCurrentIndex(row);
            }
        });
    }

    m_stack->setCurrentIndex(0);
}

QWidget *PatientModuleWindow::buildSideBar()
{
    auto *sideBar = new QFrame(this);
    sideBar->setObjectName(QStringLiteral("sideBar"));
    sideBar->setFixedWidth(Theme::Size::SideBarWidth);

    auto *layout = new QVBoxLayout(sideBar);
    layout->setContentsMargins(16, 20, 16, 16);
    layout->setSpacing(12);

    auto *title = new QLabel(QStringLiteral("量表输入系统"), sideBar);
    title->setObjectName(QStringLiteral("pageTitle"));

    auto *subtitle = new QLabel(QStringLiteral("患者管理模块 · B"), sideBar);
    subtitle->setObjectName(QStringLiteral("muted"));

    m_nav = new QListWidget(sideBar);
    m_nav->setObjectName(QStringLiteral("navList"));
    m_nav->addItem(QStringLiteral("患者管理"));
    m_nav->addItem(QStringLiteral("患者查询"));
    m_nav->setCurrentRow(0);
    m_nav->setFocusPolicy(Qt::NoFocus);

    auto *footnote = new QLabel(
        QStringLiteral("患者数据经 IPatientService 读写\n持久化由数据服务提供（演示模式为虚构数据）"), sideBar);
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

QWidget *PatientModuleWindow::buildTabStrip()
{
    auto *bar = new QFrame(this);
    bar->setObjectName(QStringLiteral("subNavBar"));

    auto *layout = new QHBoxLayout(bar);
    layout->setContentsMargins(24, 12, 24, 0);
    layout->setSpacing(6);

    m_tabs = new QButtonGroup(this);
    m_tabs->setExclusive(true);

    const QStringList titles{QStringLiteral("患者列表"), QStringLiteral("患者查询")};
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
        if (id == 0) {
            m_listPage->refresh();
        } else {
            m_queryPage->refresh();
        }
        m_stack->setCurrentIndex(id);
    });

    return bar;
}

void PatientModuleWindow::syncNav(int index)
{
    if (m_nav && index >= 0 && index <= 1) {
        m_nav->setCurrentRow(index);
    }
    if (m_tabs) {
        m_tabs->setExclusive(false);
        const QList<QAbstractButton *> buttons = m_tabs->buttons();
        for (QAbstractButton *button : buttons) {
            button->setChecked(m_tabs->id(button) == index);
        }
        m_tabs->setExclusive(true);
    }
}

void PatientModuleWindow::showList()
{
    m_listPage->refresh();
    m_stack->setCurrentIndex(0);
    syncNav(0);
}

void PatientModuleWindow::showQuery()
{
    m_queryPage->refresh();
    m_stack->setCurrentIndex(1);
    syncNav(1);
}

PatientFormPage *PatientModuleWindow::formPage() const
{
    return m_formPage;
}

PatientDetailPage *PatientModuleWindow::detailPage() const
{
    return m_detailPage;
}

void PatientModuleWindow::openCreate()
{
    m_formPage->startCreate();
    m_stack->setCurrentIndex(2);
    syncNav(-1);
}

void PatientModuleWindow::openEdit(const QString &code)
{
    m_formPage->startEdit(code);
    m_stack->setCurrentIndex(2);
    syncNav(-1);
}

void PatientModuleWindow::openDetail(const QString &code, int returnIndex)
{
    m_detailReturn = returnIndex;
    m_detailPage->showPatient(code);
    m_stack->setCurrentIndex(3);
    syncNav(-1);
}

void PatientModuleWindow::backToList()
{
    m_listPage->refresh();
    m_queryPage->refresh();
    m_stack->setCurrentIndex(0);
    syncNav(0);
}