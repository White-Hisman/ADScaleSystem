#include "EssPage.h"

#include "app/modulecontext.h"

#include <QComboBox>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPalette>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace ads {
namespace {

QComboBox *createAnswerCombo(QWidget *parent)
{
    auto *combo = new QComboBox(parent);
    combo->setMinimumWidth(160);
    combo->addItem(QStringLiteral("未填写"), static_cast<int>(ess::AnswerCode::Unfilled));
    for (int score = 0; score <= ess::kMaxItemScore; ++score)
        combo->addItem(ess::scoreOptionText(score), score);
    combo->addItem(QStringLiteral("不适用"), static_cast<int>(ess::AnswerCode::NotApplicable));
    combo->addItem(QStringLiteral("未查"), static_cast<int>(ess::AnswerCode::NotExamined));
    return combo;
}

} // namespace

EssPage::EssPage(ModuleContext *context, QWidget *parent)
    : QWidget(parent)
    , m_context(context)
{
    buildUi();
    loadDemoRecord();
}

EssPage::~EssPage() = default;

void EssPage::buildUi()
{
    setObjectName(QStringLiteral("essPage"));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(10);

    auto *title = new QLabel(QStringLiteral("爱泼沃斯嗜睡量表（ESS）"), this);
    title->setObjectName(QStringLiteral("pageHeader"));
    QFont titleFont = title->font();
    titleFont.setPointSize(18);
    titleFont.setBold(true);
    title->setFont(titleFont);
    layout->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("SC16 · 患者自评 · 8 个题项 · 总分 0–24　|　负责人：E　|　"
                       "状态：开发中（E 模块首个量表页面）"),
        this);
    subtitle->setObjectName(QStringLiteral("pageSubtitle"));
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    auto *banner = new QLabel(
        QStringLiteral("演示模式：草稿与提交仅保存在内存，关闭程序即丢失；患者/随访上下文"
                       "与落库接口由 A、C 在后续阶段接入。"),
        this);
    banner->setObjectName(QStringLiteral("infoBanner"));
    banner->setWordWrap(true);
    banner->setForegroundRole(QPalette::PlaceholderText);
    layout->addWidget(banner);

    auto *toolbar = new QHBoxLayout();
    toolbar->setSpacing(12);

    m_badge = new QLabel(this);
    m_badge->setAlignment(Qt::AlignCenter);
    m_badge->setMinimumWidth(72);
    toolbar->addWidget(m_badge);

    m_scoreLabel = new QLabel(this);
    QFont scoreFont = m_scoreLabel->font();
    scoreFont.setBold(true);
    m_scoreLabel->setFont(scoreFont);
    toolbar->addWidget(m_scoreLabel);

    m_progressLabel = new QLabel(this);
    m_progressLabel->setForegroundRole(QPalette::PlaceholderText);
    toolbar->addWidget(m_progressLabel);

    toolbar->addStretch(1);

    m_reloadButton = new QPushButton(QStringLiteral("重新载入"), this);
    m_saveButton = new QPushButton(QStringLiteral("保存草稿"), this);
    m_submitButton = new QPushButton(QStringLiteral("提交"), this);
    m_submitButton->setObjectName(QStringLiteral("primary"));
    toolbar->addWidget(m_reloadButton);
    toolbar->addWidget(m_saveButton);
    toolbar->addWidget(m_submitButton);

    layout->addLayout(toolbar);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto *content = new QWidget(scroll);
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 8, 0);
    contentLayout->setSpacing(10);

    auto *group = new QGroupBox(
        QStringLiteral("题项（0 从不 / 1 很少 / 2 有时 / 3 经常）"), content);
    auto *form = new QFormLayout(group);
    form->setContentsMargins(12, 12, 12, 12);
    form->setSpacing(8);
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    for (int i = 0; i < ess::kItemCount; ++i) {
        auto *caption = new QLabel(
            QStringLiteral("%1. %2").arg(i + 1).arg(ess::itemText(i)), group);
        caption->setWordWrap(true);
        m_answers[i] = createAnswerCombo(group);
        form->addRow(caption, m_answers[i]);
        connect(m_answers[i], &QComboBox::currentIndexChanged, this,
                [this, i](int) { onAnswerChanged(i); });
    }

    contentLayout->addWidget(group);

    m_referenceLabel = new QLabel(content);
    m_referenceLabel->setWordWrap(true);
    m_referenceLabel->setForegroundRole(QPalette::PlaceholderText);
    contentLayout->addWidget(m_referenceLabel);
    contentLayout->addStretch(1);

    scroll->setWidget(content);
    layout->addWidget(scroll, 1);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setForegroundRole(QPalette::PlaceholderText);
    layout->addWidget(m_statusLabel);

    connect(m_saveButton, &QPushButton::clicked, this, [this]() { onSaveDraft(); });
    connect(m_submitButton, &QPushButton::clicked, this, [this]() { onSubmit(); });
    connect(m_reloadButton, &QPushButton::clicked, this, [this]() { onReload(); });
}

void EssPage::loadDemoRecord()
{
    ess::Record record;
    record.patientId = QStringLiteral("DEMO-P001");
    record.followupId = QStringLiteral("V-2026-11-20");
    record.respondent = RespondentType::Patient;
    record.inputOperator = QStringLiteral("录入员E（演示）");
    record.rater = QStringLiteral("张医生（演示）");
    record.status = RecordStatus::Draft;

    // 演示记录特意包含 0 分（第 4 题）与不适用（第 8 题），用于核对计分口径。
    const int demoAnswers[ess::kItemCount] = {
        1, 2, 1, 0, 3, 1, 2, static_cast<int>(ess::AnswerCode::NotApplicable)};
    for (int i = 0; i < ess::kItemCount; ++i)
        record.answers[i] = ess::answerFromCode(demoAnswers[i]);

    m_record = record;
    m_savedRecord = record;
    m_dirty = false;
    applyRecordToUi();
    setStatus(QStringLiteral("已载入演示记录（患者 DEMO-P001 · 随访 V-2026-11-20），"
                             "可直接修改或提交。"));
}

void EssPage::applyRecordToUi()
{
    m_loading = true;
    for (int i = 0; i < ess::kItemCount; ++i) {
        const QSignalBlocker blocker(m_answers[i]);
        const int index = m_answers[i]->findData(ess::codeFromAnswer(m_record.answers[i]));
        m_answers[i]->setCurrentIndex(index >= 0 ? index : 0);
    }
    m_loading = false;

    m_dirty = false;
    updateBadge();
    setEditingEnabled(!m_record.isLocked());
    refreshSummary();
}

void EssPage::refreshSummary()
{
    int answered = 0;
    for (const ess::ItemAnswer &answer : m_record.answers) {
        if (answer.status != AnswerStatus::Unfilled)
            ++answered;
    }
    const int valid = m_record.validCount();

    if (valid > 0) {
        m_scoreLabel->setText(QStringLiteral("总分：%1 / %2")
                                  .arg(m_record.totalScore())
                                  .arg(ess::kMaxTotalScore));
    } else {
        m_scoreLabel->setText(QStringLiteral("总分：-- / %1").arg(ess::kMaxTotalScore));
    }

    m_progressLabel->setText(QStringLiteral("已作答 %1 / %2 · 有效答案 %3")
                                 .arg(answered)
                                 .arg(ess::kItemCount)
                                 .arg(valid));

    if (valid > 0) {
        m_referenceLabel->setText(
            QStringLiteral("评分参考：%1。仅作参考，不作诊断。")
                .arg(ess::totalScoreReference(m_record.totalScore())));
    } else {
        m_referenceLabel->setText(QStringLiteral(
            "评分参考：0–8 分无或轻度；9–15 分中度；16–24 分重度日间嗜睡。"
            "仅作参考，不作诊断。"));
    }

    m_reloadButton->setEnabled(m_dirty && !m_record.isLocked());
}

void EssPage::updateBadge()
{
    m_badge->setText(recordStatusName(m_record.status));

    QString color;
    switch (m_record.status) {
    case RecordStatus::NotStarted:
        color = QStringLiteral("#6B7785");
        break;
    case RecordStatus::Draft:
        color = QStringLiteral("#B26A00");
        break;
    case RecordStatus::Submitted:
        color = QStringLiteral("#1B5E20");
        break;
    }
    m_badge->setStyleSheet(
        QStringLiteral("color: %1; border: 1px solid %1; border-radius: 10px;"
                       " padding: 2px 10px; font-weight: 600;")
            .arg(color));
}

void EssPage::setEditingEnabled(bool enabled)
{
    for (QComboBox *combo : m_answers)
        combo->setEnabled(enabled);
    m_saveButton->setEnabled(enabled);
    m_submitButton->setEnabled(enabled);
    if (!enabled)
        m_reloadButton->setEnabled(false);
}

void EssPage::setStatus(const QString &text, bool isError)
{
    if (m_statusLabel) {
        m_statusLabel->setText(text);
        if (!isError) {
            m_statusLabel->setStyleSheet(QString());
        } else {
            const bool darkTheme = palette().color(QPalette::Window).lightness() < 128;
            m_statusLabel->setStyleSheet(
                QStringLiteral("color: %1;").arg(darkTheme ? QStringLiteral("#FF8A80")
                                                           : QStringLiteral("#B00020")));
        }
    }
    if (m_context)
        m_context->requestStatusMessage(text);
}

void EssPage::onAnswerChanged(int index)
{
    if (m_loading || index < 0 || index >= ess::kItemCount || m_record.isLocked())
        return;

    m_record.answers[index] = ess::answerFromCode(m_answers[index]->currentData().toInt());
    if (m_record.status == RecordStatus::NotStarted)
        m_record.status = RecordStatus::Draft;

    m_dirty = true;
    updateBadge();
    refreshSummary();
    setStatus(QStringLiteral("有未保存的修改。"));
}

void EssPage::onSaveDraft()
{
    if (m_record.isLocked())
        return;

    m_record.status = RecordStatus::Draft;
    m_savedRecord = m_record;
    m_dirty = false;
    updateBadge();
    refreshSummary();
    setStatus(QStringLiteral("草稿已保存（演示模式：仅保存在内存）。"));
}

void EssPage::onSubmit()
{
    if (m_record.isLocked())
        return;

    const QStringList errors = ess::validateForSubmit(m_record);
    if (!errors.isEmpty()) {
        setStatus(errors.join(QStringLiteral("；")), true);
        return;
    }

    m_record.status = RecordStatus::Submitted;
    m_savedRecord = m_record;
    m_dirty = false;
    setEditingEnabled(false);
    updateBadge();
    refreshSummary();
    setStatus(QStringLiteral("已提交：全部答案、题项状态与总分已锁定为只读。"));
}

void EssPage::onReload()
{
    if (m_record.isLocked())
        return;

    m_record = m_savedRecord;
    applyRecordToUi();
    setStatus(QStringLiteral("已恢复到最近一次保存的草稿。"));
}

} // namespace ads
