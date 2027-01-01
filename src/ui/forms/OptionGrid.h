#pragma once

#include <QLayout>
#include <QWidget>

// 以最长选项的实际宽度决定列数。四档量表按 4、2、1 列排列。
class OptionGrid final : public QLayout
{
public:
    explicit OptionGrid(QWidget *parent, int maxColumns)
        : QLayout(parent), m_maxColumns(qMax(1, maxColumns))
    {
        setContentsMargins(0, 0, 0, 0);
    }

    ~OptionGrid() override { qDeleteAll(m_items); }
    void addItem(QLayoutItem *item) override { m_items.append(item); }
    int count() const override { return m_items.size(); }
    QLayoutItem *itemAt(int i) const override { return m_items.value(i); }
    QLayoutItem *takeAt(int i) override
    {
        return i >= 0 && i < count() ? m_items.takeAt(i) : nullptr;
    }

    bool hasHeightForWidth() const override { return true; }
    QSize minimumSize() const override { return cellSize(); }
    QSize sizeHint() const override
    {
        const int width = m_maxColumns * (cellSize().width() + gap) - gap;
        return {width, heightForWidth(width)};
    }
    int heightForWidth(int width) const override
    {
        const auto cell = cellSize();
        const int cols = columns(width, cell.width());
        const int rows = (count() + cols - 1) / cols;
        return qMax(0, rows * (cell.height() + gap) - gap);
    }
    void setGeometry(const QRect &area) override
    {
        QLayout::setGeometry(area);
        const auto cell = cellSize();
        const int cols = columns(area.width(), cell.width());
        const int stride = (area.width() + gap) / cols;
        for (int i = 0; i < count(); ++i) {
            const int x = area.x() + (i % cols) * stride;
            const int y = area.y() + (i / cols) * (cell.height() + gap);
            itemAt(i)->setGeometry({x, y, stride - gap, cell.height()});
        }
    }

private:
    QSize cellSize() const
    {
        QSize result(0, 0);
        for (auto *item : m_items)
            result = result.expandedTo(item->sizeHint());
        return result;
    }
    int columns(int width, int cellWidth) const
    {
        const int fit = (width + gap) / (cellWidth + gap);
        if (fit >= m_maxColumns) return m_maxColumns;
        return fit >= 2 && count() % 2 == 0 ? 2 : 1;
    }
    static constexpr int gap = 8;
    const int m_maxColumns;
    QList<QLayoutItem *> m_items;
};
