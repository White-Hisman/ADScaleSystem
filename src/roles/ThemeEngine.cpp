#include "ThemeEngine.h"

#include <QAbstractScrollArea>
#include <QApplication>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QLabel>
#include <QPalette>
#include <QRegularExpression>
#include <QStyle>
#include <QHash>

namespace theme {

namespace {

// ---------------------------------------------------------------------------
// Radix Colors 色阶（数值内联，来源见 docs 下的资源评估）。
// Radix 的 12 级约定：1-2 背景、3-5 组件底、6-8 边框、9-10 实心、11-12 文字。
// ---------------------------------------------------------------------------
struct Scale {
    const char *light;
    const char *dark;
};

const Scale kSlate[] = {
    {"#fcfcfd", "#111113"}, {"#f9f9fb", "#18191b"}, {"#f0f0f3", "#212225"},
    {"#e8e8ec", "#272a2d"}, {"#e0e1e6", "#2e3135"}, {"#d9d9e0", "#363a3f"},
    {"#cdced6", "#43484e"}, {"#b9bbc6", "#5a6169"}, {"#8b8d98", "#696e77"},
    {"#80838d", "#777b84"}, {"#60646c", "#b0b4ba"}, {"#1c2024", "#edeef0"},
};

const Scale kBlue[] = {
    {"#fbfdff", "#0d1520"}, {"#f4faff", "#111927"}, {"#e6f4fe", "#0d2847"},
    {"#d5efff", "#003362"}, {"#c2e5ff", "#004074"}, {"#acd8fc", "#104d87"},
    {"#8ec8f6", "#205d9e"}, {"#5eb1ef", "#2870bd"}, {"#0090ff", "#0090ff"},
    {"#0588f0", "#3b9eff"}, {"#0d74ce", "#70b8ff"}, {"#113264", "#c2e6ff"},
};

const Scale kGreen[] = {
    {"#fbfefc", "#0e1512"}, {"#f4fbf6", "#121b17"}, {"#e6f6eb", "#132d21"},
    {"#d6f1df", "#113b29"}, {"#c4e8d1", "#174933"}, {"#adddc0", "#20573e"},
    {"#8eceaa", "#28684a"}, {"#5bb98b", "#2f7c57"}, {"#30a46c", "#30a46c"},
    {"#2b9a66", "#33b074"}, {"#218358", "#3dd68c"}, {"#193b2d", "#b1f1cb"},
};

const Scale kAmber[] = {
    {"#fefdfb", "#16120c"}, {"#fefbe9", "#1d180f"}, {"#fff7c2", "#302008"},
    {"#ffee9c", "#3f2700"}, {"#fbe577", "#4d3000"}, {"#f3d673", "#5c3d05"},
    {"#e9c162", "#714f19"}, {"#e2a336", "#8f6424"}, {"#ffc53d", "#ffc53d"},
    {"#ffba18", "#ffd60a"}, {"#ab6400", "#ffca16"}, {"#4f3422", "#ffe7b3"},
};

const Scale kRed[] = {
    {"#fffcfc", "#191111"}, {"#fff7f7", "#201314"}, {"#feebec", "#3b1219"},
    {"#ffdbdc", "#500f1c"}, {"#ffcdce", "#611623"}, {"#fdbdbe", "#72232d"},
    {"#f4a9aa", "#8c333a"}, {"#eb8e90", "#b54548"}, {"#e5484d", "#e5484d"},
    {"#dc3e42", "#ec5d5e"}, {"#ce2c31", "#ff9592"}, {"#641723", "#ffd1d9"},
};

// 侧栏专用色阶：浅色模式是深蓝底，深色模式仍然要保持深色底，
// 所以不能复用 accentDeep（它在深色板里是浅蓝，用于标题文字）。
// 数值仍取自 Radix Colors 的 blue / slate 色阶，只是两侧取不同步骤。
const Scale kSideBar[] = {
    {"#113264", "#111927"},   // sideBarBg       blue12 / blue2
    {"#0d74ce", "#003362"},   // sideBarHover    blue11 / blue4
    {"#0090ff", "#104d87"},   // sideBarSelected blue9  / blue6
    {"#8ec8f6", "#70b8ff"},   // sideBarText     blue7  / blue11
    {"#fcfcfd", "#edeef0"},   // sideBarTitle    slate1 / slate12
};

QString pick(const Scale *scale, int step, Mode mode)
{
    const Scale &s = scale[step - 1];
    return QString::fromLatin1(mode == Mode::Light ? s.light : s.dark);
}

// 语义 token -> 取值函数。step 从 1 到 12。
struct TokenDef {
    const Scale *scale;
    int step;
};

const QHash<QString, TokenDef> &tokenTable()
{
    static const QHash<QString, TokenDef> table = {
        // 中性色：背景 / 边框 / 文字
        {QStringLiteral("appBg"),        {kSlate, 2}},   // 窗口底
        {QStringLiteral("surface"),      {kSlate, 1}},   // 卡片、输入框底
        {QStringLiteral("surfaceSubtle"),{kSlate, 2}},   // 次级底（表头、斑马纹）
        {QStringLiteral("border"),       {kSlate, 6}},
        {QStringLiteral("borderSubtle"), {kSlate, 4}},
        {QStringLiteral("borderStrong"), {kSlate, 8}},
        {QStringLiteral("text"),         {kSlate, 12}},
        {QStringLiteral("textMuted"),    {kSlate, 11}},
        {QStringLiteral("textSubtle"),   {kSlate, 9}},
        {QStringLiteral("textOnAccent"), {kSlate, 1}},

        // 品牌蓝
        {QStringLiteral("accent"),        {kBlue, 9}},   // 实心按钮
        {QStringLiteral("accentHover"),   {kBlue, 10}},
        {QStringLiteral("accentPressed"), {kBlue, 11}},
        {QStringLiteral("accentText"),    {kBlue, 11}},  // 链接色、按钮文字
        {QStringLiteral("accentSoft"),    {kBlue, 3}},   // 选中底、悬停底
        {QStringLiteral("accentSoftHover"),{kBlue, 4}},
        {QStringLiteral("accentBorder"),  {kBlue, 7}},
        {QStringLiteral("accentDeep"),    {kBlue, 12}},  // 标题、侧栏深色

        // 状态色
        {QStringLiteral("successText"),   {kGreen, 11}},
        {QStringLiteral("successBg"),     {kGreen, 3}},
        {QStringLiteral("successBorder"), {kGreen, 7}},
        {QStringLiteral("warningText"),   {kAmber, 11}},
        {QStringLiteral("warningBg"),     {kAmber, 3}},
        {QStringLiteral("warningBorder"), {kAmber, 7}},
        {QStringLiteral("dangerText"),    {kRed, 11}},
        {QStringLiteral("dangerBg"),      {kRed, 3}},
        {QStringLiteral("dangerBorder"),  {kRed, 7}},

        // 侧栏（浅色深蓝底 / 深色仍为深底）
        {QStringLiteral("sideBarBg"),       {kSideBar, 1}},
        {QStringLiteral("sideBarHover"),    {kSideBar, 2}},
        {QStringLiteral("sideBarSelected"), {kSideBar, 3}},
        {QStringLiteral("sideBarText"),     {kSideBar, 4}},
        {QStringLiteral("sideBarTitle"),    {kSideBar, 5}},
    };
    return table;
}

// ---------------------------------------------------------------------------
// B 的 app.qss 硬编码颜色 -> 语义 token。
// 键是 qss 里出现的原始颜色（大写），值是 token 名。
// 同一颜色在不同语义位置需要区分时，用 selector 级别的覆盖（见下）。
// ---------------------------------------------------------------------------
const QHash<QString, QString> &colorMap()
{
    static const QHash<QString, QString> map = {
        {QStringLiteral("#FFFFFF"), QStringLiteral("surface")},
        {QStringLiteral("#F4F6F9"), QStringLiteral("appBg")},
        {QStringLiteral("#FBFCFE"), QStringLiteral("surfaceSubtle")},
        {QStringLiteral("#E8F0F8"), QStringLiteral("surfaceSubtle")},
        {QStringLiteral("#EDF1F6"), QStringLiteral("borderSubtle")},
        {QStringLiteral("#E6ECF4"), QStringLiteral("borderSubtle")},
        {QStringLiteral("#DDE3EC"), QStringLiteral("border")},
        {QStringLiteral("#CBD4E1"), QStringLiteral("borderStrong")},
        {QStringLiteral("#98A3B3"), QStringLiteral("textSubtle")},
        {QStringLiteral("#5B6779"), QStringLiteral("textMuted")},
        {QStringLiteral("#1F2937"), QStringLiteral("text")},

        {QStringLiteral("#1668B3"), QStringLiteral("accent")},
        {QStringLiteral("#0F4E86"), QStringLiteral("accentHover")},
        {QStringLiteral("#0E3A5F"), QStringLiteral("accentDeep")},
        {QStringLiteral("#EAF2FB"), QStringLiteral("accentSoft")},
        {QStringLiteral("#BFD9F2"), QStringLiteral("accentBorder")},

        {QStringLiteral("#C62828"), QStringLiteral("dangerText")},
        {QStringLiteral("#FDECEC"), QStringLiteral("dangerBg")},
        {QStringLiteral("#F3C0C0"), QStringLiteral("dangerBorder")},
        {QStringLiteral("#2E7D32"), QStringLiteral("successText")},
        {QStringLiteral("#E8F5E9"), QStringLiteral("successBg")},
        {QStringLiteral("#BFE3C1"), QStringLiteral("successBorder")},
        {QStringLiteral("#B26A00"), QStringLiteral("warningText")},
        {QStringLiteral("#FFF4E3"), QStringLiteral("warningBg")},
        {QStringLiteral("#F0D3A6"), QStringLiteral("warningBorder")},
    };
    return map;
}

// 需要按选择器区分语义的颜色覆盖。
// 形如 "selector 片段" -> { 原始颜色 -> token }。
// 例：侧栏底色 #0E3A5F 在 B 的 qss 里既是侧栏背景也是标题文字，
// 但深色模式下两者必须分开（侧栏要更深、标题要变浅）。
struct Override {
    const char *selector;
    const char *color;
    const char *token;
};

const Override kOverrides[] = {
    // 侧栏：底色、悬停、选中、未选中文字都走侧栏专用 token
    {"QFrame#sideBar",              "#0E3A5F", "sideBarBg"},
    {"QListWidget#navList::item:hover",    "#0F4E86", "sideBarHover"},
    {"QListWidget#navList::item:selected", "#1668B3", "sideBarSelected"},
    {"QListWidget#navList::item",          "#BFD9F2", "sideBarText"},
    {"QListWidget#navList::item:hover",    "#FFFFFF", "sideBarTitle"},
    {"QListWidget#navList::item:selected", "#FFFFFF", "sideBarTitle"},

    // 标题类文字：浅色模式用深蓝，深色模式用浅蓝
    {"QLabel#pageTitle",    "#0E3A5F", "accentDeep"},
    {"QLabel#sectionTitle", "#0E3A5F", "accentDeep"},
    {"QLabel#statValue",    "#0E3A5F", "accentDeep"},
    {"QLabel#stopwatchValue", "#0E3A5F", "accentDeep"},
    {"QGroupBox::title",    "#0E3A5F", "accentDeep"},
    {"QHeaderView::section","#0E3A5F", "accentDeep"},
    {"QTabBar::tab:selected", "#0E3A5F", "accentDeep"},
    {"QMenu::item:selected",  "#0E3A5F", "accentDeep"},
    {"QLabel#matrixGroup",    "#0E3A5F", "sideBarBg"},
    {"QPushButton#primary:pressed", "#0E3A5F", "accentPressed"},

    // 实心按钮上的文字
    {"QPushButton#primary",     "#FFFFFF", "textOnAccent"},
    {"QPushButton#primary:hover", "#FFFFFF", "textOnAccent"},
    {"QPushButton#primary:pressed", "#FFFFFF", "textOnAccent"},
    {"QPushButton#primary:disabled", "#FFFFFF", "textOnAccent"},
    {"QPushButton#segButton:checked", "#FFFFFF", "textOnAccent"},
    {"QLabel#matrixGroup",      "#FFFFFF", "sideBarTitle"},
    {"QToolTip",                "#FFFFFF", "textOnAccent"},

    // 危险按钮文字用 dangerText，边框也用它（默认映射已对，这里显式加固）
    {"QPushButton#danger", "#C62828", "dangerText"},
};

QString tokenValue(const QString &name, Mode mode)
{
    const auto it = tokenTable().constFind(name);
    if (it == tokenTable().constEnd()) {
        return name;
    }
    return pick(it->scale, it->step, mode);
}

// 逐条声明替换：只在 color/background/border 这类属性里换颜色，
// 避免误伤注释和其他内容。
QString replaceInDeclaration(const QString &decl, const QString &selector, Mode mode)
{
    static const QRegularExpression colorRe(
        QStringLiteral("#[0-9A-Fa-f]{6}"));

    QString result;
    int pos = 0;
    auto it = colorRe.globalMatch(decl);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        const QString raw = match.captured(0).toUpper();
        result += decl.mid(pos, match.capturedStart() - pos);

        QString tokenName = colorMap().value(raw);
        // 选择器级覆盖优先（后面的覆盖前面的，顺序即优先级）
        for (const Override &ov : kOverrides) {
            if (selector.contains(QLatin1String(ov.selector), Qt::CaseInsensitive)
                && raw == QLatin1String(ov.color)) {
                tokenName = QLatin1String(ov.token);
            }
        }
        result += tokenName.isEmpty() ? raw : tokenValue(tokenName, mode);
        pos = match.capturedEnd();
    }
    result += decl.mid(pos);
    return result;
}

Mode g_mode = Mode::Light;

// 主题切换时，已经存在的窗口不会自动重新应用调色板；QScrollArea 的 viewport
// 尤其容易残留旧底色（QSS 里没有背景规则的普通 QWidget 靠 palette 取色），
// 于是出现「白底 + 深色卡片 + 浅色字看不清」和标签栏间隙黑竖条。
// 这里递归刷新现存控件树，让 stylesheet 与 palette 同步生效。
void refreshWidgetTree(QWidget *widget, const QPalette &palette)
{
    if (!widget) {
        return;
    }
    widget->setPalette(palette);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();

    for (QObject *child : widget->children()) {
        if (auto *childWidget = qobject_cast<QWidget *>(child)) {
            refreshWidgetTree(childWidget, palette);
        }
    }
    if (auto *scrollArea = qobject_cast<QAbstractScrollArea *>(widget)) {
        // viewport 有时不作为 children() 里的 QWidget 直接可见，显式再刷一次。
        refreshWidgetTree(scrollArea->viewport(), palette);
    }
}

} // namespace

QString token(const QString &name)
{
    return tokenValue(name, g_mode);
}

StatusColor statusColor(const QString &kind)
{
    StatusColor c;
    c.fg = token(kind + QStringLiteral("Text"));
    c.bg = token(kind + QStringLiteral("Bg"));
    c.border = token(kind + QStringLiteral("Border"));
    return c;
}

QString buildStyleSheet(Mode mode)
{
    QFile file(QStringLiteral(":/styles/app.qss"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }
    const QString source = QString::fromUtf8(file.readAll());
    file.close();

    // 按“选择器 { 声明 }”切块，块内逐条声明替换颜色。
    // qss 结构简单（无嵌套），用大括号配对扫描即可。
    QString out;
    int i = 0;
    const int n = source.size();
    while (i < n) {
        const int open = source.indexOf(QLatin1Char('{'), i);
        if (open < 0) {
            out += source.mid(i);
            break;
        }
        const int close = source.indexOf(QLatin1Char('}'), open);
        if (close < 0) {
            out += source.mid(i);
            break;
        }
        const QString selector = source.mid(i, open - i);
        const QString body = source.mid(open + 1, close - open - 1);

        out += selector;
        out += QLatin1Char('{');

        // 块内按分号切声明；保留原有换行与缩进。
        int start = 0;
        while (start < body.size()) {
            int semi = body.indexOf(QLatin1Char(';'), start);
            if (semi < 0) {
                semi = body.size();
            }
            const QString decl = body.mid(start, semi - start);
            out += replaceInDeclaration(decl, selector, mode);
            if (semi < body.size()) {
                out += QLatin1Char(';');
            }
            start = semi + 1;
        }

        out += QLatin1Char('}');
        i = close + 1;
    }

    // 追加演示工程自己的补充样式（字体栈、聚焦环、滚动条细化）。
    out += QStringLiteral(R"(
/* ---- 角色界面补充样式（Radix Colors + Inter） ---- */

QWidget {
    font-family: "Inter", "Microsoft YaHei UI", "Microsoft YaHei", "PingFang SC", "Noto Sans CJK SC";
    font-size: 13px;
}

QLabel#sideBarTitle {
    color: %3;
    font-size: 15px;
    font-weight: 600;
    padding: 0 20px;
    background: transparent;
}
QLabel#pageTitle, QLabel#sectionTitle, QLabel#statValue {
    letter-spacing: -0.2px;
}

QPushButton#primary, QPushButton#segButton:checked {
    font-weight: 600;
}

/* 卡片：必须写完整的 border 声明。
   只写 border-radius 而不写 border 时，Qt 会用默认画笔补一个黑色边框。 */
QFrame#card, QFrame#panel, QFrame#actionBar {
    background-color: %4;
    border: 1px solid %5;
    border-radius: 10px;
}

/* 表单滚动区：内容与视口都铺窗口底色，避免卡片间隙露出黑色 */
QWidget#formScrollContent, QWidget#contentArea {
    background-color: %6;
}

/* 滚动区视口与标签栏：显式铺底色，主题来回切换时不残留旧主题颜色，
   也不会在标签之间露出黑 / 白竖条。 */
QScrollArea, QScrollArea > QWidget, QScrollArea > QWidget > QWidget {
    background-color: %6;
    border: none;
}
QTabBar {
    background-color: %6;
}
QTabBar::tab {
    margin-right: 0;
}

QFrame#questionCard {
    background-color: %4;
    border: none;
    border-radius: 10px;
}

QLabel#questionSeq {
    background-color: %7;
    color: %8;
    border-radius: 12px;
    font-size: 12px;
    font-weight: 600;
}

QLabel#questionText {
    color: %9;
    font-size: 14px;
    font-weight: 600;
}

/* 选项按钮：未选为描边，选中为实心浅蓝底 + 加粗，不靠边框粗细区分 */
QPushButton#optionButton {
    background-color: %4;
    border: 1px solid %5;
    border-radius: 8px;
    color: %10;
    font-size: 13px;
    padding: 6px 10px;
    text-align: center;
}
QPushButton#optionButton:hover {
    border-color: %11;
    background-color: %7;
}
QPushButton#optionButton:checked {
    background-color: %7;
    border: 1px solid %11;
    color: %8;
    font-weight: 600;
}

QProgressBar#scaleProgress {
    border: none;
    border-radius: 4px;
    background-color: %5;
    min-height: 8px;
    max-height: 8px;
}
QProgressBar#scaleProgress::chunk {
    border-radius: 4px;
    background-color: %11;
}

/* 填写人选择：两张大卡，选中态用实心浅蓝底 + 强调边框 */
QPushButton#whoButton {
    background-color: %4;
    border: 1px solid %5;
    border-radius: 10px;
    color: %9;
    font-size: 14px;
    padding: 14px 18px;
    text-align: left;
}
QPushButton#whoButton:hover {
    border-color: %11;
    background-color: %7;
}
QPushButton#whoButton:checked {
    background-color: %7;
    border: 2px solid %11;
    color: %8;
    font-weight: 600;
}

QHeaderView::section {
    font-weight: 600;
}

QLineEdit:focus, QTextEdit:focus, QPlainTextEdit:focus, QComboBox:focus,
QSpinBox:focus, QDoubleSpinBox:focus, QDateEdit:focus, QTimeEdit:focus {
    border-width: 2px;
    padding: 0 7px;
}

QScrollBar::handle:vertical, QScrollBar::handle:horizontal {
    background: %1;
}
QScrollBar::handle:vertical:hover, QScrollBar::handle:horizontal:hover {
    background: %2;
}

/* 日历弹窗（QDateEdit 的 calendarPopup）。
   QCalendarWidget 内部就是一个 QTableView + QHeaderView，会继承上面
   QHeaderView::section 的 padding: 8px 与 QTableView::item 的 padding: 6px 8px，
   7 列窄格里放不下，星期名就被压成 "…"。这里单独收紧。 */
QCalendarWidget QHeaderView::section {
    padding: 2px 0;
    font-weight: 600;
    font-size: 12px;
    background-color: transparent;
    color: %9;
    border: none;
    border-bottom: 1px solid %5;
}
QCalendarWidget QAbstractItemView {
    padding: 0;
    border: none;
    border-radius: 8px;
    background-color: %4;
    color: %9;
    selection-background-color: %7;
    selection-color: %8;
    outline: none;
}
QCalendarWidget QAbstractItemView::item {
    padding: 0;
    border: none;
}
QCalendarWidget QToolButton {
    min-height: 24px;
    padding: 0 6px;
    color: %9;
}
QCalendarWidget QToolButton:hover {
    background-color: %7;
}
QCalendarWidget QSpinBox {
    min-height: 24px;
    padding: 0 4px;
}
QCalendarWidget QMenu {
    background-color: %4;
    border: 1px solid %5;
}
QCalendarWidget QMenu::item:selected {
    background-color: %7;
    color: %8;
}
QListWidget#neuropsychScaleList {
    background: %4; border: 1px solid %5; border-radius: 8px; padding: 3px;
}
QListWidget#neuropsychScaleList::item {
    min-height: 32px; padding: 2px 8px; border-radius: 5px; color: %9;
}
QListWidget#neuropsychScaleList::item:hover { background: %7; }
QListWidget#neuropsychScaleList::item:selected {
    background: %7; color: %8; font-weight: 700; border-left: 3px solid %11;
}
QLabel#fieldSeq {
    background: %7; color: %9; border-radius: 6px;
    font-size: 15px; font-weight: 600; padding: 0 3px;
}
QLabel#fieldCaption {
    color: %9; font-size: 17px; font-weight: 700; padding: 4px 0;
}
QRadioButton, QCheckBox {
    color: %9; font-size: 15px; padding: 6px 9px; min-height: 26px;
    border: 2px solid transparent; border-radius: 7px; spacing: 7px;
}
QRadioButton:hover, QCheckBox:hover { background-color: %7; }
QRadioButton:checked, QCheckBox:checked {
    color: %9; background-color: %7; border-color: %11; font-weight: 700;
}
QRadioButton::indicator, QCheckBox::indicator {
    width: 14px; height: 14px; background: %4; border: 1px solid %1;
}
QRadioButton::indicator { border-radius: 8px; }
QCheckBox::indicator { border-radius: 3px; }
QRadioButton::indicator:checked, QCheckBox::indicator:checked {
    background: %11; border: 2px solid %4; width: 12px; height: 12px;
}
QRadioButton[unanswered="true"]:checked { color: %10; background: %6; border-color: %5; font-weight: 400; }
QRadioButton[unanswered="true"]::indicator:checked { background: %10; }
QRadioButton:focus, QCheckBox:focus { border-color: %8; }
QRadioButton:disabled:unchecked, QCheckBox:disabled:unchecked { color: %10; }
QFrame#fieldRow { padding: 8px 0; border: none; border-bottom: 1px solid %5; }
QFrame#fieldRow:hover { background: %6; border-radius: 6px; }
#clinicalModulePage QLabel#scaleTitle { font-size: 17px; font-weight: 600; color: %9; }
#clinicalModulePage QGroupBox#questionGroup {
    background: %4; border: 1px solid %5; border-radius: 10px;
    margin-top: 6px; padding-top: 26px;
}
#clinicalModulePage QGroupBox#questionGroup:hover { border-color: %1; }
#clinicalModulePage QGroupBox#questionGroup::title {
    subcontrol-origin: padding; subcontrol-position: top left;
    left: 18px; top: 12px; padding: 0; color: %8; font-size: 14px; font-weight: 600;
}
#clinicalModulePage QLabel#groupHint { color: %10; font-size: 12px; padding: 2px 0 3px; }
#clinicalModulePage QWidget#childQuestion { border-left: 2px solid %5; }
#clinicalModulePage #childQuestion QLabel#fieldCaption { font-size: 15px; font-weight: 600; }
#clinicalModulePage QLabel#questionNumber, #pagedForm QLabel#fieldSeq {
    font-family: "Consolas", "Courier New", monospace;
    font-size: 15px; font-weight: 600; color: %8;
}
#clinicalModulePage QLabel#fieldCaption, #pagedForm QLabel#fieldCaption {
    color: %9; font-size: 16px; font-weight: 700; padding: 2px 0;
}
#clinicalModulePage QRadioButton, #pagedForm QRadioButton {
    padding: 5px 8px; min-height: 24px; spacing: 8px; font-size: 14px;
    border: 1px solid transparent; border-radius: 6px; color: %9; background: transparent;
}
#clinicalModulePage QRadioButton:hover, #pagedForm QRadioButton:hover { background: %6; }
#clinicalModulePage QRadioButton:checked, #pagedForm QRadioButton:checked {
    background: %7; color: %8; font-weight: 600; border-color: transparent;
}
#clinicalModulePage QRadioButton[unanswered="true"] {
    background: transparent; color: %10; font-weight: 400; border-color: transparent;
}
#clinicalModulePage QRadioButton[unanswered="true"]::indicator {
    background: transparent; border: 1px dashed %1; width: 14px; height: 14px;
}
#clinicalModulePage QRadioButton[unanswered="true"]::indicator:checked {
    background: %5; border: 2px solid %4; width: 12px; height: 12px;
}
#clinicalModulePage QRadioButton:focus, #pagedForm QRadioButton:focus {
    border: 1px dotted %8;
}
#pagedForm QLabel#typeBadge, #pagedForm QLabel#coreBadge, #pagedForm QComboBox#stateCombo {
    min-height: 22px; max-height: 22px; padding: 0 5px;
    background: %6; color: %10; font-size: 12px; border: none; border-radius: 4px;
}
#pagedForm QLabel#coreBadge { color: %8; background: %7; }
#pagedForm QComboBox#stateCombo:hover, #pagedForm QComboBox#stateCombo:focus {
    color: %8; background: %7;
}
#assessmentMeta QComboBox, #assessmentMeta QDateEdit, #assessmentRail QComboBox {
    background: %4; border: none; border-bottom: 1px solid %5;
    border-radius: 3px; padding: 1px 7px; min-height: 26px;
}
#assessmentMeta QComboBox:focus, #assessmentMeta QDateEdit:focus, #assessmentRail QComboBox:focus {
    border-bottom-color: %11;
}
#assessmentMeta QPushButton, #assessmentRail QPushButton {
    background: transparent; border: none; color: %8; padding: 2px 9px; min-height: 25px;
}
#assessmentMeta QPushButton:disabled { color: %10; }
#assessmentMeta QPushButton:hover, #assessmentRail QPushButton:hover,
#assessmentMeta QPushButton:focus, #assessmentRail QPushButton:focus,
#assessmentRail QPushButton:checked { background: %7; }
#assessmentRail QLabel#statValue { font-size: 15px; color: %8; }
#assessmentRail QLabel#muted { background: transparent; color: %10; font-size: 12px; padding: 0; }
#assessmentRail QProgressBar { border: none; background: %5; border-radius: 2px; min-height: 4px; max-height: 4px; }
#assessmentRail QProgressBar::chunk { background: %11; border-radius: 2px; }
#pagedForm QWidget#actionBar, QFrame#clinicalActions {
    background: transparent; border: none; border-top: 1px solid %5; border-radius: 0;
}
)").arg(tokenValue(QStringLiteral("borderStrong"), mode),
        tokenValue(QStringLiteral("textSubtle"), mode),
        tokenValue(QStringLiteral("sideBarTitle"), mode),
        tokenValue(QStringLiteral("surface"), mode),
        tokenValue(QStringLiteral("border"), mode),
        tokenValue(QStringLiteral("appBg"), mode),
        tokenValue(QStringLiteral("accentSoft"), mode),
        tokenValue(QStringLiteral("accentText"), mode),
        tokenValue(QStringLiteral("text"), mode),
        tokenValue(QStringLiteral("textMuted"), mode),
        tokenValue(QStringLiteral("accent"), mode));

    out += QStringLiteral("#clinicalModulePage QLabel#requiredMark { color: %1; font-size: 13px; }")
               .arg(tokenValue(QStringLiteral("dangerText"), mode));
    return out;
}

void applyFont(QApplication *app)
{
    if (app == nullptr) {
        return;
    }
    // 注册 Fontsource 的 Inter（拉丁字母与数字），中文回退到系统字体。
    const QStringList files = {
        QStringLiteral(":/fonts/inter-400.ttf"),
        QStringLiteral(":/fonts/inter-500.ttf"),
        QStringLiteral(":/fonts/inter-600.ttf"),
        QStringLiteral(":/fonts/inter-700.ttf"),
    };
    for (const QString &path : files) {
        QFontDatabase::addApplicationFont(path);
    }

    QFont font;
    font.setFamilies({QStringLiteral("Inter"),
                      QStringLiteral("Microsoft YaHei UI"),
                      QStringLiteral("Microsoft YaHei"),
                      QStringLiteral("PingFang SC"),
                      QStringLiteral("Noto Sans CJK SC"),
                      QStringLiteral("Source Han Sans SC")});
    font.setPixelSize(13);
    font.setHintingPreference(QFont::PreferFullHinting);
    app->setFont(font);
}

void apply(QApplication *app, Mode mode)
{
    if (app == nullptr) {
        return;
    }
    g_mode = mode;
    applyFont(app);
    app->setStyleSheet(buildStyleSheet(mode));

    // 调色板：让原生控件（菜单、提示、滚动条）也跟随主题。
    QPalette palette = app->palette();
    palette.setColor(QPalette::Window, QColor(token(QStringLiteral("appBg"))));
    palette.setColor(QPalette::Base, QColor(token(QStringLiteral("surface"))));
    palette.setColor(QPalette::Text, QColor(token(QStringLiteral("text"))));
    palette.setColor(QPalette::WindowText, QColor(token(QStringLiteral("text"))));
    palette.setColor(QPalette::Highlight, QColor(token(QStringLiteral("accentSoft"))));
    palette.setColor(QPalette::HighlightedText, QColor(token(QStringLiteral("text"))));
    palette.setColor(QPalette::ToolTipBase, QColor(token(QStringLiteral("text"))));
    palette.setColor(QPalette::ToolTipText, QColor(token(QStringLiteral("textOnAccent"))));
    app->setPalette(palette);

    // 已经创建的窗口需要同步刷新，否则只有新建控件跟随新主题。
    const QList<QWidget *> windows = QApplication::topLevelWidgets();
    for (QWidget *window : windows) {
        refreshWidgetTree(window, palette);
    }
}

void setMode(QApplication *app, Mode mode)
{
    apply(app, mode);
}

Mode currentMode()
{
    return g_mode;
}

QLabel *makeBadge(const QString &text, const QString &state, QWidget *parent)
{
    auto *badge = new QLabel(text, parent);
    badge->setProperty("state", state);
    badge->setAlignment(Qt::AlignCenter);
    badge->style()->unpolish(badge);
    badge->style()->polish(badge);
    return badge;
}

} // namespace theme
