#include "ScaleStatPage.h"

#include "ui/widgets/CommonWidgets.h"

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace {

struct ScaleSummary
{
    QString scaleCode;
    int total = 0;
    int submitted = 0;
    int draft = 0;
    int voided = 0;
    int other = 0;
    QString earliest;
    QString latest;
    QVector<QString> patients;
};

QTableWidgetItem *makeItem(const QString &text, int alignment = Qt::AlignCenter)
{
    auto *item = new QTableWidgetItem(text);
    item->setTextAlignment(alignment | Qt::AlignVCenter);
    return item;
}

QString percentText(int part, int total)
{
    if (total <= 0)
        return QStringLiteral("—");
    return QStringLiteral("%1%").arg(qRound(part * 100.0 / total));
}

}

ScaleStatPage::ScaleStatPage(AssessmentQueryGateway *gateway, QWidget *parent)
    : QWidget(parent)
    , m_gateway(gateway)
{
    buildUi();
    refresh();
}

void ScaleStatPage::buildUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *header = new PageHeader(QStringLiteral("量表统计"),
                                  QStringLiteral("按公共 scale_code 汇总答卷数、状态分布与覆盖患者"), this);
    QPushButton *refreshButton = header->addAction(QStringLiteral("刷新数据"));
    connect(refreshButton, &QPushButton::clicked, this, &ScaleStatPage::refresh);
    layout->addWidget(header);

    m_sourceLabel = new QLabel(m_gateway ? m_gateway->sourceLabel() : QString(), this);
    m_sourceLabel->setObjectName(QStringLiteral("hint"));
    m_sourceLabel->setWordWrap(true);
    layout->addWidget(m_sourceLabel);

    auto *statRow = new QHBoxLayout();
    statRow->setSpacing(12);
    statRow->addWidget(buildStatCard(QStringLiteral("答卷总数"), &m_totalValue));
    statRow->addWidget(buildStatCard(QStringLiteral("已生效"), &m_submittedValue));
    statRow->addWidget(buildStatCard(QStringLiteral("草稿"), &m_draftValue));
    statRow->addWidget(buildStatCard(QStringLiteral("覆盖患者"), &m_patientValue));
    layout->addLayout(statRow);

    auto *card = new SectionCard(QStringLiteral("按量表编码汇总"), this);

    auto *toolRow = new QHBoxLayout();
    toolRow->setSpacing(8);
    m_scope = new QComboBox(this);
    m_scope->addItem(QStringLiteral("全部医院"));
    toolRow->addWidget(new QLabel(QStringLiteral("统计范围"), this));
    toolRow->addWidget(m_scope);
    toolRow->addStretch(1);
    card->body()->addLayout(toolRow);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(9);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("量表编码"),
        QStringLiteral("答卷数"),
        QStringLiteral("已生效"),
        QStringLiteral("草稿"),
        QStringLiteral("已作废"),
        QStringLiteral("已生效占比"),
        QStringLiteral("覆盖患者"),
        QStringLiteral("最早评估"),
        QStringLiteral("最晚评估")
    });
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setShowGrid(false);
    m_table->setWordWrap(false);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setHighlightSections(false);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    m_empty = new QLabel(QStringLiteral("统一结果库中还没有答卷，先完成一次量表提交后即可统计"), this);
    m_empty->setObjectName(QStringLiteral("hint"));
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setVisible(false);

    card->body()->addWidget(m_table, 1);
    card->body()->addWidget(m_empty);
    layout->addWidget(card, 1);

    connect(m_scope, &QComboBox::currentTextChanged, this, [this]() { fillTable(); });
    connect(m_table, &QTableWidget::itemDoubleClicked, this, [this](QTableWidgetItem *item) {
        if (!item || !m_gateway)
            return;
        QTableWidgetItem *codeCell = m_table->item(item->row(), 0);
        if (!codeCell)
            return;
        // 双击量表编码：取该量表最近一份答卷的患者，跳转到量表录入模块。
        AssessmentQueryFilter filter;
        filter.scaleCode = codeCell->text();
        const QVector<ads::AssessmentSession> sessions = m_gateway->sessions(filter);
        for (const ads::AssessmentSession &session : sessions) {
            if (!session.patientId.isEmpty()) {
                emit openScaleRequested(session.patientId);
                return;
            }
        }
    });
}

QWidget *ScaleStatPage::buildStatCard(const QString &caption, QLabel **valueLabel)
{
    auto *frame = new QFrame(this);
    frame->setObjectName(QStringLiteral("panel"));
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(14, 10, 14, 12);
    layout->setSpacing(2);

    auto *value = new QLabel(QStringLiteral("—"), frame);
    value->setObjectName(QStringLiteral("statValue"));

    auto *label = new QLabel(caption, frame);
    label->setObjectName(QStringLiteral("muted"));

    layout->addWidget(value);
    layout->addWidget(label);

    *valueLabel = value;
    return frame;
}

void ScaleStatPage::refresh()
{
    if (m_sourceLabel && m_gateway)
        m_sourceLabel->setText(m_gateway->sourceLabel());

    if (m_gateway) {
        const QString current = m_scope->currentText();
        QVector<QString> hospitals;
        const QVector<ads::AssessmentSession> all = m_gateway->sessions(AssessmentQueryFilter());
        for (const ads::AssessmentSession &session : all) {
            if (!session.hospitalId.isEmpty() && !hospitals.contains(session.hospitalId))
                hospitals.append(session.hospitalId);
        }
        hospitals.sort();

        m_scope->blockSignals(true);
        m_scope->clear();
        m_scope->addItem(QStringLiteral("全部医院"));
        for (const QString &hospital : hospitals)
            m_scope->addItem(hospital);
        const int index = hospitals.isEmpty() ? 0 : m_scope->findText(current);
        m_scope->setCurrentIndex(index >= 0 ? index : 0);
        m_scope->blockSignals(false);
    }

    fillTable();
}

void ScaleStatPage::fillTable()
{
    if (!m_gateway) {
        m_table->setRowCount(0);
        m_table->setVisible(false);
        m_empty->setVisible(true);
        return;
    }

    AssessmentQueryFilter filter;
    const QString scope = m_scope->currentText();
    const bool allHospitals = scope.isEmpty() || scope == QStringLiteral("全部医院");
    if (!allHospitals)
        filter.keyword = scope;

    const QVector<ads::AssessmentSession> sessions = m_gateway->sessions(filter);

    QVector<ScaleSummary> summaries;
    QVector<QString> patients;

    for (const ads::AssessmentSession &session : sessions) {
        if (!allHospitals && session.hospitalId != scope)
            continue;

        int index = -1;
        for (int i = 0; i < summaries.size(); ++i) {
            if (summaries.at(i).scaleCode == session.scaleCode) {
                index = i;
                break;
            }
        }
        if (index < 0) {
            ScaleSummary summary;
            summary.scaleCode = session.scaleCode;
            summaries.append(summary);
            index = summaries.size() - 1;
        }

        ScaleSummary &summary = summaries[index];
        ++summary.total;
        if (session.state == QStringLiteral("submitted"))
            ++summary.submitted;
        else if (session.state == QStringLiteral("draft"))
            ++summary.draft;
        else if (session.state == QStringLiteral("voided"))
            ++summary.voided;
        else
            ++summary.other;

        if (!session.assessmentDate.isEmpty()) {
            if (summary.earliest.isEmpty() || session.assessmentDate < summary.earliest)
                summary.earliest = session.assessmentDate;
            if (summary.latest.isEmpty() || session.assessmentDate > summary.latest)
                summary.latest = session.assessmentDate;
        }

        if (!session.patientId.isEmpty()) {
            if (!summary.patients.contains(session.patientId))
                summary.patients.append(session.patientId);
            if (!patients.contains(session.patientId))
                patients.append(session.patientId);
        }
    }

    std::sort(summaries.begin(), summaries.end(),
              [](const ScaleSummary &left, const ScaleSummary &right) {
                  if (left.total != right.total)
                      return left.total > right.total;
                  return left.scaleCode < right.scaleCode;
              });

    int submitted = 0;
    int draft = 0;
    for (const ScaleSummary &summary : summaries) {
        submitted += summary.submitted;
        draft += summary.draft;
    }

    m_totalValue->setText(QString::number(sessions.size()));
    m_submittedValue->setText(QString::number(submitted));
    m_draftValue->setText(QString::number(draft));
    m_patientValue->setText(QString::number(patients.size()));

    m_table->setRowCount(summaries.size());
    for (int row = 0; row < summaries.size(); ++row) {
        const ScaleSummary &summary = summaries.at(row);
        m_table->setItem(row, 0, makeItem(summary.scaleCode, Qt::AlignLeft));
        m_table->setItem(row, 1, makeItem(QString::number(summary.total)));
        m_table->setItem(row, 2, makeItem(QString::number(summary.submitted)));
        m_table->setItem(row, 3, makeItem(QString::number(summary.draft)));
        m_table->setItem(row, 4, makeItem(QString::number(summary.voided)));
        m_table->setItem(row, 5, makeItem(percentText(summary.submitted, summary.total)));
        m_table->setItem(row, 6, makeItem(QString::number(summary.patients.size())));
        m_table->setItem(row, 7, makeItem(summary.earliest.isEmpty() ? QStringLiteral("—")
                                                                    : summary.earliest));
        m_table->setItem(row, 8, makeItem(summary.latest.isEmpty() ? QStringLiteral("—")
                                                                  : summary.latest));
        m_table->setRowHeight(row, 34);
    }

    const bool empty = summaries.isEmpty();
    m_table->setVisible(!empty);
    m_empty->setVisible(empty);
    m_empty->setText(m_gateway->isAvailable()
                         ? QStringLiteral("当前范围内还没有答卷；先完成一次量表提交后即可统计")
                         : m_gateway->sourceLabel());
}

int ScaleStatPage::tableRowCount() const
{
    return m_table && m_table->isVisible() ? m_table->rowCount() : 0;
}

int ScaleStatPage::countFor(const QString &scaleCode) const
{
    if (!m_table || !m_table->isVisible())
        return -1;

    for (int row = 0; row < m_table->rowCount(); ++row) {
        QTableWidgetItem *codeCell = m_table->item(row, 0);
        if (codeCell && codeCell->text() == scaleCode) {
            QTableWidgetItem *totalCell = m_table->item(row, 1);
            return totalCell ? totalCell->text().toInt() : -1;
        }
    }
    return -1;
}
