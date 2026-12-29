#include "PatientQueryPage.h"

#include "PatientServiceAdapter.h"
#include "ui/widgets/CommonWidgets.h"

#include <QComboBox>
#include <QDate>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStyle>
#include <QTableWidget>
#include <QVBoxLayout>

PatientQueryPage::PatientQueryPage(PatientServiceAdapter *store, QWidget *parent)
    : QWidget(parent)
    , m_repo(store)
{
    buildUi();
    refresh();
}

void PatientQueryPage::buildUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *header = new PageHeader(QStringLiteral("患者查询"),
                                  QStringLiteral("按姓名、病历号、性别、年龄段、状态与建档日期组合查询"),
                                  this);
    layout->addWidget(header);

    auto *condition = new SectionCard(QStringLiteral("查询条件"), this);

    auto *firstRow = new QHBoxLayout();
    firstRow->setSpacing(8);

    m_keyword = new QLineEdit(this);
    m_keyword->setPlaceholderText(QStringLiteral("姓名 / 病历号 / 电话 / 身份证"));
    m_keyword->setClearButtonEnabled(true);

    m_gender = new QComboBox(this);
    m_gender->addItem(QStringLiteral("全部"));
    m_gender->addItems(genderOptions());

    m_ageGroup = new QComboBox(this);
    m_ageGroup->addItems(ageGroupOptions());

    m_status = new QComboBox(this);
    m_status->addItem(QStringLiteral("全部"));
    m_status->addItems(statusOptions());

    firstRow->addWidget(m_keyword, 1);
    firstRow->addWidget(m_gender);
    firstRow->addWidget(m_ageGroup);
    firstRow->addWidget(m_status);

    auto *secondRow = new QHBoxLayout();
    secondRow->setSpacing(8);

    m_fromText = new QLineEdit(this);
    m_fromText->setPlaceholderText(QStringLiteral("建档起 yyyy-MM-dd"));
    m_toText = new QLineEdit(this);
    m_toText->setPlaceholderText(QStringLiteral("建档止 yyyy-MM-dd"));

    auto *queryButton = new QPushButton(QStringLiteral("查询"), this);
    queryButton->setObjectName(QStringLiteral("primary"));
    auto *resetButton = new QPushButton(QStringLiteral("重置"), this);

    secondRow->addWidget(new QLabel(QStringLiteral("建档日期"), this));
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
    statRow->addWidget(buildStatCard(QStringLiteral("命中人数"), &m_totalValue, this));
    statRow->addWidget(buildStatCard(QStringLiteral("其中在访"), &m_activeValue, this));
    statRow->addWidget(buildStatCard(QStringLiteral("平均年龄"), &m_ageValue, this));
    statRow->addWidget(buildStatCard(QStringLiteral("平均完成率"), &m_doneValue, this));
    layout->addLayout(statRow);

    auto *resultCard = new SectionCard(QStringLiteral("查询结果"), this);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(6);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("病历号"),
        QStringLiteral("姓名"),
        QStringLiteral("性别"),
        QStringLiteral("年龄"),
        QStringLiteral("建档日期"),
        QStringLiteral("状态")
    });
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setShowGrid(false);
    m_table->setWordWrap(false);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setHighlightSections(false);
    m_table->horizontalHeader()->setStretchLastSection(false);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    m_empty = new QLabel(QStringLiteral("没有符合条件的患者"), this);
    m_empty->setObjectName(QStringLiteral("hint"));
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setVisible(false);

    resultCard->body()->addWidget(m_table, 1);
    resultCard->body()->addWidget(m_empty);
    layout->addWidget(resultCard, 1);

    connect(queryButton, &QPushButton::clicked, this, &PatientQueryPage::runQuery);
    connect(resetButton, &QPushButton::clicked, this, &PatientQueryPage::reset);
    connect(m_keyword, &QLineEdit::returnPressed, this, &PatientQueryPage::runQuery);
    connect(m_table, &QTableWidget::itemDoubleClicked, this, [this](QTableWidgetItem *item) {
        if (!item)
            return;

        QTableWidgetItem *codeCell = m_table->item(item->row(), 0);
        if (codeCell)
            emit detailRequested(codeCell->data(Qt::UserRole).toString());
    });
}

QWidget *PatientQueryPage::buildStatCard(const QString &caption, QLabel **valueLabel, QWidget *parent)
{
    auto *frame = new QFrame(parent);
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

void PatientQueryPage::refresh()
{
    runQuery();
}

void PatientQueryPage::reset()
{
    m_keyword->clear();
    m_gender->setCurrentIndex(0);
    m_ageGroup->setCurrentIndex(0);
    m_status->setCurrentIndex(0);
    m_fromText->clear();
    m_toText->clear();
    runQuery();
}

void PatientQueryPage::runQuery()
{
    PatientQuery condition;
    condition.keyword = m_keyword->text();
    condition.gender = m_gender->currentText();
    condition.ageGroup = m_ageGroup->currentText();
    condition.status = m_status->currentText();

    bool fromOk = true;
    bool toOk = true;
    const QString fromText = m_fromText->text().trimmed();
    const QString toText = m_toText->text().trimmed();

    if (!fromText.isEmpty()) {
        condition.from = QDate::fromString(fromText, QStringLiteral("yyyy-MM-dd"));
        fromOk = condition.from.isValid();
    }

    if (!toText.isEmpty()) {
        condition.to = QDate::fromString(toText, QStringLiteral("yyyy-MM-dd"));
        toOk = condition.to.isValid();
    }

    m_fromText->setProperty("invalid", !fromOk);
    m_fromText->style()->unpolish(m_fromText);
    m_fromText->style()->polish(m_fromText);

    m_toText->setProperty("invalid", !toOk);
    m_toText->style()->unpolish(m_toText);
    m_toText->style()->polish(m_toText);

    if (!fromOk || !toOk) {
        m_table->setRowCount(0);
        m_table->setVisible(false);
        m_empty->setText(QStringLiteral("日期格式应为 yyyy-MM-dd，请修正后重新查询"));
        m_empty->setVisible(true);
        m_totalValue->setText(QStringLiteral("—"));
        m_activeValue->setText(QStringLiteral("—"));
        m_ageValue->setText(QStringLiteral("—"));
        m_doneValue->setText(QStringLiteral("—"));
        return;
    }

    m_empty->setText(QStringLiteral("没有符合条件的患者"));
    m_result = m_repo->query(condition);
    fillTable();
}

void PatientQueryPage::fillTable()
{
    m_table->setRowCount(m_result.size());

    int activeCount = 0;
    int ageSum = 0;
    double completionSum = 0.0;

    for (int row = 0; row < m_result.size(); ++row) {
        const Patient &item = m_result.at(row);

        auto *codeCell = new QTableWidgetItem(item.code);
        codeCell->setData(Qt::UserRole, item.code);

        m_table->setItem(row, 0, codeCell);
        m_table->setItem(row, 1, new QTableWidgetItem(item.maskedName()));
        m_table->setItem(row, 2, new QTableWidgetItem(item.gender));
        m_table->setItem(row, 3, new QTableWidgetItem(QString::number(item.age())));
        m_table->setItem(row, 4, new QTableWidgetItem(item.createdAt.toString(QStringLiteral("yyyy-MM-dd"))));
        m_table->setItem(row, 5, new QTableWidgetItem(item.status));
        m_table->setRowHeight(row, 36);

        for (int column = 0; column < m_table->columnCount(); ++column) {
            if (QTableWidgetItem *cell = m_table->item(row, column)) {
                cell->setTextAlignment(column == 0 ? Qt::AlignLeft | Qt::AlignVCenter
                                                   : Qt::AlignCenter);
            }
        }

        if (item.status == PatientStatus::Active)
            ++activeCount;
        ageSum += item.age();
        completionSum += item.completion();
    }

    const int total = m_result.size();
    m_totalValue->setText(QString::number(total));
    m_activeValue->setText(QString::number(activeCount));
    m_ageValue->setText(total > 0 ? QStringLiteral("%1 岁").arg(ageSum / total) : QStringLiteral("—"));
    m_doneValue->setText(total > 0
                             ? QStringLiteral("%1%").arg(qRound(completionSum / total * 100.0))
                             : QStringLiteral("—"));

    const bool empty = m_result.isEmpty();
    m_table->setVisible(!empty);
    m_empty->setVisible(empty);
}
