#include "PatientDetailPage.h"

#include "PatientServiceAdapter.h"
#include "ui/theme/Theme.h"
#include "ui/widgets/CommonWidgets.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace {

void clearLayout(QLayout *layout)
{
    if (!layout)
        return;

    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *widget = item->widget())
            widget->deleteLater();
        if (QLayout *child = item->layout()) {
            clearLayout(child);
            delete child;
        }
        delete item;
    }
}

}

PatientDetailPage::PatientDetailPage(PatientServiceAdapter *store, QWidget *parent)
    : QWidget(parent)
    , m_repo(store)
{
    buildUi();
}

void PatientDetailPage::buildUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    m_header = new PageHeader(QStringLiteral("患者详情"), QString(), this);
    // 量表录入在临床模块完成：这里按当前患者直接跳转（A 裁定 CO-07 / CO-18），
    // 传 PatientRecord::uuid，目标模块读取 currentPatientUuid()。
    m_scaleButton = m_header->addAction(QStringLiteral("进入量表录入"), true);
    QPushButton *editButton = m_header->addAction(QStringLiteral("编辑资料"));
    m_removeButton = m_header->addAction(QStringLiteral("删除患者"));
    QPushButton *backButton = m_header->addAction(QStringLiteral("返回列表"));
    connect(m_scaleButton, &QPushButton::clicked, this, [this]() {
        if (m_uuid.isEmpty()) {
            m_hintLabel->setText(QStringLiteral("当前记录没有患者标识（uuid），无法跳转量表录入；"
                                                "请刷新列表后重试。"));
            return;
        }
        emit openScaleRequested(m_uuid);
    });
    connect(editButton, &QPushButton::clicked, this, [this]() {
        if (!m_code.isEmpty())
            emit editRequested(m_code);
    });
    // 删除走两步确认（再次点击同一按钮），避免误删，也不依赖模态对话框，便于自动化测试。
    connect(m_removeButton, &QPushButton::clicked, this, [this]() {
        if (!m_confirmingRemove) {
            m_confirmingRemove = true;
            m_removeButton->setText(QStringLiteral("确认删除"));
            return;
        }
        doRemove();
    });
    connect(backButton, &QPushButton::clicked, this, &PatientDetailPage::backRequested);

    auto *badgeRow = new QHBoxLayout();
    badgeRow->setContentsMargins(0, 0, 0, 0);
    badgeRow->setSpacing(8);
    m_badge = new StatusBadge(this);
    badgeRow->addWidget(m_badge);
    badgeRow->addStretch(1);

    layout->addWidget(m_header);
    layout->addLayout(badgeRow);

    auto *columns = new QHBoxLayout();
    columns->setSpacing(12);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(buildMainColumn());

    columns->addWidget(scroll, 1);
    columns->addWidget(buildAssistColumn());
    layout->addLayout(columns, 1);
}

QWidget *PatientDetailPage::buildMainColumn()
{
    auto *container = new QWidget();
    auto *layout = new QVBoxLayout(container);
    layout->setContentsMargins(0, 0, 8, 0);
    layout->setSpacing(12);

    auto *info = new SectionCard(QStringLiteral("基本信息"), container);
    m_infoBody = info->body();

    auto *timeline = new SectionCard(QStringLiteral("随访与评估记录"), container);
    m_timelineBody = timeline->body();

    m_scaleHint = new QLabel(container);
    m_scaleHint->setObjectName(QStringLiteral("hint"));
    m_scaleHint->setWordWrap(true);

    layout->addWidget(info);
    layout->addWidget(timeline);
    layout->addWidget(m_scaleHint);
    layout->addStretch(1);

    return container;
}

QWidget *PatientDetailPage::buildAssistColumn()
{
    auto *column = new QWidget(this);
    column->setFixedWidth(Theme::Size::AssistWidth);
    auto *layout = new QVBoxLayout(column);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);

    auto *progressCard = new SectionCard(QStringLiteral("量表完成度"), column);
    m_progress = new QProgressBar(column);
    m_progress->setRange(0, 100);
    m_progress->setTextVisible(false);
    m_progress->setFixedHeight(10);
    m_progressText = new QLabel(column);
    m_progressText->setObjectName(QStringLiteral("statValue"));
    progressCard->body()->addWidget(m_progressText);
    progressCard->body()->addWidget(m_progress);

    auto *hintCard = new SectionCard(QStringLiteral("操作提示"), column);
    m_hintLabel = new QLabel(column);
    m_hintLabel->setObjectName(QStringLiteral("hint"));
    m_hintLabel->setWordWrap(true);
    hintCard->body()->addWidget(m_hintLabel);

    auto *planCard = new SectionCard(QStringLiteral("后续计划"), column);
    auto *planText = new QLabel(
        QStringLiteral("点右上「进入量表录入」即按本患者打开临床量表模块；"
                       "答卷保存后可在「查询统计」模块按量表编码与患者检索。"),
        column);
    planText->setObjectName(QStringLiteral("hint"));
    planText->setWordWrap(true);
    planCard->body()->addWidget(planText);

    layout->addWidget(progressCard);
    layout->addWidget(hintCard);
    layout->addWidget(planCard);
    layout->addStretch(1);

    return column;
}

void PatientDetailPage::showPatient(const QString &code)
{
    const Patient value = m_repo->get(code);
    if (value.code.isEmpty()) {
        m_header->setTitle(QStringLiteral("患者详情"));
        m_header->setSubtitle(m_repo->lastError().isEmpty()
                                  ? QStringLiteral("未找到病历号为 %1 的患者").arg(code)
                                  : m_repo->lastError());
        return;
    }

    m_code = value.code;
    m_uuid = value.uuid;
    m_confirmingRemove = false;
    m_removeButton->setText(QStringLiteral("删除患者"));

    m_header->setTitle(value.name);
    m_header->setSubtitle(QStringLiteral("%1 · %2 · %3 岁 · %4")
                              .arg(value.code, value.gender)
                              .arg(value.age())
                              .arg(value.hospital));
    m_badge->setStatus(value.status);

    clearLayout(m_infoBody);
    clearLayout(m_timelineBody);

    const QList<QPair<QString, QString>> rows{
        {QStringLiteral("病历号"), value.code},
        {QStringLiteral("姓名"), value.name},
        {QStringLiteral("性别"), value.gender},
        {QStringLiteral("出生日期"), value.birth.toString(QStringLiteral("yyyy-MM-dd"))},
        {QStringLiteral("年龄"), QStringLiteral("%1 岁").arg(value.age())},
        {QStringLiteral("身份证号"), value.maskedIdCard().isEmpty() ? QStringLiteral("未填写") : value.maskedIdCard()},
        {QStringLiteral("文化程度"), value.education.isEmpty() ? QStringLiteral("未填写") : value.education},
        {QStringLiteral("职业"), value.occupation.isEmpty() ? QStringLiteral("未填写") : value.occupation},
        {QStringLiteral("联系电话"), value.maskedPhone().isEmpty() ? QStringLiteral("未填写") : value.maskedPhone()},
        {QStringLiteral("现住址"), value.address.isEmpty() ? QStringLiteral("未填写") : value.address},
        {QStringLiteral("联系人"), value.contactName.isEmpty() ? QStringLiteral("未填写") : value.contactName},
        {QStringLiteral("与患者关系"), value.contactRelation.isEmpty() ? QStringLiteral("未填写") : value.contactRelation},
        {QStringLiteral("联系人电话"), value.contactPhone.isEmpty() ? QStringLiteral("未填写") : value.contactPhone},
        {QStringLiteral("建档日期"), value.createdAt.toString(QStringLiteral("yyyy-MM-dd"))},
        {QStringLiteral("建档医院"), value.hospitalId.isEmpty() ? value.hospital
                                                          : QStringLiteral("%1（%2）")
                                                                .arg(value.hospital, value.hospitalId)},
        {QStringLiteral("患者标识"), value.uuid.isEmpty() ? QStringLiteral("未提供") : value.uuid},
        {QStringLiteral("备注"), value.note.isEmpty() ? QStringLiteral("无") : value.note}
    };

    for (const auto &row : rows) {
        auto *line = new QWidget();
        auto *lineLayout = new QHBoxLayout(line);
        lineLayout->setContentsMargins(0, 2, 0, 2);
        lineLayout->setSpacing(8);

        auto *caption = new QLabel(row.first);
        caption->setObjectName(QStringLiteral("muted"));
        caption->setMinimumWidth(96);
        caption->setMaximumWidth(96);

        auto *content = new QLabel(row.second);
        content->setObjectName(QStringLiteral("fieldValue"));
        content->setWordWrap(true);
        content->setTextInteractionFlags(Qt::TextSelectableByMouse);

        lineLayout->addWidget(caption);
        lineLayout->addWidget(content, 1);
        m_infoBody->addWidget(line);
    }

    auto *createdNode = new QFrame();
    createdNode->setObjectName(QStringLiteral("panel"));
    auto *createdLayout = new QVBoxLayout(createdNode);
    createdLayout->setContentsMargins(12, 10, 12, 10);
    createdLayout->setSpacing(4);

    auto *createdTitle = new QLabel(QStringLiteral("建档"));
    createdTitle->setObjectName(QStringLiteral("sectionTitle"));
    auto *createdDetail = new QLabel(
        QStringLiteral("%1 · 由 %2 建立患者档案")
            .arg(value.createdAt.toString(QStringLiteral("yyyy-MM-dd")), value.hospital));
    createdDetail->setObjectName(QStringLiteral("hint"));
    createdDetail->setWordWrap(true);
    createdLayout->addWidget(createdTitle);
    createdLayout->addWidget(createdDetail);
    m_timelineBody->addWidget(createdNode);

    if (value.lastVisit.isValid()) {
        auto *visitNode = new QFrame();
        visitNode->setObjectName(QStringLiteral("panel"));
        auto *visitLayout = new QVBoxLayout(visitNode);
        visitLayout->setContentsMargins(12, 10, 12, 10);
        visitLayout->setSpacing(4);

        auto *visitTitle = new QLabel(QStringLiteral("最近一次随访"));
        visitTitle->setObjectName(QStringLiteral("sectionTitle"));
        auto *visitDetail = new QLabel(
            QStringLiteral("%1 · 已完成 %2 / %3 项量表")
                .arg(value.lastVisit.toString(QStringLiteral("yyyy-MM-dd hh:mm")))
                .arg(value.scaleDone)
                .arg(value.scaleTotal));
        visitDetail->setObjectName(QStringLiteral("hint"));
        visitDetail->setWordWrap(true);
        visitLayout->addWidget(visitTitle);
        visitLayout->addWidget(visitDetail);
        m_timelineBody->addWidget(visitNode);
    }

    auto *nextNode = new QFrame();
    nextNode->setObjectName(QStringLiteral("panel"));
    auto *nextLayout = new QVBoxLayout(nextNode);
    nextLayout->setContentsMargins(12, 10, 12, 10);
    nextLayout->setSpacing(4);

    const int remaining = qMax(0, value.scaleTotal - value.scaleDone);
    auto *nextTitle = new QLabel(value.status == PatientStatus::Archived
                                     ? QStringLiteral("归档")
                                     : QStringLiteral("待办"));
    nextTitle->setObjectName(QStringLiteral("sectionTitle"));
    auto *nextDetail = new QLabel(value.status == PatientStatus::Archived
                                      ? QStringLiteral("已完成阶段性评估，档案转为只读")
                                      : QStringLiteral("尚有 %1 项量表未完成，可在随访节点继续录入")
                                            .arg(remaining));
    nextDetail->setObjectName(QStringLiteral("hint"));
    nextDetail->setWordWrap(true);
    nextLayout->addWidget(nextTitle);
    nextLayout->addWidget(nextDetail);
    m_timelineBody->addWidget(nextNode);

    const int percent = qRound(value.completion() * 100.0);
    m_progress->setValue(percent);
    m_progressText->setText(QStringLiteral("%1 / %2 项").arg(value.scaleDone).arg(value.scaleTotal));

    m_scaleHint->setText(
        QStringLiteral("量表录入在「临床资料与量表」模块完成。点右上「进入量表录入」即按本患者"
                       "（标识 %1）打开，临床页只列出该患者的随访与答卷。")
            .arg(value.uuid.isEmpty() ? QStringLiteral("未提供") : value.uuid));

    if (percent >= 100)
        m_hintLabel->setText(QStringLiteral("本期量表已全部完成，可归档或安排下一次随访。"));
    else if (percent <= 0)
        m_hintLabel->setText(QStringLiteral("尚未开始量表录入，建议先完成知情同意与一般资料。"));
    else
        m_hintLabel->setText(QStringLiteral("还有 %1 项量表未完成，可在随访节点中继续录入。").arg(remaining));
}

QString PatientDetailPage::currentCode() const
{
    return m_code;
}

QString PatientDetailPage::currentUuid() const
{
    return m_uuid;
}

void PatientDetailPage::notify(const QString &text)
{
    if (m_hintLabel)
        m_hintLabel->setText(text);
}

void PatientDetailPage::doRemove()
{
    QString error;
    if (!m_repo->remove(m_code, &error)) {
        m_confirmingRemove = false;
        m_removeButton->setText(QStringLiteral("删除患者"));
        m_hintLabel->setText(QStringLiteral("删除失败：%1").arg(
            error.isEmpty() ? QStringLiteral("患者数据服务未响应") : error));
        return;
    }

    m_confirmingRemove = false;
    m_removeButton->setText(QStringLiteral("删除患者"));
    m_code.clear();
    m_uuid.clear();
    emit removedRequested();
}
