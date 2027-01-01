#include <QSignalBlocker>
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

    m_navigator = new PageNavigator(this);
    m_rail = new QWidget(this);
    buildRail(m_rail);
    outer->addWidget(m_rail);
    m_stack = new QStackedWidget(this);
    outer->addWidget(m_stack, 1);
    m_actions = new ActionBar(this);
    outer->addWidget(m_actions);

    connect(m_navigator, &PageNavigator::pageRequested, this, &PagedFormView::goToPage);
    connect(m_actions, &ActionBar::previousRequested, this, &PagedFormView::previousPage);
    connect(m_actions, &ActionBar::nextRequested, this, &PagedFormView::nextPage);
    connect(m_actions, &ActionBar::submitRequested, this, [this]() { submit(); });
    connect(m_actions, &ActionBar::clearRequested, this, &PagedFormView::clearCurrentPage);
}

void PagedFormView::buildRail(QWidget *rail)
{
    rail->setObjectName("assessmentRail");
    auto *layout = new QVBoxLayout(rail);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *header = new QHBoxLayout;
    header->addWidget(m_navigator);
    m_progress = new ProgressControl(rail);
    header->addWidget(m_progress, 1);
    auto *timerButton = new QPushButton("计时", rail);
    timerButton->setCheckable(true);
    header->addWidget(timerButton);
    layout->addLayout(header);
    m_stopwatch = new StopwatchControl(rail);
    layout->addWidget(m_stopwatch);
    m_stopwatch->hide();
    connect(timerButton, &QPushButton::toggled, m_stopwatch, &QWidget::setVisible);
    m_statusLabel = new QLabel(rail);
    m_statusLabel->setWordWrap(true);
    layout->addWidget(m_statusLabel);
}

void PagedFormView::setScale(const FieldDictionary &dict, const QString &scaleCode, int fieldsPerPage, bool responsesOnly)
{
    m_scaleCode = scaleCode;
    m_scaleTitle = dict.scaleTitle(scaleCode);
    m_fields = dict.fieldsOf(scaleCode);
    if (responsesOnly)
        m_fields.removeIf([](const auto &f) { return f.purpose != "response"; });
    m_fieldsPerPage = fieldsPerPage > 0 ? fieldsPerPage : 5;
    m_sheet.setFields(m_fields);

    buildPages();
    applyConditions();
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
    m_emptyHints.clear();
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
        area->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);

        auto *content = new QWidget(area);
        content->setObjectName(QStringLiteral("pageBody"));
        auto *contentLayout = new QVBoxLayout(content);
        contentLayout->setContentsMargins(0, 0, 6, 0);
        contentLayout->setSpacing(12);

        const bool summary = m_scaleCode == "mmse" && m_fields[first].fieldCode == "total";
        QString pageTitle = summary ? QStringLiteral("评分汇总")
            : QString("第 %1–%2 项").arg(first + 1).arg(last + 1);
        // 仅移动重复的视觉提示，原始字段标签仍用于校验、存储和无障碍朗读。
        QString groupPrefix;
        if (m_scaleCode == "ess" && m_fields[first].label.contains(" / ")) {
            const auto prompt = m_fields[first].label.section(" / ", 0, 0);
            groupPrefix = prompt + " / ";
            pageTitle += "   ·   " + prompt;
        }
        auto *card = new SectionCard(pageTitle, content);
        for (int fieldIndex = first; fieldIndex <= last; ++fieldIndex) {
            const FieldSpec &spec = m_fields.at(fieldIndex);
            auto *row = new FieldRow(spec, createFieldEditor(spec, card), card, groupPrefix);
            connect(row, &FieldRow::answerEdited, this, [this, row]() {
                writeAnswer(row);
            });
            if (spec.scaleCode == "mmse" && spec.fieldCode == "total") row->setDisabled(true);
            card->body()->addWidget(row);
            m_rows.append(row);
            m_pageOfField.append(pageIndex);
        }
        auto *hint = new QLabel("根据前面的回答，本页无需填写。可继续翻页或核对后提交。", card);
        hint->setWordWrap(true);
        hint->hide();
        m_emptyHints.append(hint);
        card->body()->addWidget(hint);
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
    emit answersEdited();
    showBanner({});
    m_statusLabel->clear();
    applyConditions();
    refreshProgress();
}

void PagedFormView::applyConditions()
{
    if (m_scaleCode != "npi" && m_scaleCode != "faq" && m_scaleCode != "psqi") return;
    auto value = [&](const QString &code) {
        int i = m_sheet.indexOf(code);
        return i < 0 ? QString() : m_sheet.answerAt(i).value.toString();
    };
    for (int i = 0; i < m_rows.size(); ++i) {
        auto *row = m_rows[i];
        const QString code = row->spec().fieldCode;
        bool applicable = true;
        if (code.startsWith("symptoms[") && !code.endsWith(".present"))
            applicable = value(code.section('.', 0, 0) + ".present") != "0";
        if (code == "informant_relation_other")
            applicable = value("informant_relation") == "3" || value("informant_relation").isEmpty();
        if (code == "q5j_description") applicable = value("q5j") != "1";
        if (code.startsWith("partner_")) applicable = value("q10") != "1";
        if (code == "partner_e_description") applicable &= value("partner_e") != "1";
        if (!applicable && m_sheet.isCollected(i)) {
            const QSignalBlocker blocker(row);
            row->clearAnswer();
            m_sheet.clearAnswerAt(i);
        }
        row->setVisible(applicable);
    }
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
        if (row->isHidden()) continue;
        ++totals[page];
        if (m_sheet.isCollected(m_sheet.indexOf(row->spec().fieldCode)))
            ++filled[page];
        if (row->hasError())
            errors[page] = true;
    }

    for (int page = 0; page < m_pages.size(); ++page) {
        m_emptyHints[page]->setVisible(totals.at(page) == 0);
        m_navigator->setPageState(page, filled.at(page), totals.at(page), errors.at(page));
    }
}

void PagedFormView::refreshProgress()
{
    int answered = m_sheet.answeredCount();
    const int missing = m_sheet.explicitMissingCount();
    int total = 0;
    for (const auto *row : m_rows)
        if (!row->isHidden()) ++total;
    // MMSE 汇总行不计为第 31 个问题。
    const int summary = m_scaleCode == "mmse" ? m_sheet.indexOf("total") : -1;
    if (summary >= 0) {
        --total;
        if (m_sheet.isCollected(summary)) --answered;
    }
    m_progress->setCounts(answered, missing, total - answered - missing, total, m_errors);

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
        for (int i = 0; i < m_rows.size(); ++i) {
            if (m_rows.at(i)->isHidden() || !m_rows.at(i)->spec().core) continue;
            firstErrorPage = m_pageOfField.at(i);
            break;
        }
        showBanner("请至少完成一项标有「核心」的题目。无法作答时，请如实标记缺失原因。");
    } else if (m_errors > 0) {
        showBanner(QStringLiteral("有 %1 处需要修正，已定位到第 %2 页。").arg(m_errors).arg(firstErrorPage + 1));
    } else if (ok) {
        showBanner(QStringLiteral("校验通过，共 %1 项记录。")
                       .arg(m_sheet.resultRows(ScaleResponseRow()).size()),
                   true);
    } else {
        showBanner(QString());
    }

    if (firstErrorPage >= 0)
        goToPage(firstErrorPage);

    m_statusLabel->setText(!coreCovered ? QStringLiteral("待填写核心题目") : ok ? QStringLiteral("校验通过")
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
        const QSignalBlocker block(row);
        row->clearAnswer();
        const int index = m_sheet.indexOf(row->spec().fieldCode);
        if (index >= 0)
            m_sheet.clearAnswerAt(index);
    }

    emit answersEdited();
    applyConditions();
    m_statusLabel->clear();
    m_errors = 0;
    showBanner(QString());
    refreshProgress();
}

void PagedFormView::refreshFromSheet()
{
    showBanner({});
    m_errors = 0;
    for (FieldRow *row : m_rows) {
        const int index = m_sheet.indexOf(row->spec().fieldCode);
        if (index >= 0) {
            const QSignalBlocker block(row);
            row->setAnswer(m_sheet.answerAt(index));
        }
    }

    applyConditions();
    updatePageStates();
}

void PagedFormView::syncFromRows()
{
    for (FieldRow *row : m_rows) {
        const int index = m_sheet.indexOf(row->spec().fieldCode);
        if (index >= 0)
            m_sheet.setAnswerAt(index, row->answer());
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
