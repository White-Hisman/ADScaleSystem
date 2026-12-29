#include "PatientListPage.h"

#include "PatientServiceAdapter.h"
#include "ui/widgets/CommonWidgets.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

PatientListPage::PatientListPage(PatientServiceAdapter *store, QWidget *parent)
    : QWidget(parent)
    , m_repo(store)
{
    buildUi();
    refresh();
}

void PatientListPage::buildUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *header = new PageHeader(QStringLiteral("患者管理"), QString(), this);
    m_subtitle = header->subtitleLabel();
    QPushButton *addButton = header->addAction(QStringLiteral("新增患者"), true);
    m_editButton = header->addAction(QStringLiteral("编辑选中"));
    m_editButton->setEnabled(false);
    connect(addButton, &QPushButton::clicked, this, &PatientListPage::addRequested);
    connect(m_editButton, &QPushButton::clicked, this, &PatientListPage::openSelected);
    layout->addWidget(header);

    auto *filter = new SectionCard(QStringLiteral("筛选"), this);
    auto *filterRow = new QHBoxLayout();
    filterRow->setSpacing(8);

    m_keyword = new QLineEdit(this);
    m_keyword->setPlaceholderText(QStringLiteral("姓名 / 病历号 / 电话 / 身份证"));
    m_keyword->setClearButtonEnabled(true);

    m_gender = new QComboBox(this);
    m_gender->addItem(QStringLiteral("全部"));
    m_gender->addItems(genderOptions());

    m_status = new QComboBox(this);
    m_status->addItem(QStringLiteral("全部"));
    m_status->addItems(statusOptions());

    m_desensitize = new QCheckBox(QStringLiteral("脱敏显示"), this);
    m_desensitize->setChecked(true);

    auto *searchButton = new QPushButton(QStringLiteral("查询"), this);
    searchButton->setObjectName(QStringLiteral("primary"));
    auto *resetButton = new QPushButton(QStringLiteral("重置"), this);

    filterRow->addWidget(m_keyword, 1);
    filterRow->addWidget(m_gender);
    filterRow->addWidget(m_status);
    filterRow->addWidget(m_desensitize);
    filterRow->addWidget(searchButton);
    filterRow->addWidget(resetButton);
    filter->body()->addLayout(filterRow);
    layout->addWidget(filter);

    auto *tableCard = new SectionCard(QStringLiteral("患者列表"), this);
    tableCard->body()->setSpacing(8);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(9);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("病历号"),
        QStringLiteral("姓名"),
        QStringLiteral("性别"),
        QStringLiteral("年龄"),
        QStringLiteral("文化程度"),
        QStringLiteral("联系电话"),
        QStringLiteral("最近随访"),
        QStringLiteral("量表完成"),
        QStringLiteral("状态")
    });
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setShowGrid(false);
    m_table->setWordWrap(false);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(36);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setHighlightSections(false);
    m_table->setAlternatingRowColors(false);

    const QVector<int> columnWidths{130, 90, 70, 70, 120, 140, 120, 100, 90};
    for (int index = 0; index < columnWidths.size(); ++index)
        m_table->setColumnWidth(index, columnWidths.at(index));

    m_empty = new QLabel(QStringLiteral("没有符合条件的患者，调整筛选条件后重试"), this);
    m_empty->setObjectName(QStringLiteral("hint"));
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setVisible(false);

    m_pager = new Pager(this);

    tableCard->body()->addWidget(m_table, 1);
    tableCard->body()->addWidget(m_empty);
    tableCard->body()->addWidget(m_pager);
    layout->addWidget(tableCard, 1);

    connect(searchButton, &QPushButton::clicked, this, &PatientListPage::applyFilter);
    connect(resetButton, &QPushButton::clicked, this, [this]() {
        m_keyword->clear();
        m_gender->setCurrentIndex(0);
        m_status->setCurrentIndex(0);
        m_desensitize->setChecked(true);
        applyFilter();
    });
    connect(m_keyword, &QLineEdit::returnPressed, this, &PatientListPage::applyFilter);
    connect(m_desensitize, &QCheckBox::toggled, this, [this]() { fillTable(); });
    connect(m_pager, &Pager::pageChanged, this, [this](int page) {
        m_page = page;
        fillTable();
    });
    connect(m_table, &QTableWidget::itemDoubleClicked, this, [this](QTableWidgetItem *) {
        const QString code = selectedCode();
        if (!code.isEmpty())
            emit detailRequested(code);
    });
    connect(m_table, &QTableWidget::itemSelectionChanged, this, [this]() {
        m_editButton->setEnabled(!selectedCode().isEmpty());
    });
}

void PatientListPage::refresh()
{
    const int total = m_repo->count();
    const int active = m_repo->activeCount();
    if (m_subtitle)
        m_subtitle->setText(QStringLiteral("共 %1 位患者 · 在访 %2 位 · 已归档 %3 位")
                                .arg(total).arg(active).arg(total - active));

    applyFilter();
}

void PatientListPage::applyFilter()
{
    PatientQuery condition;
    condition.keyword = m_keyword->text();
    condition.gender = m_gender->currentText();
    condition.status = m_status->currentText();

    m_filtered = m_repo->query(condition);
    m_page = 1;
    m_pager->setTotal(m_filtered.size(), PatientPageSize);
    fillTable();
}

void PatientListPage::fillTable()
{
    const int start = (m_page - 1) * PatientPageSize;
    const int end = qMin(start + PatientPageSize, m_filtered.size());

    m_table->setRowCount(qMax(0, end - start));

    const bool mask = m_desensitize->isChecked();

    for (int row = start; row < end; ++row) {
        const Patient &item = m_filtered.at(row);
        const int viewRow = row - start;

        auto *codeCell = new QTableWidgetItem(item.code);
        codeCell->setData(Qt::UserRole, item.code);
        m_table->setItem(viewRow, 0, codeCell);
        m_table->setItem(viewRow, 1, new QTableWidgetItem(mask ? item.maskedName() : item.name));
        m_table->setItem(viewRow, 2, new QTableWidgetItem(item.gender));
        m_table->setItem(viewRow, 3, new QTableWidgetItem(QString::number(item.age())));
        m_table->setItem(viewRow, 4, new QTableWidgetItem(item.education));
        m_table->setItem(viewRow, 5, new QTableWidgetItem(mask ? item.maskedPhone() : item.phone));
        m_table->setItem(viewRow, 6, new QTableWidgetItem(
            item.lastVisit.isValid() ? item.lastVisit.toString(QStringLiteral("yyyy-MM-dd")) : QStringLiteral("—")));
        m_table->setItem(viewRow, 7, new QTableWidgetItem(
            QStringLiteral("%1 / %2").arg(item.scaleDone).arg(item.scaleTotal)));

        auto *badgeHolder = new QWidget(m_table);
        auto *badgeLayout = new QHBoxLayout(badgeHolder);
        badgeLayout->setContentsMargins(0, 0, 0, 0);
        auto *badge = new StatusBadge(badgeHolder);
        badge->setFixedWidth(72);
        badge->setStatus(item.status);
        badgeLayout->addWidget(badge, 0, Qt::AlignCenter);
        m_table->setCellWidget(viewRow, 8, badgeHolder);

        m_table->setRowHeight(viewRow, 36);
    }

    const bool empty = m_filtered.isEmpty();
    m_table->setVisible(!empty);
    m_empty->setVisible(empty);
    m_pager->setVisible(!empty);
}

QString PatientListPage::selectedCode() const
{
    const QList<QTableWidgetItem *> selected = m_table->selectedItems();
    if (selected.isEmpty())
        return QString();

    QTableWidgetItem *first = selected.first();
    QTableWidgetItem *codeCell = m_table->item(first->row(), 0);
    if (!codeCell)
        return QString();

    return codeCell->data(Qt::UserRole).toString();
}

void PatientListPage::openSelected()
{
    const QString code = selectedCode();
    if (!code.isEmpty())
        emit editRequested(code);
}
