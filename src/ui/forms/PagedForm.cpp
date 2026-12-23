#include "PagedForm.h"

#include "FieldEditors.h"
#include "FormWidgets.h"
#include "ui/theme/Theme.h"
#include "ui/widgets/CommonWidgets.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStyle>
#include <QVBoxLayout>

PagedFormView::PagedFormView(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("pagedForm"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(10);

    m_banner = new QLabel(this);
    m_banner->setObjectName(QStringLiteral("formBanner"));
    m_banner->setWordWrap(true);
    m_banner->setVisible(false);
    outer->addWidget(m_banner);

    auto *body = new QHBoxLayout();
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(14);

    m_navigator = new PageNavigator(this);
    m_navigator->setFixedWidth(196);

    m_stack = new QStackedWidget(this);

    m_rail = new QWidget(this);
    m_rail->setFixedWidth(288);
    buildRail(m_rail);

    body->addWidget(m_navigator);
    body->addWidget(m_stack, 1);
    body->addWidget(m_rail);

    outer->addLayout(body, 1);

    m_actions = new ActionBar(this);
    outer->addWidget(m_actions);

    connect(m_navigator, &PageNavigator::pageRequested, this, &PagedFormView::goToPage);
    connect(m_actions, &ActionBar::previousRequested, this, &PagedFormView::previousPage);
    connect(m_actions, &ActionBar::nextRequested, this, &PagedFormView::nextPage);
    connect(m_actions, &ActionBar::submitRequested, this, [this]() { submit(); });
    connect(m_actions, &ActionBar::clearRequested, this, &PagedFormView::clearCurrentPage);
    connect(m_actions, &ActionBar::saveRequested, this, [this]() {
        m_statusLabel->setText(QStringLiteral("草稿已保存在本地扩展层，尚未写入统一结果表"));
        m_statusLabel->setProperty("state", QStringLiteral("draft"));
        m_statusLabel->style()->unpolish(m_statusLabel);
        m_statusLabel->style()->polish(m_statusLabel);
    });
}

void PagedFormView::buildRail(QWidget *rail)
{
    auto *layout = new QVBoxLayout(rail);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);

    auto *progressCard = new SectionCard(QStringLiteral("填写进度"), rail);
    m_progress = new ProgressControl(progressCard);
    progressCard->body()->addWidget(m_progress);
    layout->addWidget(progressCard);

    auto *timerCard = new SectionCard(QStringLiteral("量表计时"), rail);
    m_stopwatch = new StopwatchControl(timerCard);
    timerCard->body()->addWidget(m_stopwatch);
    auto *timerHint = new QLabel(QStringLiteral("计时写 duration 整数秒，起止时刻写 time 字段。"), timerCard);
    timerHint->setObjectName(QStringLiteral("muted"));
    timerHint->setWordWrap(true);
    timerHint->setMinimumHeight(20);
    timerCard->body()->addWidget(timerHint);
    layout->addWidget(timerCard);

    auto *coreCard = new SectionCard(QStringLiteral("核心字段覆盖"), rail);
    m_coreLabel = new QLabel(coreCard);
    m_coreLabel->setWordWrap(true);
    m_coreLabel->setObjectName(QStringLiteral("muted"));
    coreCard->body()->addWidget(m_coreLabel);
    layout->addWidget(coreCard);

    auto *statusCard = new SectionCard(QStringLiteral("提交状态"), rail);
    m_statusLabel = new QLabel(QStringLiteral("尚未校验"), statusCard);
    m_statusLabel->setWordWrap(true);
    statusCard->body()->addWidget(m_statusLabel);
    layout->addWidget(statusCard);

    layout->addStretch(1);
}

void PagedFormView::setScale(const FieldDictionary &dict, const QString &scaleCode, int fieldsPerPage)
{
    m_scaleCode = scaleCode;
    m_scaleTitle = dict.scaleTitle(scaleCode);
    m_fields = dict.fieldsOf(scaleCode);
    m_fieldsPerPage = fieldsPerPage > 0 ? fieldsPerPage : 5;
    m_sheet.setFields(m_fields);

    buildPages();
    refreshProgress();
}

QString PagedFormView::scaleCode() const
{
    return m_scaleCode;
}

QString PagedFormView::scaleTitle() const
{
    return m_scaleTitle;
}

ScaleAnswerSheet *PagedFormView::sheet()
{
    return &m_sheet;
}

const ScaleAnswerSheet *PagedFormView::sheet() const
{
    return &m_sheet;
}

void PagedFormView::buildPages()
{
    for (QWidget *page : m_pages) {
        m_stack->removeWidget(page);
        page->deleteLater();
    }

    m_pages.clear();
    m_rows.clear();
    m_pageOfField.clear();
    m_currentPage = 0;

    const int total = m_fields.size();
    const int pages = total > 0 ? (total + m_fieldsPerPage - 1) / m_fieldsPerPage : 0;
    QStringList titles;

    for (int pageIndex = 0; pageIndex < pages; ++pageIndex) {
        const int first = pageIndex * m_fieldsPerPage;
        const int last = qMin(first + m_fieldsPerPage, total) - 1;

        auto *area = new QScrollArea(this);
        area->setWidgetResizable(true);
        area->setFrameShape(QFrame::NoFrame);
        area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

        auto *content = new QWidget(area);
        content->setObjectName(QStringLiteral("pageBody"));
        auto *contentLayout = new QVBoxLayout(content);
        contentLayout->setContentsMargins(0, 0, 6, 0);
        contentLayout->setSpacing(12);

        const QString pageTitle = QStringLiteral("第 %1 页 · 字段 %2–%3 / 共 %4")
                                      .arg(pageIndex + 1)
                                      .arg(first + 1)
                                      .arg(last + 1)
                                      .arg(total);

        auto *card = new SectionCard(pageTitle, content);
        for (int fieldIndex = first; fieldIndex <= last; ++fieldIndex) {
            const FieldSpec &spec = m_fields.at(fieldIndex);
            auto *row = new FieldRow(spec, createFieldEditor(spec, card), card);
            connect(row, &FieldRow::answerEdited, this, [this, row]() {
                writeAnswer(row);
                updatePageStates();
            });
            card->body()->addWidget(row);
            m_rows.append(row);
            m_pageOfField.append(pageIndex);
        }
        card->body()->addStretch(1);

        contentLayout->addWidget(card);
        contentLayout->addStretch(1);
        area->setWidget(content);

        m_stack->addWidget(area);
        m_pages.append(area);
        titles.append(QStringLiteral("字段 %1–%2").arg(first + 1).arg(last + 1));
    }

    m_navigator->setPages(titles);
    m_navigator->setCurrentPage(0);
    if (!m_pages.isEmpty())
        m_stack->setCurrentIndex(0);

    m_actions->previousButton()->setEnabled(false);
    m_actions->nextButton()->setEnabled(m_pages.size() > 1);
    m_actions->clearButton()->setEnabled(!m_pages.isEmpty());
    m_actions->submitButton()->setEnabled(!m_pages.isEmpty());
}

int PagedFormView::pageCount() const
{
    return m_pages.size();
}

int PagedFormView::currentPage() const
{
    return m_currentPage;
}

void PagedFormView::goToPage(int index)
{
    if (m_pages.isEmpty())
        return;

    const int target = qBound(0, index, m_pages.size() - 1);
    m_currentPage = target;
    m_stack->setCurrentIndex(target);
    m_navigator->setCurrentPage(target);
    m_actions->previousButton()->setEnabled(target > 0);
    m_actions->nextButton()->setEnabled(target < m_pages.size() - 1);
    emit pageChanged(target);
}

void PagedFormView::nextPage()
{
    goToPage(m_currentPage + 1);
}

void PagedFormView::previousPage()
{
    goToPage(m_currentPage - 1);
}

void PagedFormView::writeAnswer(FieldRow *row)
{
    const int index = m_sheet.indexOf(row->spec().fieldCode);
    if (index < 0)
        return;

    m_sheet.setAnswerAt(index, row->snapshot());
    refreshProgress();
}

void PagedFormView::updatePageStates()
{
    if (m_pages.isEmpty())
        return;

    QVector<int> filled;
    QVector<int> totals;
    QVector<bool> errors;
    filled.fill(0, m_pages.size());
    totals.fill(0, m_pages.size());
    errors.fill(false, m_pages.size());

    for (int fieldIndex = 0; fieldIndex < m_rows.size(); ++fieldIndex) {
        const int page = m_pageOfField.value(fieldIndex);
        FieldRow *row = m_rows.at(fieldIndex);
        ++totals[page];
        if (m_sheet.isCollected(m_sheet.indexOf(row->spec().fieldCode)))
            ++filled[page];
        if (row->hasError())
            errors[page] = true;
    }

    for (int page = 0; page < m_pages.size(); ++page)
        m_navigator->setPageState(page, filled.at(page), totals.at(page), errors.at(page));
}

void PagedFormView::refreshProgress()
{
    const int answered = m_sheet.answeredCount();
    const int missing = m_sheet.explicitMissingCount();
    const int untouched = m_sheet.untouchedCount();
    m_progress->setCounts(answered, missing, untouched, m_sheet.count(), m_errors);

    const QStringList uncovered = m_sheet.uncoveredCoreFields();
    if (m_sheet.count() == 0) {
        m_coreLabel->setText(QStringLiteral("尚未载入量表字段"));
    } else if (m_sheet.hasCoreAnswer()) {
        m_coreLabel->setText(QStringLiteral("已覆盖最低公共字段，可满足“每份答卷至少一项 core”的要求。"));
    } else {
        m_coreLabel->setText(QStringLiteral("尚未写入任何核心字段。候选：%1")
                                 .arg(uncovered.join(QStringLiteral("、"))));
    }

    updatePageStates();
    emit progressUpdated();
}

void PagedFormView::showBanner(const QString &text, bool ok)
{
    m_banner->setText(text);
    m_banner->setVisible(!text.isEmpty());
    m_banner->setProperty("state", ok ? QStringLiteral("ok") : QStringLiteral("error"));
    m_banner->style()->unpolish(m_banner);
    m_banner->style()->polish(m_banner);
}

bool PagedFormView::submit()
{
    m_errors = 0;
    int firstErrorPage = -1;

    for (int fieldIndex = 0; fieldIndex < m_rows.size(); ++fieldIndex) {
        FieldRow *row = m_rows.at(fieldIndex);
        const FieldAnswer answer = row->answer();
        const int index = m_sheet.indexOf(row->spec().fieldCode);
        if (index >= 0)
            m_sheet.setAnswerAt(index, answer);

        const ValidationFeedback feedback = validateAnswer(row->spec(), answer);
        if (feedback.ok) {
            row->clearError();
            continue;
        }

        row->setError(feedback.message);
        ++m_errors;
        if (firstErrorPage < 0)
            firstErrorPage = m_pageOfField.value(fieldIndex);
    }

    const bool coreCovered = m_sheet.hasCoreAnswer();
    const bool ok = m_errors == 0 && coreCovered && m_sheet.count() > 0;

    if (!coreCovered && m_sheet.count() > 0) {
        showBanner(QStringLiteral("缺少核心字段：每份答卷至少写入 %1 中一项（真实作答或有依据的明确缺失）。")
                       .arg(m_sheet.uncoveredCoreFields().join(QStringLiteral("、"))));
    } else if (m_errors > 0) {
        showBanner(QStringLiteral("有 %1 处需要修正，已定位到第 %2 页。").arg(m_errors).arg(firstErrorPage + 1));
    } else if (ok) {
        showBanner(QStringLiteral("校验通过：可生成 %1 条 scale_result 明细，进入正式生效流程。")
                       .arg(m_sheet.resultRows(ScaleResponseRow()).size()),
                   true);
    } else {
        showBanner(QString());
    }

    if (firstErrorPage >= 0)
        goToPage(firstErrorPage);

    m_statusLabel->setText(ok ? QStringLiteral("校验通过，等待写入统一结果表")
                              : QStringLiteral("存在 %1 处待修正，提交被拦截").arg(m_errors));
    m_statusLabel->setProperty("state", ok ? QStringLiteral("done") : QStringLiteral("draft"));
    m_statusLabel->style()->unpolish(m_statusLabel);
    m_statusLabel->style()->polish(m_statusLabel);

    refreshProgress();
    emit submitted(ok, m_errors);

    return ok;
}

void PagedFormView::clearCurrentPage()
{
    if (m_pages.isEmpty())
        return;

    for (int fieldIndex = 0; fieldIndex < m_rows.size(); ++fieldIndex) {
        if (m_pageOfField.value(fieldIndex) != m_currentPage)
            continue;

        FieldRow *row = m_rows.at(fieldIndex);
        row->clearAnswer();
        const int index = m_sheet.indexOf(row->spec().fieldCode);
        if (index >= 0)
            m_sheet.clearAnswerAt(index);
    }

    m_errors = 0;
    showBanner(QString());
    refreshProgress();
}

void PagedFormView::refreshFromSheet()
{
    for (FieldRow *row : m_rows) {
        const int index = m_sheet.indexOf(row->spec().fieldCode);
        if (index >= 0)
            row->setAnswer(m_sheet.answerAt(index));
    }

    updatePageStates();
}

void PagedFormView::syncFromRows()
{
    for (FieldRow *row : m_rows) {
        const int index = m_sheet.indexOf(row->spec().fieldCode);
        if (index >= 0)
            m_sheet.setAnswerAt(index, row->snapshot());
    }

    refreshProgress();
}

int PagedFormView::errorCount() const
{
    int total = 0;
    for (FieldRow *row : m_rows) {
        if (row->hasError())
            ++total;
    }

    return total;
}

QStringList PagedFormView::errorFields() const
{
    QStringList fields;
    for (FieldRow *row : m_rows) {
        if (row->hasError())
            fields.append(row->spec().fieldCode);
    }

    return fields;
}

FieldRow *PagedFormView::rowOf(const QString &fieldCode) const
{
    for (FieldRow *row : m_rows) {
        if (row->spec().fieldCode == fieldCode)
            return row;
    }

    return nullptr;
}

ActionBar *PagedFormView::actionBar() const
{
    return m_actions;
}

PageNavigator *PagedFormView::navigator() const
{
    return m_navigator;
}

ProgressControl *PagedFormView::progress() const
{
    return m_progress;
}

StopwatchControl *PagedFormView::stopwatch() const
{
    return m_stopwatch;
}

QLabel *PagedFormView::statusLabel() const
{
    return m_statusLabel;
}
