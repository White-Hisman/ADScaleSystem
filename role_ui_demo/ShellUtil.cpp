#include "ShellUtil.h"

#include "ThemeEngine.h"

#include <QApplication>
#include <QFrame>
#include <QLabel>
#include <QListWidget>
#include <QVBoxLayout>

void applyTheme(QApplication *app)
{
    theme::apply(app, theme::Mode::Light);
}

QLabel *makeBadge(const QString &text, const QString &state, QWidget *parent)
{
    return theme::makeBadge(text, state, parent);
}

QFrame *makeSideBar(const QString &title, QListWidget **navOut, QWidget *parent)
{
    auto *sideBar = new QFrame(parent);
    sideBar->setObjectName(QStringLiteral("sideBar"));
    sideBar->setFixedWidth(208);   // 与 B 的 Theme::Size::SideBarWidth 一致

    auto *layout = new QVBoxLayout(sideBar);
    layout->setContentsMargins(0, 18, 0, 12);
    layout->setSpacing(10);

    auto *titleLabel = new QLabel(title, sideBar);
    // 用 objectName 交给样式表，主题切换时自动跟随（不写死颜色）。
    titleLabel->setObjectName(QStringLiteral("sideBarTitle"));
    layout->addWidget(titleLabel);

    auto *nav = new QListWidget(sideBar);
    nav->setObjectName(QStringLiteral("navList"));
    nav->setFrameShape(QFrame::NoFrame);
    layout->addWidget(nav, 1);

    if (navOut) {
        *navOut = nav;
    }
    return sideBar;
}

QWidget *makePlaceholderPage(const QString &title, const QString &description)
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("contentArea"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *titleLabel = new QLabel(title, page);
    titleLabel->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(titleLabel);

    auto *descLabel = new QLabel(description, page);
    descLabel->setObjectName(QStringLiteral("muted"));
    descLabel->setWordWrap(true);
    layout->addWidget(descLabel);

    layout->addStretch(1);
    return page;
}
