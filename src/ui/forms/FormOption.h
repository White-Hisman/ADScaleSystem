#pragma once

#include <QPoint>

// 选项的背景、边框和鼠标命中区域一致，包括文字右侧留白。
template <typename Button>
class FormOption final : public Button
{
public:
    using Button::Button;

protected:
    bool hitButton(const QPoint &point) const override { return this->rect().contains(point); }
};
