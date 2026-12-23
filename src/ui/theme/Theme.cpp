#include "ui/theme/Theme.h"

#include <QApplication>
#include <QFile>
#include <QFont>

namespace Theme {

QFont baseFont()
{
    QFont font;
    font.setFamilies({
        QStringLiteral("Microsoft YaHei UI"),
        QStringLiteral("Microsoft YaHei"),
        QStringLiteral("PingFang SC"),
        QStringLiteral("Noto Sans CJK SC"),
        QStringLiteral("Source Han Sans SC")
    });
    font.setPixelSize(Font::Base);
    return font;
}

QString styleSheet()
{
    QFile file(QStringLiteral(":/styles/app.qss"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }
    return QString::fromUtf8(file.readAll());
}

void apply(QApplication *app)
{
    if (app == nullptr) {
        return;
    }
    app->setFont(baseFont());
    app->setStyleSheet(styleSheet());
}

}
