#ifndef SHELLUTIL_H
#define SHELLUTIL_H

#include <QString>
#include <QWidget>

class QApplication;
class QFrame;
class QLabel;
class QListWidget;

// 主题入口：委托给 ThemeEngine（Radix Colors 色阶重写 B 的 app.qss）。
// 保留这个函数名是为了不改动调用方。
void applyTheme(QApplication *app);

// B 风格的状态徽标：QLabel + state 属性（draft / done / empty）。
QLabel *makeBadge(const QString &text, const QString &state, QWidget *parent);

// B 风格的深蓝侧边栏：标题 + 导航列表。navOut 返回导航列表供页面切换使用。
QFrame *makeSideBar(const QString &title, QListWidget **navOut, QWidget *parent);

// 通用占位页（pageTitle + muted 说明）。
QWidget *makePlaceholderPage(const QString &title, const QString &description);

#endif
