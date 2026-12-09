#include "PatientModuleWindow.h"

#include "PatientDetailPage.h"
#include "PatientFormPage.h"
#include "PatientListPage.h"
#include "PatientQueryPage.h"
#include "PatientStore.h"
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

PatientModuleWindow::PatientModuleWindow(bool embedded, QWidget *parent)
    : QWidget(parent)
    , m_store(new PatientStore())
    , m_embedded(embedded)
{
    setObjectName(QStringLiteral("contentArea"));

    m_stack = new QStackedWidget(this);
    m_stack->setObjectName(QStringLiteral("contentArea"));

    m_listPage = new PatientListPage(m_store, this);
    m_queryPage = new PatientQueryPage(m_store, this);
    m_formPage = new PatientFormPage(m_store, this);
    m_detailPage = new PatientDetailPage(m_store, this);

    m_stack->addWidget(m_listPage);
    m_stack->addWidget(m_queryPage);
    m_stack->addWidget(m_formPage);
    m_stack->addWidget(m_detailPage);

    if (m_embedded) {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        layout->addWidget(buildTabStrip());
        layout->addWidget(m_stack, 1);
    } else {
        setWindowTitle(QStringLiteral("老年痴呆症量表输入系统 · 患者管理"));
        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        layout->addWidget(buildSideBar());
        layout->addWidget(m_stack, 1);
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

    auto *footnote = new QLabel(QStringLiteral("阶段三演示版本\n数据为内存示例，未接数据库"), sideBar);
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