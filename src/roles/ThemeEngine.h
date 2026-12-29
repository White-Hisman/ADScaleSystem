#ifndef THEMEENGINE_H
#define THEMEENGINE_H

#include <QString>
#include <QWidget>

class QApplication;
class QLabel;

// ---------------------------------------------------------------------------
// 主题引擎：用 Radix Colors 色阶重写 B 的 app.qss。
//
// 做法：读入主工程 resources/styles/app.qss（一个字节都不改），把其中的
// 硬编码颜色按“语义角色”映射到 Radix Colors 的 12 级色阶，再生成新的样式表。
// 因为是纯文本替换，主工程 qss 以后怎么改都能继续套用。
//
// 资源出处（随工程保存在 resources/ 下）：
//   - Radix Colors   https://github.com/radix-ui/colors   (MIT)
//   - Inter 字体     https://github.com/fontsource/fontsource (SIL OFL 1.1)
// ---------------------------------------------------------------------------

namespace theme {

enum class Mode { Light, Dark };

// 读取 :/styles/app.qss 并套用指定模式，返回完整样式表文本。
QString buildStyleSheet(Mode mode);

// 注册 resources/fonts 下的 Inter 字体并设置应用默认字体。
// 中文回退到系统字体（微软雅黑 / 苹方 / 思源黑体）。
void applyFont(QApplication *app);

// 一次性应用：字体 + 样式表 + 调色板。
void apply(QApplication *app, Mode mode);

// 切换模式（供界面上的开关调用）。
void setMode(QApplication *app, Mode mode);
Mode currentMode();

// 语义 token（供内联样式使用，避免再写死颜色）。
// 例如 theme::token("text") / theme::token("accent")。
QString token(const QString &name);

// 深浅色对应的状态色（danger / warning / success 的前景、背景、边框）。
struct StatusColor {
    QString fg;
    QString bg;
    QString border;
};
StatusColor statusColor(const QString &kind);

// B 风格的状态徽标：QLabel + state 属性。
QLabel *makeBadge(const QString &text, const QString &state, QWidget *parent);

} // namespace theme

#endif
