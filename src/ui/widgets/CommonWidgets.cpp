#include "CommonWidgets.h"

#include "ui/theme/Theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

SectionCard::SectionCard(const QString &title, QWidget *parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("card"));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 14, 16, 16);
    layout->setSpacing(12);

    m_title = new QLabel(title, this);
    m_title->setObjectName(QStringLiteral("sectionTitle"));
    layout->addWidget(m_title);

    m_body = new QVBoxLayout();
    m_body->setContentsMargins(0, 0, 0, 0);
    m_body->setSpacing(10);
    layout->addLayout(m_body);
}

QVBoxLayout *SectionCard::body() const
{
    return m_body;
}

QLabel *SectionCard::titleLabel() const
{
    return m_title;
}

PageHeader::PageHeader(const QString &title, const QString &subtitle, QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);

    auto *textColumn = new QVBoxLayout();
    textColumn->setContentsMargins(0, 0, 0, 0);
    textColumn->setSpacing(2);

    m_title = new QLabel(title, this);
    m_title->setObjectName(QStringLiteral("pageTitle"));

    m_subtitle = new QLabel(subtitle, this);
    m_subtitle->setObjectName(QStringLiteral("muted"));

    textColumn->addWidget(m_title);
    textColumn->addWidget(m_subtitle);

    layout->addLayout(textColumn);
    layout->addStretch(1);

    m_actions = new QHBoxLayout();
    m_actions->setContentsMargins(0, 0, 0, 0);
    m_actions->setSpacing(8);
    layout->addLayout(m_actions);
}

void PageHeader::setTitle(const QString &text)
{
    m_title->setText(text);
}

void PageHeader::setSubtitle(const QString &text)
{
    m_subtitle->setText(text);
}

QLabel *PageHeader::subtitleLabel() const
{
    return m_subtitle;
}

QPushButton *PageHeader::addAction(const QString &text, bool primary)
{
    auto *button = new QPushButton(text, this);
    button->setCursor(Qt::PointingHandCursor);
    if (primary)
        button->setObjectName(QStringLiteral("primary"));

    m_actions->addWidget(button);
    return button;
}

FormField::FormField(const QString &label, QWidget *input, bool required, QWidget *parent)
    : QWidget(parent)
    , m_input(input)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    auto *row = new QHBoxLayout();
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(10);

    auto *caption = new QLabel(this);
    caption->setObjectName(QStringLiteral("formLabel"));
    caption->setMinimumWidth(96);
    caption->setMaximumWidth(96);
    caption->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    if (required) {
        caption->setTextFormat(Qt::RichText);
        caption->setText(label + QStringLiteral("<span style=\"color:%1\"> *</span>")
                                    .arg(Theme::Color::Danger.name()));
    } else {
        caption->setText(label);
    }

    row->addWidget(caption);
    row->addWidget(m_input, 1);

    m_error = new QLabel(this);
    m_error->setObjectName(QStringLiteral("errorText"));
    m_error->setVisible(false);
    m_error->setWordWrap(true);
    m_error->setContentsMargins(106, 0, 0, 0);

    layout->addLayout(row);
    layout->addWidget(m_error);
}

QWidget *FormField::input() const
{
    return m_input;
}

void FormField::setError(const QString &message)
{
    m_error->setText(message);
    m_error->setVisible(!message.isEmpty());
    m_input->setProperty("invalid", !message.isEmpty());
    m_input->style()->unpolish(m_input);
    m_input->style()->polish(m_input);
}

void FormField::clearError()
{
    setError(QString());
}

bool FormField::hasError() const
{
    return m_error->isVisible();
}

StatusBadge::StatusBadge(QWidget *parent)
    : QLabel(parent)
{
    setAlignment(Qt::AlignCenter);
    setFixedSize(72, 22);
    setStatus(QString());
}

void StatusBadge::setStatus(const QString &status)
{
    setText(status);

    if (status == QStringLiteral("在访")) {
        applyState(QStringLiteral("done"));
    } else if (status == QStringLiteral("已归档")) {
        applyState(QStringLiteral("empty"));
    } else {
        applyState(QStringLiteral("draft"));
    }
}

void StatusBadge::applyState(const QString &state)
{
    setProperty("state", state);
    style()->unpolish(this);
    style()->polish(this);
}

Pager::Pager(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    m_summary = new QLabel(this);
    m_summary->setObjectName(QStringLiteral("muted"));

    m_prev = new QPushButton(QStringLiteral("上一页"), this);
    m_next = new QPushButton(QStringLiteral("下一页"), this);
    m_indicator = new QLabel(this);
    m_indicator->setObjectName(QStringLiteral("muted"));
    m_indicator->setAlignment(Qt::AlignCenter);

    m_prev->setCursor(Qt::PointingHandCursor);
    m_next->setCursor(Qt::PointingHandCursor);

    layout->addWidget(m_summary);
    layout->addStretch(1);
    layout->addWidget(m_prev);
    layout->addWidget(m_indicator);
    layout->addWidget(m_next);

    connect(m_prev, &QPushButton::clicked, this, [this]() {
        if (m_page > 1) {
            --m_page;
            refresh();
            emit pageChanged(m_page);
        }
    });

    connect(m_next, &QPushButton::clicked, this, [this]() {
        if (m_page < pageCount()) {
            ++m_page;
            refresh();
            emit pageChanged(m_page);
        }
    });

    refresh();
}

void Pager::setTotal(int total, int pageSize)
{
    m_total = total;
    m_pageSize = pageSize > 0 ? pageSize : 10;
    m_page = 1;
    refresh();
}

void Pager::setPage(int page)
{
    m_page = qBound(1, page, pageCount());
    refresh();
}

int Pager::page() const
{
    return m_page;
}

int Pager::pageCount() const
{
    if (m_total <= 0)
        return 1;

    return (m_total + m_pageSize - 1) / m_pageSize;
}

void Pager::refresh()
{
    m_summary->setText(QStringLiteral("共 %1 条记录，每页 %2 条").arg(m_total).arg(m_pageSize));
    m_indicator->setText(QStringLiteral("第 %1 / %2 页").arg(m_page).arg(pageCount()));
    m_prev->setEnabled(m_page > 1);
    m_next->setEnabled(m_page < pageCount());
}
