#ifndef THEME_H
#define THEME_H

#include <QColor>
#include <QFont>
#include <QString>

class QApplication;

namespace Theme {

namespace Color {
inline const QColor Navy("#0E3A5F");
inline const QColor Brand("#1668B3");
inline const QColor BrandDark("#0F4E86");
inline const QColor BrandLight("#EAF2FB");
inline const QColor BrandLine("#BFD9F2");
inline const QColor Background("#F4F6F9");
inline const QColor Surface("#FFFFFF");
inline const QColor Line("#DDE3EC");
inline const QColor LineSoft("#EDF1F6");
inline const QColor ScrollHandle("#CBD4E1");
inline const QColor HeaderBackground("#E8F0F8");
inline const QColor TextPrimary("#1F2937");
inline const QColor TextSecondary("#5B6779");
inline const QColor TextMuted("#98A3B3");
inline const QColor Success("#2E7D32");
inline const QColor SuccessBg("#E8F5E9");
inline const QColor Warning("#B26A00");
inline const QColor WarningBg("#FFF4E3");
inline const QColor Danger("#C62828");
inline const QColor DangerBg("#FDECEC");
}

namespace Size {
inline constexpr int WindowWidth = 1440;
inline constexpr int WindowHeight = 900;
inline constexpr int WindowMinWidth = 1280;
inline constexpr int WindowMinHeight = 760;
inline constexpr int SideBarWidth = 208;
inline constexpr int TopBarHeight = 56;
inline constexpr int ContentPaddingH = 20;
inline constexpr int ContentPaddingV = 18;
inline constexpr int NavWidth = 190;
inline constexpr int AssistWidth = 268;
inline constexpr int FormLabelWidth = 222;
inline constexpr int RowHeight = 36;
inline constexpr int ControlHeight = 32;
inline constexpr int TouchTarget = 44;
inline constexpr int Radius = 8;
inline constexpr int Gap = 8;
}

namespace Font {
inline constexpr int Base = 13;
inline constexpr int Small = 12;
inline constexpr int SectionTitle = 15;
inline constexpr int PageTitle = 18;
}

QFont baseFont();

QString styleSheet();

void apply(QApplication *app);

}

#endif
