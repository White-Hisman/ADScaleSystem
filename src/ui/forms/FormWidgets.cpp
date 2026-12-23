#include "FormWidgets.h"

#include "ui/theme/Theme.h"

#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QProgressBar>
#include <QPushButton>
#include <QStyle>
#include <QTableWidgetItem>
#include <QTime>
#include <QTimer>
#include <QVBoxLayout>

namespace {

QString formatSeconds(int seconds)
{
    const int safe = qMax(0, seconds);
    const int hours = safe / 3600;
    const int minutes = (safe % 3600) / 60;
    const int rest = safe % 60;

    if (hours > 0)
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(rest, 2, 10, QLatin1Char('0'));

    return QStringLiteral("%1:%2").arg(minutes, 2, 10, QLatin1Char('0')).arg(rest, 2, 10, QLatin1Char('0'));
}

QWidget *centered(QWidget *inner)
{
    auto *host = new QWidget();
    auto *layout = new QHBoxLayout(host);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->setAlignment(Qt::AlignCenter);
    layout->addWidget(inner, 0, Qt::AlignCenter);

    return host;
}

}

StopwatchControl::StopwatchControl(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    auto *top = new QHBoxLayout();
    top->setContentsMargins(0, 0, 0, 0);
    top->setSpacing(8);

    m_value = new QLabel(QStringLiteral("00:00"), this);
    m_value->setObjectName(QStringLiteral("stopwatchValue"));

    m_state = new QLabel(QStringLiteral("未开始"), this);
    m_state->setObjectName(QStringLiteral("muted"));

    top->addWidget(m_value);
    top->addWidget(m_state);
    top->addStretch(1);

    auto *buttons = new QHBoxLayout();
    buttons->setContentsMargins(0, 0, 0, 0);
    buttons->setSpacing(6);

    m_start = new QPushButton(QStringLiteral("开始"), this);
    m_pause = new QPushButton(QStringLiteral("暂停"), this);
    m_stop = new QPushButton(QStringLiteral("结束"), this);
    m_reset = new QPushButton(QStringLiteral("重置"), this);

    const QVector<QPushButton *> items{m_start, m_pause, m_stop, m_reset};
    for (QPushButton *button : items) {
        button->setCursor(Qt::PointingHandCursor);
        button->setProperty("compact", true);
        buttons->addWidget(button);
    }
    buttons->addStretch(1);

    layout->addLayout(top);
    layout->addLayout(buttons);

    m_timer = new QTimer(this);
    m_timer->setInterval(200);
    connect(m_timer, &QTimer::timeout, this, &StopwatchControl::refresh);
    connect(m_start, &QPushButton::clicked, this, &StopwatchControl::start);
    connect(m_pause, &QPushButton::clicked, this, &StopwatchControl::pause);
    connect(m_stop, &QPushButton::clicked, this, &StopwatchControl::stop);
    connect(m_reset, &QPushButton::clicked, this, &StopwatchControl::reset);

    syncButtons();
}

int StopwatchControl::elapsedSeconds() const
{
    if (!m_running)
        return m_accumulated;

    return m_accumulated + static_cast<int>(m_clock.elapsed() / 1000);
}

bool StopwatchControl::isRunning() const
{
    return m_running;
}

QString StopwatchControl::startedAt() const
{
    return m_startedAt;
}

QString StopwatchControl::endedAt() const
{
    return m_endedAt;
}

void StopwatchControl::start()
{
    if (!m_running) {
        if (m_startedAt.isEmpty())
            m_startedAt = QTime::currentTime().toString(QStringLiteral("HH:mm:ss"));
        m_clock.start();
        m_running = true;
        m_timer->start();
        m_state->setText(QStringLiteral("计时中"));
        syncButtons();
        emit elapsedChanged(elapsedSeconds());
    }
}

void StopwatchControl::pause()
{
    if (!m_running)
        return;

    m_accumulated = elapsedSeconds();
    m_running = false;
    m_timer->stop();
    m_state->setText(QStringLiteral("已暂停"));
    refresh();
    syncButtons();
    emit elapsedChanged(m_accumulated);
}

void StopwatchControl::stop()
{
    if (m_running)
        m_accumulated = elapsedSeconds();

    m_running = false;
    m_timer->stop();
    m_endedAt = QTime::currentTime().toString(QStringLiteral("HH:mm:ss"));
    m_state->setText(QStringLiteral("已结束"));
    refresh();
    syncButtons();
    emit captured(m_accumulated);
}

void StopwatchControl::reset()
{
    m_running = false;
    m_timer->stop();
    m_accumulated = 0;
    m_startedAt.clear();
    m_endedAt.clear();
    m_state->setText(QStringLiteral("未开始"));
    refresh();
    syncButtons();
    emit elapsedChanged(0);
}

void StopwatchControl::setElapsedSeconds(int seconds)
{
    m_accumulated = qMax(0, seconds);
    m_running = false;
    m_timer->stop();
    refresh();
    syncButtons();
}

void StopwatchControl::refresh()
{
    m_value->setText(formatSeconds(elapsedSeconds()));
}

void StopwatchControl::syncButtons()
{
    m_start->setEnabled(!m_running);
    m_pause->setEnabled(m_running);
    m_stop->setEnabled(!m_endedAt.isEmpty() || m_running || m_accumulated > 0);
    m_reset->setEnabled(m_running || m_accumulated > 0 || !m_startedAt.isEmpty());
}

ProgressControl::ProgressControl(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    auto *top = new QHBoxLayout();
    top->setContentsMargins(0, 0, 0, 0);
    top->setSpacing(8);

    m_percent = new QLabel(QStringLiteral("0%"), this);
    m_percent->setObjectName(QStringLiteral("statValue"));

    m_state = new QLabel(QStringLiteral("尚未开始"), this);
    m_state->setObjectName(QStringLiteral("muted"));

    top->addWidget(m_percent);
    top->addWidget(m_state);
    top->addStretch(1);

    m_bar = new QProgressBar(this);
    m_bar->setRange(0, 100);
    m_bar->setValue(0);
    m_bar->setTextVisible(false);
    m_bar->setFixedHeight(8);

    m_detail = new QLabel(QStringLiteral("已作答 0 · 明确缺失 0 · 未采集 0"), this);
    m_detail->setObjectName(QStringLiteral("muted"));
    m_detail->setWordWrap(true);

    layout->addLayout(top);
    layout->addWidget(m_bar);
    layout->addWidget(m_detail);
}

void ProgressControl::setCounts(int answered, int missing, int untouched, int total, int errors)
{
    const int done = answered + missing;
    m_percentValue = total > 0 ? qRound(done * 100.0 / total) : 0;

    m_bar->setValue(m_percentValue);
    m_percent->setText(QStringLiteral("%1%").arg(m_percentValue));
    m_detail->setText(QStringLiteral("已作答 %1 · 明确缺失 %2 · 未采集 %3 / 共 %4")
                          .arg(answered)
                          .arg(missing)
                          .arg(untouched)
                          .arg(total));

    if (errors > 0) {
        m_state->setText(QStringLiteral("有 %1 处待修正").arg(errors));
        m_state->setProperty("state", QStringLiteral("draft"));
    } else if (untouched == 0) {
        m_state->setText(QStringLiteral("已填完"));
        m_state->setProperty("state", QStringLiteral("done"));
    } else {
        m_state->setText(QStringLiteral("填写中"));
        m_state->setProperty("state", QStringLiteral("draft"));
    }

    m_state->style()->unpolish(m_state);
    m_state->style()->polish(m_state);
}

int ProgressControl::percent() const
{
    return m_percentValue;
}

PageNavigator::PageNavigator(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    auto *caption = new QLabel(QStringLiteral("表单分页"), this);
    caption->setObjectName(QStringLiteral("sectionTitle"));
    layout->addWidget(caption);

    m_list = new QVBoxLayout();
    m_list->setContentsMargins(0, 0, 0, 0);
    m_list->setSpacing(6);
    layout->addLayout(m_list);
    layout->addStretch(1);
}

void PageNavigator::setPages(const QStringList &titles)
{
    for (QPushButton *button : m_buttons) {
        m_list->removeWidget(button);
        button->deleteLater();
    }

    m_buttons.clear();
    m_titles = titles;
    m_filled.fill(0, titles.size());
    m_totals.fill(0, titles.size());
    m_errors.fill(false, titles.size());
    m_current = 0;

    for (int index = 0; index < titles.size(); ++index) {
        auto *button = new QPushButton(this);
        button->setObjectName(QStringLiteral("pageNavButton"));
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setChecked(index == 0);
        connect(button, &QPushButton::clicked, this, [this, index]() { emit pageRequested(index); });
        m_list->addWidget(button);
        m_buttons.append(button);
    }

    updateTitles();
}

void PageNavigator::setCurrentPage(int index)
{
    m_current = index;
    for (int position = 0; position < m_buttons.size(); ++position)
        m_buttons.at(position)->setChecked(position == index);
}

void PageNavigator::setPageState(int index, int filled, int total, bool hasError)
{
    if (index < 0 || index >= m_buttons.size())
        return;

    m_filled[index] = filled;
    m_totals[index] = total;
    m_errors[index] = hasError;
    updateTitles();
}

int PageNavigator::currentPage() const
{
    return m_current;
}

int PageNavigator::pageCount() const
{
    return m_buttons.size();
}

void PageNavigator::updateTitles()
{
    for (int index = 0; index < m_buttons.size(); ++index) {
        QString text = QStringLiteral("第 %1 页").arg(index + 1);
        if (index < m_titles.size() && !m_titles.at(index).isEmpty())
            text += QStringLiteral(" · %1").arg(m_titles.at(index));
        if (index < m_totals.size() && m_totals.at(index) > 0)
            text += QStringLiteral("\n%1/%2").arg(m_filled.at(index)).arg(m_totals.at(index));

        QPushButton *button = m_buttons.at(index);
        if (m_errors.value(index))
            text += QStringLiteral(" · 待修正");

        button->setText(text);
        button->setProperty("hasError", m_errors.value(index));
        button->style()->unpolish(button);
        button->style()->polish(button);
    }
}

ActionBar::ActionBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("actionBar"));

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->setSpacing(10);

    m_previous = new QPushButton(QStringLiteral("上一页"), this);
    m_next = new QPushButton(QStringLiteral("下一页"), this);
    m_clear = new QPushButton(QStringLiteral("清除本页"), this);
    m_save = new QPushButton(QStringLiteral("保存草稿"), this);
    m_submit = new QPushButton(QStringLiteral("提交答卷"), this);
    m_submit->setObjectName(QStringLiteral("primary"));

    const QVector<QPushButton *> buttons{m_previous, m_next, m_clear, m_save, m_submit};
    for (QPushButton *button : buttons)
        button->setCursor(Qt::PointingHandCursor);

    layout->addWidget(m_previous);
    layout->addWidget(m_next);
    layout->addWidget(m_clear);
    layout->addStretch(1);
    layout->addWidget(m_save);
    layout->addWidget(m_submit);

    connect(m_previous, &QPushButton::clicked, this, &ActionBar::previousRequested);
    connect(m_next, &QPushButton::clicked, this, &ActionBar::nextRequested);
    connect(m_clear, &QPushButton::clicked, this, &ActionBar::clearRequested);
    connect(m_save, &QPushButton::clicked, this, &ActionBar::saveRequested);
    connect(m_submit, &QPushButton::clicked, this, &ActionBar::submitRequested);
}

QPushButton *ActionBar::previousButton() const
{
    return m_previous;
}

QPushButton *ActionBar::nextButton() const
{
    return m_next;
}

QPushButton *ActionBar::saveButton() const
{
    return m_save;
}

QPushButton *ActionBar::submitButton() const
{
    return m_submit;
}

QPushButton *ActionBar::clearButton() const
{
    return m_clear;
}

MatrixTable::MatrixTable(QWidget *parent)
    : QTableWidget(parent)
{
    setObjectName(QStringLiteral("matrixTable"));
    verticalHeader()->setVisible(false);
    horizontalHeader()->setVisible(false);
    setSelectionMode(QAbstractItemView::NoSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setFocusPolicy(Qt::NoFocus);
    setShowGrid(true);
    setWordWrap(false);
}

void MatrixTable::build(const QStringList &columnHeaders,
                        const QVector<MatrixGroupSpec> &groups,
                        const QStringList &rowHeaders,
                        const QVector<QVector<MatrixCellSpec>> &cells)
{
    m_cells = cells;
    m_boxes.clear();
    m_numbers.clear();
    m_rowHeaders = rowHeaders;

    const int columns = columnHeaders.size();
    setColumnCount(columns + 1);
    setRowCount(rowHeaders.size() + 2);

    horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    setColumnWidth(0, 184);
    horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    for (int column = 1; column <= columns; ++column)
        horizontalHeader()->setSectionResizeMode(column, QHeaderView::Stretch);

    setRowHeight(0, 34);
    setRowHeight(1, 36);

    int cursor = 1;
    for (const MatrixGroupSpec &group : groups) {
        if (group.span > 1)
            setSpan(0, cursor, 1, group.span);

        auto *label = new QLabel(group.title, this);
        label->setObjectName(QStringLiteral("matrixGroup"));
        label->setAlignment(Qt::AlignCenter);
        setCellWidget(0, cursor, label);
        cursor += group.span;
    }

    setSpan(0, 0, 2, 1);
    auto *corner = new QLabel(QStringLiteral("项目"), this);
    corner->setObjectName(QStringLiteral("matrixCorner"));
    corner->setAlignment(Qt::AlignCenter);
    setCellWidget(0, 0, corner);

    for (int column = 0; column < columns; ++column) {
        auto *item = new QTableWidgetItem(columnHeaders.at(column));
        item->setTextAlignment(Qt::AlignCenter);
        item->setBackground(Theme::Color::HeaderBackground);
        QFont font = item->font();
        font.setBold(true);
        item->setFont(font);
        setItem(1, column + 1, item);
    }

    for (int row = 0; row < rowHeaders.size(); ++row) {
        auto *header = new QTableWidgetItem(rowHeaders.at(row));
        header->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        header->setBackground(Theme::Color::LineSoft);
        setItem(row + 2, 0, header);
        setRowHeight(row + 2, 32);

        QVector<QCheckBox *> boxRow;
        QVector<QDoubleSpinBox *> numberRow;
        boxRow.fill(nullptr, columns);
        numberRow.fill(nullptr, columns);

        for (int column = 0; column < columns; ++column) {
            const MatrixCellSpec spec = cells.at(row).at(column);
            const int targetRow = row + 2;
            const int targetColumn = column + 1;
            if (spec.kind == MatrixCellSpec::Check) {
                auto *box = new QCheckBox(this);
                box->setCursor(Qt::PointingHandCursor);
                connect(box, &QCheckBox::toggled, this, [this, row, column](bool checked) {
                    emit cellToggled(row, column, checked);
                });
                setCellWidget(targetRow, targetColumn, centered(box));
                boxRow[column] = box;
            } else if (spec.kind == MatrixCellSpec::Number) {
                auto *spin = new QDoubleSpinBox(this);
                spin->setDecimals(spec.decimals);
                spin->setRange(spec.minimum, spec.maximum);
                spin->setFrame(false);
                spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
                spin->setAlignment(Qt::AlignCenter);
                setCellWidget(targetRow, targetColumn, spin);
                numberRow[column] = spin;
            } else {
                auto *item = new QTableWidgetItem(QStringLiteral("—"));
                item->setTextAlignment(Qt::AlignCenter);
                item->setForeground(Theme::Color::TextMuted);
                item->setFlags(Qt::ItemIsEnabled);
                setItem(targetRow, targetColumn, item);
            }
        }

        m_boxes.append(boxRow);
        m_numbers.append(numberRow);
    }
}

int MatrixTable::dataRowCount() const
{
    return m_boxes.size();
}

int MatrixTable::dataColumnCount() const
{
    return columnCount() - 1;
}

bool MatrixTable::isCellChecked(int row, int column) const
{
    if (row < 0 || row >= m_boxes.size() || column < 0 || column >= m_boxes.at(row).size())
        return false;

    QCheckBox *box = m_boxes.at(row).at(column);

    return box && box->isChecked();
}

void MatrixTable::setCellChecked(int row, int column, bool checked)
{
    if (row < 0 || row >= m_boxes.size() || column < 0 || column >= m_boxes.at(row).size())
        return;

    QCheckBox *box = m_boxes.at(row).at(column);
    if (box)
        box->setChecked(checked);
}

double MatrixTable::cellNumber(int row, int column) const
{
    if (row < 0 || row >= m_numbers.size() || column < 0 || column >= m_numbers.at(row).size())
        return 0.0;

    QDoubleSpinBox *spin = m_numbers.at(row).at(column);

    return spin ? spin->value() : 0.0;
}

void MatrixTable::setCellNumber(int row, int column, double value)
{
    if (row < 0 || row >= m_numbers.size() || column < 0 || column >= m_numbers.at(row).size())
        return;

    QDoubleSpinBox *spin = m_numbers.at(row).at(column);
    if (spin)
        spin->setValue(value);
}

MatrixCellSpec MatrixTable::cellSpec(int row, int column) const
{
    if (row < 0 || row >= m_cells.size() || column < 0 || column >= m_cells.at(row).size())
        return MatrixCellSpec();

    return m_cells.at(row).at(column);
}

void MatrixTable::setRowMarker(int row, const QString &text)
{
    if (row < 0 || row + 2 >= rowCount())
        return;

    QTableWidgetItem *item = this->item(row + 2, 0);
    if (!item)
        return;

    const QString base = row < m_rowHeaders.size() ? m_rowHeaders.at(row) : item->text();
    item->setText(text.isEmpty() ? base : QStringLiteral("%1  %2").arg(base, text));
}
