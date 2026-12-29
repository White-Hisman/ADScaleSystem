#include "ScaleQueryPage.h"

#include "ui/widgets/CommonWidgets.h"

#include <QComboBox>
#include <QDate>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStyle>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {

// 状态取值与 C 的本地会话层一致，界面统一显示中文。
QString stateText(const QString &state)
{
    if (state == QStringLiteral("draft"))
        return QStringLiteral("草稿");
    if (state == QStringLiteral("submitted"))
        return QStringLiteral("已生效");
    if (state == QStringLiteral("voided"))
        return QStringLiteral("已作废");
    return state.isEmpty() ? QStringLiteral("未知") : state;
}

QString elapsedText(qint64 milliseconds)
{
    if (milliseconds <= 0)
        return QStringLiteral("—");
    const qint64 totalSeconds = milliseconds / 1000;
    return QStringLiteral("%1:%2")
        .arg(totalSeconds / 60, 2, 10, QChar('0'))
        .arg(totalSeconds % 60, 2, 10, QChar('0'));
}

QTableWidgetItem *makeItem(const QString &text, int alignment = Qt::AlignCenter)
{
    auto *item = new QTableWidgetItem(text);
    item->setTextAlignment(alignment | Qt::AlignVCenter);
    return item;
}

void setInvalid(QWidget *widget, bool invalid)
{
    widget->setProperty("invalid", invalid);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}

}

ScaleQueryPage::ScaleQueryPage(AssessmentQueryGateway *gateway, QWidget *parent)
    : QWidget(parent)
    , m_gateway(gateway)
{
    buildUi();
    refresh();
}

void ScaleQueryPage::buildUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    m_header = new PageHeader(QStringLiteral("量表查询"),
                              QStringLiteral("按患者、量表编码、评估日期与状态检索答卷，选中后查看字段级明细"),
                              this);
    QPushButton *refreshButton = m_header->addAction(QStringLiteral("刷新数据"));
    connect(refreshButton, &QPushButton::clicked, this, &ScaleQueryPage::refresh);
    layout->addWidget(m_header);

    m_sourceLabel = new QLabel(m_gateway ? m_gateway->sourceLabel() : QString(), this);
    m_sourceLabel->setObjectName(QStringLiteral("hint"));
    m_sourceLabel->setWordWrap(true);
    layout->addWidget(m_sourceLabel);

    auto *condition = new SectionCard(QStringLiteral("查询条件"), this);

    auto *firstRow = new QHBoxLayout();
    firstRow->setSpacing(8);

    m_keyword = new QLineEdit(this);
    m_keyword->setPlaceholderText(QStringLiteral("患者标识 / 答卷标识 / 医院编码"));
    m_keyword->setClearButtonEnabled(true);

    m_scaleCode = new QComboBox(this);
    m_scaleCode->addItem(QStringLiteral("全部量表编码"));

    m_state = new QComboBox(this);
    m_state->addItem(QStringLiteral("全部状态"));
    m_state->addItem(QStringLiteral("草稿"));
    m_state->addItem(QStringLiteral("已生效"));
    m_state->addItem(QStringLiteral("已作废"));

    firstRow->addWidget(m_keyword, 1);
    firstRow->addWidget(m_scaleCode);
    firstRow->addWidget(m_state);

    auto *secondRow = new QHBoxLayout();
    secondRow->setSpacing(8);

    m_fromText = new QLineEdit(this);
    m_fromText->setPlaceholderText(QStringLiteral("评估起 yyyy-MM-dd"));
    m_toText = new QLineEdit(this);
    m_toText->setPlaceholderText(QStringLiteral("评估止 yyyy-MM-dd"));

    auto *queryButton = new QPushButton(QStringLiteral("查询"), this);
    queryButton->setObjectName(QStringLiteral("primary"));
    auto *resetButton = new QPushButton(QStringLiteral("重置"), this);

    secondRow->addWidget(new QLabel(QStringLiteral("评估日期"), this));
    secondRow->addWidget(m_fromText, 1);
    secondRow->addWidget(new QLabel(QStringLiteral("至"), this));
    secondRow->addWidget(m_toText, 1);
    secondRow->addStretch(1);
    secondRow->addWidget(queryButton);
    secondRow->addWidget(resetButton);

    condition->body()->addLayout(firstRow);
    condition->body()->addLayout(secondRow);
    layout->addWidget(condition);

    auto *statRow = new QHBoxLayout();
    statRow->setSpacing(12);
    statRow->addWidget(buildStatCard(QStringLiteral("命中答卷"), &m_totalValue));
    statRow->addWidget(buildStatCard(QStringLiteral("已生效"), &m_submittedValue));
    statRow->addWidget(buildStatCard(QStringLiteral("草稿"), &m_draftValue));
    statRow->addWidget(buildStatCard(QStringLiteral("覆盖患者"), &m_patientValue));
    layout->addLayout(statRow);

    auto *resultCard = new SectionCard(QStringLiteral("答卷列表"), this);
    m_table = new QTableWidget(this);
    m_table->setColumnCount(8);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("评估日期"),
        QStringLiteral("患者标识"),
        QStringLiteral("量表编码"),
        QStringLiteral("状态"),
        QStringLiteral("修订"),
        QStringLiteral("计时"),
        QStringLiteral("医院编码"),
        QStringLiteral("答卷标识")
    });
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setAlternatingRowColors(false);
    m_table->setShowGrid(false);
    m_table->setWordWrap(false);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setHighlightSections(false);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    m_empty = new QLabel(QStringLiteral("没有符合条件的答卷"), this);
    m_empty->setObjectName(QStringLiteral("hint"));
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setVisible(false);

    resultCard->body()->addWidget(m_table, 1);
    resultCard->body()->addWidget(m_empty);
    layout->addWidget(resultCard, 3);

    auto *detailCard = new SectionCard(QStringLiteral("答卷明细"), this);
    m_detailTitle = new QLabel(QStringLiteral("选中上方任一份答卷查看字段级明细"), this);
    m_detailTitle->setObjectName(QStringLiteral("hint"));
    m_detailTitle->setWordWrap(true);
    detailCard->body()->addWidget(m_detailTitle);

    m_detailTable = new QTableWidget(this);
    m_detailTable->setColumnCount(7);
    m_detailTable->setHorizontalHeaderLabels({
        QStringLiteral("字段编码"),
        QStringLiteral("实例"),
        QStringLiteral("用途"),
        QStringLiteral("值类型"),
        QStringLiteral("取值"),
        QStringLiteral("作答状态"),
        QStringLiteral("选项码")
    });
    m_detailTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_detailTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_detailTable->setShowGrid(false);
    m_detailTable->setWordWrap(false);
    m_detailTable->verticalHeader()->setVisible(false);
    m_detailTable->horizontalHeader()->setHighlightSections(false);
    m_detailTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_detailTable->setVisible(false);

    m_detailHint = new QLabel(this);
    m_detailHint->setObjectName(QStringLiteral("hint"));
    m_detailHint->setWordWrap(true);
    m_detailHint->setVisible(false);

    detailCard->body()->addWidget(m_detailTable, 1);
    detailCard->body()->addWidget(m_detailHint);
    layout->addWidget(detailCard, 2);

    connect(queryButton, &QPushButton::clicked, this, &ScaleQueryPage::runQuery);
    connect(resetButton, &QPushButton::clicked, this, [this]() {
        m_keyword->clear();
        m_scaleCode->setCurrentIndex(0);
        m_state->setCurrentIndex(0);
        m_fromText->clear();
        m_toText->clear();
        setInvalid(m_fromText, false);
        setInvalid(m_toText, false);
        runQuery();
    });
    connect(m_keyword, &QLineEdit::returnPressed, this, &ScaleQueryPage::runQuery);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, [this]() {
        showDetail(m_table->currentRow());
    });
    connect(m_table, &QTableWidget::itemDoubleClicked, this, [this](QTableWidgetItem *item) {
        if (!item || item->row() < 0 || item->row() >= m_result.size())
            return;
        m_selectedRow = item->row();
        openSelected();
    });
    // 键盘回车同样打开（QAbstractItemView 的 activated 覆盖回车与部分双击场景）。
    connect(m_table, &QTableWidget::itemActivated, this, [this](QTableWidgetItem *item) {
        if (!item || item->row() < 0 || item->row() >= m_result.size())
            return;
        m_selectedRow = item->row();
        openSelected();
    });
}

void ScaleQueryPage::openSelected()
{
    if (m_selectedRow < 0 || m_selectedRow >= m_result.size())
        return;
    const ads::AssessmentSession &session = m_result.at(m_selectedRow);
    if (!session.patientId.isEmpty())
        emit openScaleRequested(session.patientId);
}

QWidget *ScaleQueryPage::buildStatCard(const QString &caption, QLabel **valueLabel)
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

void ScaleQueryPage::reloadScaleCodes()
{
    if (!m_gateway)
        return;

    const QString current = m_scaleCode->currentIndex() > 0 ? m_scaleCode->currentText() : QString();

    m_scaleCode->blockSignals(true);
    m_scaleCode->clear();
    m_scaleCode->addItem(QStringLiteral("全部量表编码"));
    const QStringList codes = m_gateway->scaleCodes();
    for (const QString &code : codes)
        m_scaleCode->addItem(code);

    if (!current.isEmpty()) {
        const int index = m_scaleCode->findText(current);
        m_scaleCode->setCurrentIndex(index >= 0 ? index : 0);
    }
    m_scaleCode->blockSignals(false);
}

void ScaleQueryPage::refresh()
{
    if (m_sourceLabel && m_gateway)
        m_sourceLabel->setText(m_gateway->sourceLabel());
    reloadScaleCodes();
    runQuery();
}

void ScaleQueryPage::runQuery()
{
    if (!m_gateway) {
        m_table->setRowCount(0);
        m_table->setVisible(false);
        m_empty->setText(QStringLiteral("查询入口未初始化"));
        m_empty->setVisible(true);
        return;
    }

    AssessmentQueryFilter filter;
    filter.keyword = m_keyword->text();
    filter.scaleCode = m_scaleCode->currentIndex() > 0 ? m_scaleCode->currentText() : QString();

    const QString state = m_state->currentText();
    if (state == QStringLiteral("草稿"))
        filter.state = QStringLiteral("draft");
    else if (state == QStringLiteral("已生效"))
        filter.state = QStringLiteral("submitted");
    else if (state == QStringLiteral("已作废"))
        filter.state = QStringLiteral("voided");

    bool fromOk = true;
    bool toOk = true;
    const QString fromText = m_fromText->text().trimmed();
    const QString toText = m_toText->text().trimmed();

    if (!fromText.isEmpty()) {
        filter.dateFrom = QDate::fromString(fromText, QStringLiteral("yyyy-MM-dd"))
                              .toString(QStringLiteral("yyyy-MM-dd"));
        fromOk = !filter.dateFrom.isEmpty();
    }
    if (!toText.isEmpty()) {
        filter.dateTo = QDate::fromString(toText, QStringLiteral("yyyy-MM-dd"))
                            .toString(QStringLiteral("yyyy-MM-dd"));
        toOk = !filter.dateTo.isEmpty();
    }

    setInvalid(m_fromText, !fromOk);
    setInvalid(m_toText, !toOk);

    if (!fromOk || !toOk) {
        m_result.clear();
        m_table->setRowCount(0);
        m_table->setVisible(false);
        m_empty->setText(QStringLiteral("日期格式应为 yyyy-MM-dd，请修正后重新查询"));
        m_empty->setVisible(true);
        m_totalValue->setText(QStringLiteral("—"));
        m_submittedValue->setText(QStringLiteral("—"));
        m_draftValue->setText(QStringLiteral("—"));
        m_patientValue->setText(QStringLiteral("—"));
        clearDetail(QStringLiteral("请先修正日期格式"));
        return;
    }

    m_empty->setText(QStringLiteral("没有符合条件的答卷"));
    m_result = m_gateway->sessions(filter);
    fillTable();
}

void ScaleQueryPage::fillTable()
{
    m_table->setRowCount(m_result.size());
    m_selectedRow = -1;

    int submitted = 0;
    int draft = 0;
    QVector<QString> patients;

    for (int row = 0; row < m_result.size(); ++row) {
        const ads::AssessmentSession &session = m_result.at(row);

        m_table->setItem(row, 0, makeItem(session.assessmentDate));
        m_table->setItem(row, 1, makeItem(session.patientId, Qt::AlignLeft));
        m_table->setItem(row, 2, makeItem(session.scaleCode));
        m_table->setItem(row, 3, makeItem(stateText(session.state)));
        m_table->setItem(row, 4, makeItem(QString::number(session.revision)));
        m_table->setItem(row, 5, makeItem(elapsedText(session.elapsedMs)));
        m_table->setItem(row, 6, makeItem(session.hospitalId, Qt::AlignLeft));
        m_table->setItem(row, 7, makeItem(session.responseId, Qt::AlignLeft));
        m_table->setRowHeight(row, 34);

        if (session.state == QStringLiteral("submitted"))
            ++submitted;
        else if (session.state == QStringLiteral("draft"))
            ++draft;

        if (!session.patientId.isEmpty() && !patients.contains(session.patientId))
            patients.append(session.patientId);
    }

    m_totalValue->setText(QString::number(m_result.size()));
    m_submittedValue->setText(QString::number(submitted));
    m_draftValue->setText(QString::number(draft));
    m_patientValue->setText(QString::number(patients.size()));

    const bool empty = m_result.isEmpty();
    m_table->setVisible(!empty);
    m_empty->setVisible(empty);

    if (empty) {
        const bool available = m_gateway && m_gateway->isAvailable();
        m_empty->setText(available ? QStringLiteral("没有符合条件的答卷")
                                   : m_gateway->sourceLabel());
        clearDetail(available ? QStringLiteral("当前条件下没有答卷；可放宽条件或先完成一次量表提交")
                              : m_gateway->sourceLabel());
    } else {
        m_empty->setText(QStringLiteral("没有符合条件的答卷"));
        m_table->selectRow(0);
        showDetail(0);
    }
}

void ScaleQueryPage::showDetail(int row)
{
    if (!m_gateway || row < 0 || row >= m_result.size()) {
        clearDetail(QStringLiteral("选中上方任一份答卷查看字段级明细"));
        return;
    }

    m_selectedRow = row;
    const ads::AssessmentSession session = m_result.at(row);
    QString error;
    const QVector<ads::AssessmentResultRow> rows = m_gateway->rows(session, &error);

    m_detailTitle->setText(
        QStringLiteral("%1 · %2 · %3 · 修订 %4 · 医院 %5 · 共 %6 行明细")
            .arg(session.assessmentDate, session.scaleCode, stateText(session.state))
            .arg(session.revision)
            .arg(session.hospitalId)
            .arg(rows.size()));

    m_detailTable->setRowCount(rows.size());
    for (int index = 0; index < rows.size(); ++index) {
        const ads::AssessmentResultRow &result = rows.at(index);
        m_detailTable->setItem(index, 0, makeItem(result.fieldCode, Qt::AlignLeft));
        m_detailTable->setItem(index, 1, makeItem(result.occurrenceKey));
        m_detailTable->setItem(index, 2, makeItem(result.purpose));
        m_detailTable->setItem(index, 3, makeItem(result.valueType));
        m_detailTable->setItem(index, 4,
                               makeItem(result.valueJson.isEmpty() ? QStringLiteral("NULL")
                                                                  : result.valueJson,
                                        Qt::AlignLeft));
        m_detailTable->setItem(index, 5, makeItem(result.answerState));
        m_detailTable->setItem(index, 6,
                               makeItem(result.optionCode.isEmpty() ? QStringLiteral("NULL")
                                                                    : result.optionCode));
        m_detailTable->setRowHeight(index, 32);
    }

    const bool hasRows = !rows.isEmpty();
    m_detailTable->setVisible(hasRows);
    m_detailHint->setVisible(!hasRows);
    m_detailHint->setText(hasRows
                              ? QString()
                              : (error.isEmpty()
                                     ? QStringLiteral("该答卷暂无明细行（可能是已作废或仅保存了会话）")
                                     : error));
}

void ScaleQueryPage::clearDetail(const QString &message)
{
    m_selectedRow = -1;
    m_detailTitle->setText(message);
    m_detailTable->setRowCount(0);
    m_detailTable->setVisible(false);
    m_detailHint->setText(message);
    m_detailHint->setVisible(false);
}

int ScaleQueryPage::resultRowCount() const
{
    return m_table && m_table->isVisible() ? m_table->rowCount() : 0;
}

int ScaleQueryPage::detailRowCount() const
{
    return m_detailTable && m_detailTable->isVisible() ? m_detailTable->rowCount() : 0;
}
