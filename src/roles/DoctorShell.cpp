#include "scales/clinical/ClinicalModulePage.h"
#include "scales/neuropsych/common/NeuropsychScalePage.h"
#include <QUuid>
#include <QApplication>
#include <QTimer>
#include "DoctorShell.h"

#include "ResponseDialog.h"
#include "ScaleFormDialog.h"
#include "data/DbConnection.h"
#include "domain/domainmodels.h"

#include <QCalendarWidget>
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDateTime>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSqlQuery>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace {

QString statusState(const QString &sessionState)
{
    if (sessionState == QStringLiteral("draft")) {
        return QStringLiteral("draft");
    }
    if (sessionState == QStringLiteral("submitted")) {
        return QStringLiteral("done");
    }
    return QStringLiteral("empty");
}

QString statusText(const QString &sessionState)
{
    if (sessionState == QStringLiteral("draft")) {
        return QStringLiteral("草稿");
    }
    if (sessionState == QStringLiteral("submitted")) {
        return QStringLiteral("已提交");
    }
    if (sessionState == QStringLiteral("voided")) {
        return QStringLiteral("已作废");
    }
    return QStringLiteral("未开始");
}

QString hintText(const QString &hint)
{
    if (hint == QStringLiteral("family")) {
        return QStringLiteral("家属 / 知情者");
    }
    if (hint == QStringLiteral("clinician")) {
        return QStringLiteral("医生评定");
    }
    return QStringLiteral("患者本人（自评）");
}

QString respondentText(const QString &code)
{
    if (code == QStringLiteral("informant")) {
        return QStringLiteral("家属 / 知情者");
    }
    if (code == QStringLiteral("clinician")) {
        return QStringLiteral("医生评定");
    }
    return QStringLiteral("患者本人");
}

void setupTable(QTableWidget *table, const QStringList &headers)
{
    table->setColumnCount(headers.size());
    table->setHorizontalHeaderLabels(headers);
    table->verticalHeader()->setVisible(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);
    // 单元格内容（含 setCellWidget 的徽标、按钮）超出列宽时不要用省略号。
    table->setWordWrap(false);
    table->setTextElideMode(Qt::ElideNone);
}

// 含 cellWidget（徽标 / 按钮）的列必须给固定宽度：
// QHeaderView::ResizeToContents 只按 item 文本估算，看不到 cellWidget 的实际宽度，
// 用它会导致徽标和按钮文字被裁掉。
void fixWidth(QTableWidget *table, int column, int width)
{
    table->horizontalHeader()->setSectionResizeMode(column, QHeaderView::Fixed);
    table->setColumnWidth(column, width);
}

QWidget *makeActionCell(QWidget *parent, const QVector<QPushButton *> &buttons)
{
    auto *wrap = new QWidget(parent);
    auto *layout = new QHBoxLayout(wrap);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->setSpacing(6);
    for (QPushButton *button : buttons) {
        button->setProperty("compact", true);
        layout->addWidget(button);
    }
    layout->addStretch(1);
    return wrap;
}

// 日期控件统一口径：固定显示格式 + 足够宽的输入框 + 展开的日历弹窗。
// QDateEdit 默认弹窗很窄，7 列日期格放不下星期名，表头会被压成 "…"。
void setupDateEdit(QDateEdit *edit, const QDate &date)
{
    edit->setCalendarPopup(true);
    edit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    edit->setDate(date);
    edit->setMinimumWidth(132);
    if (QCalendarWidget *calendar = edit->calendarWidget()) {
        calendar->setMinimumSize(320, 260);
        calendar->setGridVisible(false);
        calendar->setFirstDayOfWeek(Qt::Monday);
        calendar->setHorizontalHeaderFormat(QCalendarWidget::ShortDayNames);
        calendar->setVerticalHeaderFormat(QCalendarWidget::NoVerticalHeader);
    }
}

} // namespace

DoctorShell::DoctorShell(RoleDb *db, const RoleDb::User &user, QWidget *parent)
    : QWidget(parent)
    , m_db(db)
    , m_user(user)
{
    setObjectName(QStringLiteral("contentArea"));

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    layout->addWidget(makeSideBar(QStringLiteral("医生工作站"), &m_nav, this));

    m_pages = new QStackedWidget(this);
    m_pages->setObjectName(QStringLiteral("contentArea"));
    layout->addWidget(m_pages, 1);

    m_nav->addItem(QStringLiteral("工作台"));
    m_pages->addWidget(buildWorkbenchPage());
    m_nav->addItem(QStringLiteral("患者管理"));
    m_pages->addWidget(buildPatientsPage());
    m_nav->addItem(QStringLiteral("随访管理"));
    m_pages->addWidget(buildVisitsPage());
    m_nav->addItem(QStringLiteral("待填任务"));
    m_pages->addWidget(buildTaskPage());
    m_nav->addItem(QStringLiteral("答卷查询"));
    m_pages->addWidget(buildQueryPage());
    m_nav->addItem(QStringLiteral("统计"));
    m_pages->addWidget(buildStatPage());
    if (m_db->isAdmin()) {
        m_nav->addItem("数据合并");
        m_pages->addWidget(buildMergePage());
        m_nav->addItem("备份与恢复");
        m_pages->addWidget(buildSettingsPage());
    }

    connect(m_nav, &QListWidget::currentRowChanged, m_pages, &QStackedWidget::setCurrentIndex);

    refresh();
    showPage(0);
}

void DoctorShell::showPage(int index)
{
    m_nav->setCurrentRow(index);
    m_pages->setCurrentIndex(index);
}

void DoctorShell::addModulePage(const QString &title, QWidget *page)
{
    if (!page) {
        return;
    }
    m_nav->addItem(title);
    m_pages->addWidget(page);
}

bool DoctorShell::confirmExitForms()
{
    for (auto *page : findChildren<ads::ClinicalModulePage *>())
        if (!page->confirmDiscard()) return false;
    for (auto *page : findChildren<ads::neuropsych::NeuropsychScalePage *>())
        if (!page->canChangeRecord()) return false;
    return true;
}

void DoctorShell::refresh()
{
    m_patients = m_db->patients();
    m_visits = m_db->visits();
    m_tasks = m_db ? m_db->fillCodes() : QVector<RoleDb::FillCode>();
    reloadWorkbench();
    reloadPatients();
    reloadVisits();
    reloadTasks();
    reloadQuery();
    reloadStats();

    reloadSettings();
}

// ---------------------------------------------------------------------------
// 工作台
// ---------------------------------------------------------------------------

QWidget *DoctorShell::buildWorkbenchPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("contentArea"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("工作台"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("%1 · %2（%3）· 今天 %4")
            .arg(m_user.hospitalName, m_user.displayName, m_user.account,
                 QDate::currentDate().toString(QStringLiteral("yyyy年M月d日"))),
        page);
    subtitle->setObjectName(QStringLiteral("muted"));
    layout->addWidget(subtitle);

    auto *stats = new QGridLayout();
    stats->setSpacing(12);
    const QVector<QPair<QString, QString>> statDefs = {
        {QStringLiteral("患者"), QStringLiteral("在档患者")},
        {QStringLiteral("随访"), QStringLiteral("随访记录")},
        {QStringLiteral("草稿"), QStringLiteral("草稿中量表")},
        {QStringLiteral("已提交"), QStringLiteral("已提交量表")},
    };
    QVector<QLabel **> statTargets = {&m_statPatients, &m_statVisits, &m_statDrafts,
                                      &m_statSubmitted};
    for (int i = 0; i < statDefs.size(); ++i) {
        auto *card = new QFrame(page);
        card->setObjectName(QStringLiteral("card"));
        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(16, 14, 16, 14);
        cardLayout->setSpacing(4);
        auto *value = new QLabel(QStringLiteral("0"), card);
        value->setObjectName(QStringLiteral("statValue"));
        auto *label = new QLabel(statDefs.at(i).second, card);
        label->setObjectName(QStringLiteral("muted"));
        cardLayout->addWidget(value);
        cardLayout->addWidget(label);
        *statTargets.at(i) = value;
        stats->addWidget(card, 0, i);
    }
    layout->addLayout(stats);

    auto *todoTitle = new QLabel(QStringLiteral("待办 · 未开始和草稿"), page);
    todoTitle->setObjectName(QStringLiteral("sectionTitle"));
    layout->addWidget(todoTitle);

    m_todoTable = new QTableWidget(page);
    m_todoTable->setObjectName(QStringLiteral("todoTable"));
    setupTable(m_todoTable, {QStringLiteral("患者"), QStringLiteral("随访"), QStringLiteral("量表"),
                             QStringLiteral("建议填写人"), QStringLiteral("状态"),
                             QStringLiteral("操作")});
    m_todoTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_todoTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_todoTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_todoTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    fixWidth(m_todoTable, 4, 96);    // 状态徽标
    fixWidth(m_todoTable, 5, 210);   // 操作按钮
    layout->addWidget(m_todoTable, 1);

    return page;
}

void DoctorShell::reloadWorkbench()
{
    if (!m_db || !m_todoTable) {
        return;
    }
    int drafts = 0;
    int submitted = 0;
    for (const RoleDb::FillCode &fc : m_tasks) {
        if (fc.sessionState == QStringLiteral("draft")) {
            ++drafts;
        } else if (fc.sessionState == QStringLiteral("submitted")) {
            ++submitted;
        }
    }
    m_statPatients->setText(QString::number(m_patients.size()));
    m_statVisits->setText(QString::number(m_visits.size()));
    m_statDrafts->setText(QString::number(drafts));
    m_statSubmitted->setText(QString::number(submitted));

    auto pending = m_tasks;
    pending.removeIf([](const auto &task) {
        return task.status != "active" || task.sessionState == "submitted" || task.sessionState == "voided";
    });
    m_todoTable->setRowCount(pending.size());
    for (int i = 0; i < pending.size(); ++i) {
        const RoleDb::FillCode &fc = pending.at(i);
        m_todoTable->setItem(i, 0, new QTableWidgetItem(
            QStringLiteral("%1 · %2").arg(fc.patientName, fc.patientInfo)));
        m_todoTable->setItem(i, 1, new QTableWidgetItem(fc.visitLabel));
        m_todoTable->setItem(i, 2, new QTableWidgetItem(fc.scaleTitle));
        m_todoTable->setItem(i, 3, new QTableWidgetItem(hintText(fc.respondentHint)));
        m_todoTable->setItem(i, 4, new QTableWidgetItem(statusText(fc.sessionState)));
        m_todoTable->setCellWidget(i, 4, makeBadge(statusText(fc.sessionState),
                                                   statusState(fc.sessionState), m_todoTable));

        m_todoTable->setCellWidget(i, 5, makeTaskActions(m_todoTable, fc, true));
        m_todoTable->setRowHeight(i, 44);
    }
}

// 按任务状态收口操作列：
//   已提交 → 「查看答卷」（只读）；
//   草稿   → 「继续录入」（载入已保存答案，不提供查看答卷）；
//   未开始 → 「录入」；
//   已失效 / 答卷查询页里的非已提交 → 禁用按钮并说明原因，避免误点提示"无答卷"。
QWidget *DoctorShell::makeTaskActions(QTableWidget *table, const RoleDb::FillCode &task,
                                      bool allowFill)
{
    QVector<QPushButton *> buttons;
    const bool submitted = task.sessionState == QStringLiteral("submitted");
    const bool draft = task.sessionState == QStringLiteral("draft");
    const bool unavailable = task.status != QStringLiteral("active")
                             || task.sessionState == QStringLiteral("voided");

    if (submitted) {
        auto *viewButton = new QPushButton(QStringLiteral("查看答卷"), table);
        connect(viewButton, &QPushButton::clicked, this, [this, task] { openResponse(task); });
        buttons.append(viewButton);
    } else if (allowFill && !unavailable) {
        auto *fillButton = new QPushButton(draft ? QStringLiteral("继续录入")
                                                 : QStringLiteral("录入"), table);
        connect(fillButton, &QPushButton::clicked, this, [this, task] { openScaleForm(task); });
        buttons.append(fillButton);
    } else {
        auto *disabled = new QPushButton(allowFill ? QStringLiteral("已失效")
                                                   : QStringLiteral("查看答卷"), table);
        disabled->setEnabled(false);
        disabled->setToolTip(allowFill ? QStringLiteral("任务已撤销或作废")
                                       : QStringLiteral("该任务尚未提交答卷，无法查看"));
        buttons.append(disabled);
    }
    return makeActionCell(table, buttons);
}

void DoctorShell::openResponse(const RoleDb::FillCode &task)
{
    if (task.sessionState != QStringLiteral("submitted")) {
        QMessageBox::information(
            this, QStringLiteral("尚无已提交答卷"),
            QStringLiteral("《%1》当前状态为「%2」，尚未正式提交，无法查看答卷。\n"
                           "请先在「待填任务」中完成录入并提交。")
                .arg(task.scaleTitle, statusText(task.sessionState)));
        return;
    }
    ResponseDialog dialog(m_db, task, this);
    dialog.exec();
}

void DoctorShell::openScaleForm(const RoleDb::FillCode &task)
{
    ScaleFormDialog dialog(m_db, task, m_user.account, this);
    dialog.resize(1080, 740);
    dialog.exec();
    refresh();
}

// ---------------------------------------------------------------------------
// 患者管理
// ---------------------------------------------------------------------------

QWidget *DoctorShell::buildPatientsPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("contentArea"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("患者管理"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("新增档案前，请核对姓名、出生日期和证件信息。双击列表行可查看基本资料。"), page);
    subtitle->setObjectName(QStringLiteral("muted"));
    layout->addWidget(subtitle);

    auto *formCard = new QFrame(page);
    formCard->setObjectName(QStringLiteral("card"));
    auto *formLayout = new QVBoxLayout(formCard);
    formLayout->setContentsMargins(16, 14, 16, 14);
    formLayout->setSpacing(10);

    auto *formRow = new QGridLayout();
    formRow->setSpacing(10);
    m_patientNameEdit = new QLineEdit(formCard);
    m_patientNameEdit->setPlaceholderText(QStringLiteral("姓名"));
    m_patientGenderBox = new QComboBox(formCard);
    m_patientGenderBox->addItem(QStringLiteral("男"));
    m_patientGenderBox->addItem(QStringLiteral("女"));
    m_patientBirthEdit = new QDateEdit(formCard);
    setupDateEdit(m_patientBirthEdit, QDate(1955, 6, 1));
    m_patientIdCardEdit = new QLineEdit(formCard);
    m_patientIdCardEdit->setPlaceholderText(QStringLiteral("18 位身份证号"));
    m_patientIdCardEdit->setMaxLength(18);
    m_patientPhoneEdit = new QLineEdit(formCard);
    m_patientPhoneEdit->setPlaceholderText(QStringLiteral("联系电话"));
    auto *addButton = new QPushButton(QStringLiteral("新增患者"), formCard);
    addButton->setObjectName(QStringLiteral("primary"));
    connect(addButton, &QPushButton::clicked, this, &DoctorShell::createPatient);

    formRow->addWidget(new QLabel("姓名"), 0, 0);
    formRow->addWidget(m_patientNameEdit, 0, 1);
    formRow->addWidget(new QLabel("性别"), 0, 2);
    formRow->addWidget(m_patientGenderBox, 0, 3);
    formRow->addWidget(new QLabel("出生日期"), 0, 4);
    formRow->addWidget(m_patientBirthEdit, 0, 5);
    formRow->addWidget(new QLabel("身份证"), 1, 0);
    formRow->addWidget(m_patientIdCardEdit, 1, 1, 1, 2);
    formRow->addWidget(new QLabel("电话"), 1, 3);
    formRow->addWidget(m_patientPhoneEdit, 1, 4);
    formRow->addWidget(addButton, 1, 5);
    formLayout->addLayout(formRow);

    m_patientResult = new QLabel(formCard);
    m_patientResult->setObjectName(QStringLiteral("muted"));
    m_patientResult->setWordWrap(true);
    formLayout->addWidget(m_patientResult);
    layout->addWidget(formCard);

    m_patientTable = new QTableWidget(page);
    connect(m_patientTable, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        QStringList lines;
        for (int col = 0; col < 7; ++col)
            if (auto *item = m_patientTable->item(row, col))
                lines << m_patientTable->horizontalHeaderItem(col)->text() + "  " + item->text();
        QMessageBox::information(this, "患者基本资料", lines.join('\n'));
    });
    setupTable(m_patientTable, {QStringLiteral("姓名"), QStringLiteral("性别"),
                                QStringLiteral("出生日期"), QStringLiteral("身份证号"),
                                QStringLiteral("院内编号"), QStringLiteral("联系电话"),
                                QStringLiteral("最近随访"), QStringLiteral("状态")});
    m_patientTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_patientTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_patientTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_patientTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_patientTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_patientTable->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    m_patientTable->horizontalHeader()->setSectionResizeMode(6, QHeaderView::ResizeToContents);
    fixWidth(m_patientTable, 7, 96);   // 状态徽标
    layout->addWidget(m_patientTable, 1);

    return page;
}

void DoctorShell::reloadPatients()
{
    if (!m_db || !m_patientTable) {
        return;
    }
    const auto &patients = m_patients;
    m_patientTable->setRowCount(patients.size());
    for (int i = 0; i < patients.size(); ++i) {
        const ads::PatientRecord &patient = patients.at(i);
        m_patientTable->setItem(i, 0, new QTableWidgetItem(patient.name));
        m_patientTable->setItem(i, 1, new QTableWidgetItem(patient.gender));
        m_patientTable->setItem(i, 2, new QTableWidgetItem(
            patient.birth.isValid() ? patient.birth.toString(QStringLiteral("yyyy-MM-dd"))
                                    : QStringLiteral("—")));
        m_patientTable->setItem(i, 3, new QTableWidgetItem(
            patient.idCard.isEmpty() ? QStringLiteral("—") : "**************" + patient.idCard.right(4)));
        m_patientTable->setItem(i, 4, new QTableWidgetItem(patient.localCode));
        m_patientTable->setItem(i, 5, new QTableWidgetItem(patient.phone.isEmpty() ? "—" : "*******" + patient.phone.right(4)));
        m_patientTable->setItem(i, 6, new QTableWidgetItem(
            patient.lastVisit.isValid() ? patient.lastVisit.toString(QStringLiteral("yyyy-MM-dd"))
                                        : QStringLiteral("—")));
        m_patientTable->setItem(i, 7, new QTableWidgetItem(patient.status));
        m_patientTable->setCellWidget(i, 7, makeBadge(
            patient.status.isEmpty() ? QStringLiteral("在访") : patient.status,
            patient.status == QStringLiteral("已归档") ? QStringLiteral("empty")
                                                       : QStringLiteral("done"),
            m_patientTable));
        m_patientTable->setRowHeight(i, 44);
    }
}

void DoctorShell::createPatient()
{
    if (!m_db) {
        return;
    }
    const QString name = m_patientNameEdit->text().trimmed();
    const QString idCard = m_patientIdCardEdit->text().trimmed().toUpper();
    if (name.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("无法新增"), QStringLiteral("患者姓名不能为空。"));
        return;
    }
    QString idErr;
    if (!idCard.isEmpty() && !RoleDb::isValidIdCard(idCard, &idErr)) {
        QMessageBox::warning(this, QStringLiteral("身份证号有误"), idErr);
        return;
    }

    ads::PatientRecord record;
    record.hospitalId = m_user.hospitalCode;
    record.name = name;
    record.gender = m_patientGenderBox->currentText();
    record.birth = m_patientBirthEdit->date();
    record.idCard = idCard;
    record.phone = m_patientPhoneEdit->text().trimmed();

    QString err;
    if (!m_db->addPatient(record, &err)) {
        QMessageBox::warning(this, QStringLiteral("新增失败"), err);
        return;
    }
    m_db->writeAudit(QStringLiteral("doctor"), m_user.account, m_user.hospitalCode,
                     QStringLiteral("create_patient"), QStringLiteral("patient"), name,
                     QStringLiteral("新增患者 %1").arg(name));
    m_patientResult->setText(QStringLiteral("已新增患者 %1。%2")
                                 .arg(name,
                                      idCard.isEmpty()
                                          ? QStringLiteral("未填身份证号，患者暂时无法自助填表。")
                                          : QStringLiteral("患者可凭身份证号自助填表。")));
    m_patientNameEdit->clear();
    m_patientIdCardEdit->clear();
    m_patientPhoneEdit->clear();
    refresh();
}

// ---------------------------------------------------------------------------
// 随访管理
// ---------------------------------------------------------------------------

QWidget *DoctorShell::buildVisitsPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("contentArea"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("随访管理"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("先选择患者，再登记本次随访的日期与类型。"), page);
    subtitle->setObjectName(QStringLiteral("muted"));
    layout->addWidget(subtitle);

    auto *formCard = new QFrame(page);
    formCard->setObjectName(QStringLiteral("card"));
    auto *formLayout = new QVBoxLayout(formCard);
    formLayout->setContentsMargins(16, 14, 16, 14);
    formLayout->setSpacing(10);

    auto *formRow = new QHBoxLayout();
    formRow->setSpacing(10);
    m_visitPatientBox = new QComboBox(formCard);
    m_visitDateEdit = new QDateEdit(formCard);
    setupDateEdit(m_visitDateEdit, QDate::currentDate());
    m_visitTypeBox = new QComboBox(formCard);
    m_visitTypeBox->addItem(QStringLiteral("基线"), 1);
    m_visitTypeBox->addItem(QStringLiteral("随访"), 2);
    auto *addButton = new QPushButton(QStringLiteral("新增随访"), formCard);
    addButton->setObjectName(QStringLiteral("primary"));
    connect(addButton, &QPushButton::clicked, this, &DoctorShell::createVisit);

    formRow->addWidget(new QLabel(QStringLiteral("患者"), formCard));
    formRow->addWidget(m_visitPatientBox, 2);
    formRow->addWidget(new QLabel(QStringLiteral("随访日期"), formCard));
    formRow->addWidget(m_visitDateEdit);
    formRow->addWidget(new QLabel(QStringLiteral("类型"), formCard));
    formRow->addWidget(m_visitTypeBox);
    formRow->addWidget(addButton);
    formRow->addStretch(1);
    formLayout->addLayout(formRow);

    m_visitResult = new QLabel(formCard);
    m_visitResult->setObjectName(QStringLiteral("muted"));
    m_visitResult->setWordWrap(true);
    formLayout->addWidget(m_visitResult);
    layout->addWidget(formCard);

    m_visitTable = new QTableWidget(page);
    setupTable(m_visitTable, {QStringLiteral("患者"), QStringLiteral("次序"), QStringLiteral("类型"),
                              QStringLiteral("随访日期"), QStringLiteral("研究者"),
                              QStringLiteral("状态")});
    m_visitTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_visitTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_visitTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_visitTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_visitTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    fixWidth(m_visitTable, 5, 96);   // 状态徽标
    layout->addWidget(m_visitTable, 1);

    return page;
}

void DoctorShell::reloadVisits()
{
    if (!m_db || !m_visitTable) {
        return;
    }
    const auto &patients = m_patients;
    if (m_visitPatientBox->count() != patients.size()) {
        m_visitPatientBox->clear();
        for (const ads::PatientRecord &patient : patients) {
            m_visitPatientBox->addItem(
                QStringLiteral("%1（%2）").arg(patient.name, patient.localCode), patient.uuid);
        }
    }

    const auto &visits = m_visits;
    m_visitTable->setRowCount(visits.size());
    for (int i = 0; i < visits.size(); ++i) {
        const RoleDb::VisitRow &visit = visits.at(i);
        m_visitTable->setItem(i, 0, new QTableWidgetItem(visit.patientName));
        m_visitTable->setItem(i, 1, new QTableWidgetItem(
            visit.seq <= 1 ? QStringLiteral("第 1 次（基线）")
                           : QStringLiteral("第 %1 次").arg(visit.seq)));
        m_visitTable->setItem(i, 2, new QTableWidgetItem(visit.type));
        m_visitTable->setItem(i, 3, new QTableWidgetItem(visit.date));
        m_visitTable->setItem(i, 4, new QTableWidgetItem(visit.researcher));
        m_visitTable->setItem(i, 5, new QTableWidgetItem(visit.status));
        m_visitTable->setCellWidget(i, 5, makeBadge(
            visit.status, visit.status == QStringLiteral("已完成") ? QStringLiteral("done")
                                                                   : QStringLiteral("draft"),
            m_visitTable));
        m_visitTable->setRowHeight(i, 44);
    }
}

void DoctorShell::createVisit()
{
    if (!m_db) {
        return;
    }
    const QString patientUuid = m_visitPatientBox->currentData().toString();
    if (patientUuid.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("无法新增"), QStringLiteral("请先选择患者。"));
        return;
    }
    QString err;
    if (!m_db->addVisit(patientUuid, m_visitDateEdit->date(),
                        m_visitTypeBox->currentData().toInt(), m_user.displayName, &err)) {
        QMessageBox::warning(this, QStringLiteral("新增失败"), err);
        return;
    }
    m_db->writeAudit(QStringLiteral("doctor"), m_user.account, m_user.hospitalCode,
                     QStringLiteral("create_visit"), QStringLiteral("visit"), patientUuid,
                     QStringLiteral("为 %1 新增随访").arg(m_visitPatientBox->currentText()));
    m_visitResult->setText(QStringLiteral("已为 %1 新增随访。")
                               .arg(m_visitPatientBox->currentText()));
    refresh();
}

// ---------------------------------------------------------------------------
// 待填任务
// ---------------------------------------------------------------------------

QWidget *DoctorShell::buildTaskPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("contentArea"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("待填任务"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("为患者某次随访分配待填量表。患者凭身份证号进入后，在「待填写量表」里就能看到。"
                       "默认关联最近一次随访。医生评定任务仅在工作站显示。"),
        page);
    subtitle->setObjectName(QStringLiteral("muted"));
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    auto *formCard = new QFrame(page);
    formCard->setObjectName(QStringLiteral("card"));
    auto *formLayout = new QVBoxLayout(formCard);
    formLayout->setContentsMargins(16, 14, 16, 14);
    formLayout->setSpacing(10);

    auto *formRow = new QHBoxLayout();
    formRow->setSpacing(10);
    m_taskPatientBox = new QComboBox(formCard);
    m_taskScaleBox = new QComboBox(formCard);
    m_taskHintBox = new QComboBox(formCard);
    m_taskHintBox->addItem(QStringLiteral("患者本人（自评）"), QStringLiteral("self"));
    m_taskHintBox->addItem(QStringLiteral("家属 / 知情者"), QStringLiteral("family"));
    m_taskHintBox->addItem(QStringLiteral("医生评定"), QStringLiteral("clinician"));
    connect(m_taskScaleBox, &QComboBox::currentIndexChanged, this, [this] {
        const auto code = m_taskScaleBox->currentData().toString();
        m_taskHintBox->setCurrentIndex(code == "mmse" ? 2 : (code == "faq" || code == "npi") ? 1 : 0);
        m_taskHintBox->setEnabled(code != "mmse");
    });
    m_taskPatientBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_taskScaleBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    auto *createButton = new QPushButton(QStringLiteral("分配任务"), formCard);
    createButton->setObjectName(QStringLiteral("primary"));
    connect(createButton, &QPushButton::clicked, this, &DoctorShell::createTask);

    formRow->addWidget(new QLabel(QStringLiteral("患者"), formCard));
    formRow->addWidget(m_taskPatientBox, 2);
    formRow->addWidget(new QLabel(QStringLiteral("量表"), formCard));
    formRow->addWidget(m_taskScaleBox, 2);
    formRow->addWidget(new QLabel(QStringLiteral("建议填写人"), formCard));
    formRow->addWidget(m_taskHintBox, 1);
    formRow->addWidget(createButton);
    formLayout->addLayout(formRow);

    m_taskVisit = new QLabel(formCard);
    formLayout->addWidget(m_taskVisit);
    connect(m_taskPatientBox, &QComboBox::currentIndexChanged, this, &DoctorShell::updateTaskVisit);
    m_taskResult = new QLabel(formCard);
    m_taskResult->setObjectName(QStringLiteral("muted"));
    m_taskResult->setWordWrap(true);
    formLayout->addWidget(m_taskResult);
    layout->addWidget(formCard);

    m_taskTable = new QTableWidget(page);
    setupTable(m_taskTable, {QStringLiteral("患者"), QStringLiteral("随访"), QStringLiteral("量表"),
                             QStringLiteral("建议填写人"), QStringLiteral("状态"),
                             QStringLiteral("任务编号"), QStringLiteral("操作")});
    m_taskTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_taskTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_taskTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_taskTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    fixWidth(m_taskTable, 4, 96);    // 状态徽标
    m_taskTable->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    fixWidth(m_taskTable, 6, 210);   // 操作按钮
    layout->addWidget(m_taskTable, 1);

    return page;
}

void DoctorShell::updateTaskVisit()
{
    m_taskVisitUuid = m_db->latestVisitUuid(m_taskPatientBox->currentData().toString());
    for (const auto &visit : m_visits) {
        if (visit.uuid != m_taskVisitUuid) continue;
        m_taskVisit->setText(QString("将关联  %1  ·  %2  ·  第 %3 次访视")
                                 .arg(visit.date, visit.type).arg(visit.seq));
        return;
    }
    m_taskVisitUuid.clear();
    m_taskVisit->setText("暂无可关联随访，请先登记随访。");
}

void DoctorShell::reloadTasks()
{
    if (!m_db || !m_taskTable) {
        return;
    }

    const auto &patients = m_patients;
    if (m_taskPatientBox->count() != patients.size()) {
        m_taskPatientBox->clear();
        for (const ads::PatientRecord &patient : patients) {
            m_taskPatientBox->addItem(
                QStringLiteral("%1（%2）").arg(patient.name, patient.localCode), patient.uuid);
        }
    }
    updateTaskVisit();
    if (m_taskScaleBox->count() == 0) {
        const QStringList preferred = {QStringLiteral("faq"), QStringLiteral("psqi"),
                                       QStringLiteral("ess"), QStringLiteral("npi"),
                                       QStringLiteral("mmse")};
        for (const QString &code : preferred) {
            m_taskScaleBox->addItem(QStringLiteral("%1（%2）").arg(m_db->scaleTitle(code), code),
                                    code);
        }
    }

    m_taskTable->setRowCount(m_tasks.size());
    for (int i = 0; i < m_tasks.size(); ++i) {
        const RoleDb::FillCode &fc = m_tasks.at(i);
        m_taskTable->setItem(i, 0, new QTableWidgetItem(fc.patientName));
        m_taskTable->setItem(i, 1, new QTableWidgetItem(fc.visitLabel));
        m_taskTable->setItem(i, 2, new QTableWidgetItem(fc.scaleTitle));
        m_taskTable->setItem(i, 3, new QTableWidgetItem(hintText(fc.respondentHint)));
        m_taskTable->setItem(i, 4, new QTableWidgetItem(statusText(fc.sessionState)));
        m_taskTable->setCellWidget(i, 4, makeBadge(statusText(fc.sessionState),
                                                   statusState(fc.sessionState), m_taskTable));
        m_taskTable->setItem(i, 5, new QTableWidgetItem(fc.code));

        m_taskTable->setCellWidget(i, 6, makeTaskActions(m_taskTable, fc, true));
        m_taskTable->setRowHeight(i, 44);
    }
}

void DoctorShell::createTask()
{
    if (!m_db) {
        return;
    }
    const QString patientUuid = m_taskPatientBox->currentData().toString();
    const QString scaleCode = m_taskScaleBox->currentData().toString();
    const QString hint = m_taskHintBox->currentData().toString();
    const QString visitUuid = m_db->latestVisitUuid(patientUuid);
    if (visitUuid != m_taskVisitUuid) {
        refresh();
        m_taskResult->setText("最近随访已变化，请核对后重新分配。");
        return;
    }
    if (patientUuid.isEmpty() || visitUuid.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("无法分配"),
                             QStringLiteral("该患者还没有随访记录，请先在随访管理中创建本次随访。"));
        return;
    }

    QString code;
    QString err;
    const auto patient = m_db->patientInfo(patientUuid);
    // 先给出可撤回的界面反馈，持久化失败不修改正式计数。
    const int pending = m_taskTable->rowCount();
    m_taskTable->insertRow(pending);
    m_taskTable->setItem(pending, 0, new QTableWidgetItem(patient.name));
    m_taskTable->setItem(pending, 2, new QTableWidgetItem(m_db->scaleTitle(scaleCode)));
    m_taskTable->setItem(pending, 4, new QTableWidgetItem("正在分配…"));
    m_taskTable->scrollToItem(m_taskTable->item(pending, 0));
    m_taskTable->viewport()->repaint();
    if (!m_db->createFillCode(patient.hospitalCode, patientUuid, visitUuid, scaleCode, hint,
                              m_user.account, &code, &err)) {
        m_taskTable->removeRow(pending);
        m_taskResult->setText("任务未分配，请检查后重试。");
        QMessageBox::warning(this, QStringLiteral("分配失败"), err);
        return;
    }
    m_db->writeAudit(QStringLiteral("doctor"), m_user.account, patient.hospitalCode,
                     QStringLiteral("create_task"), QStringLiteral("fill_code"), code,
                     QStringLiteral("患者 %1，量表 %2，建议填写人 %3")
                         .arg(m_taskPatientBox->currentText(), scaleCode, hintText(hint)));
    m_taskResult->setText(QStringLiteral("已分配任务 %1：%2 的《%3》。")
                              .arg(code, m_taskPatientBox->currentText(),
                                   m_db->scaleTitle(scaleCode)));
    refresh();
}

// ---------------------------------------------------------------------------
// 答卷查询
// ---------------------------------------------------------------------------

QWidget *DoctorShell::buildQueryPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("contentArea"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("答卷查询"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    auto *filterRow = new QHBoxLayout();
    filterRow->setSpacing(10);
    m_queryPatientBox = new QComboBox(page);
    m_queryPatientBox->addItem(QStringLiteral("全部患者"), QString());
    m_queryStateBox = new QComboBox(page);
    m_queryStateBox->addItem(QStringLiteral("全部状态"), QString());
    m_queryStateBox->addItem(QStringLiteral("未开始"), QStringLiteral("none"));
    m_queryStateBox->addItem(QStringLiteral("草稿"), QStringLiteral("draft"));
    m_queryStateBox->addItem(QStringLiteral("已提交"), QStringLiteral("submitted"));
    connect(m_queryPatientBox, &QComboBox::currentIndexChanged, this, &DoctorShell::reloadQuery);
    connect(m_queryStateBox, &QComboBox::currentIndexChanged, this, &DoctorShell::reloadQuery);

    filterRow->addWidget(new QLabel(QStringLiteral("患者"), page));
    filterRow->addWidget(m_queryPatientBox, 2);
    filterRow->addWidget(new QLabel(QStringLiteral("状态"), page));
    filterRow->addWidget(m_queryStateBox, 1);
    filterRow->addStretch(1);
    layout->addLayout(filterRow);

    m_queryTable = new QTableWidget(page);
    setupTable(m_queryTable, {QStringLiteral("患者"), QStringLiteral("随访"), QStringLiteral("量表"),
                              QStringLiteral("建议填写人"), QStringLiteral("状态"),
                              QStringLiteral("操作")});
    m_queryTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_queryTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_queryTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_queryTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    fixWidth(m_queryTable, 4, 96);    // 状态徽标
    fixWidth(m_queryTable, 5, 120);   // 操作按钮
    layout->addWidget(m_queryTable, 1);

    return page;
}

void DoctorShell::reloadQuery()
{
    if (!m_db || !m_queryTable) {
        return;
    }
    const auto &patients = m_patients;
    if (m_queryPatientBox->count() != patients.size() + 1) {
        m_queryPatientBox->blockSignals(true);
        m_queryPatientBox->clear();
        m_queryPatientBox->addItem(QStringLiteral("全部患者"), QString());
        for (const ads::PatientRecord &patient : patients) {
            m_queryPatientBox->addItem(patient.name, patient.uuid);
        }
        m_queryPatientBox->blockSignals(false);
    }

    const QString patientUuid = m_queryPatientBox->currentData().toString();
    const QString state = m_queryStateBox->currentData().toString();

    QVector<RoleDb::FillCode> rows;
    for (const RoleDb::FillCode &fc : m_tasks) {
        if (!patientUuid.isEmpty() && fc.patientUuid != patientUuid) {
            continue;
        }
        if (state == QStringLiteral("none") && !fc.sessionState.isEmpty()) {
            continue;
        }
        if (!state.isEmpty() && state != QStringLiteral("none") && fc.sessionState != state) {
            continue;
        }
        rows.append(fc);
    }

    m_queryTable->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i) {
        const RoleDb::FillCode &fc = rows.at(i);
        m_queryTable->setItem(i, 0, new QTableWidgetItem(fc.patientName));
        m_queryTable->setItem(i, 1, new QTableWidgetItem(fc.visitLabel));
        m_queryTable->setItem(i, 2, new QTableWidgetItem(fc.scaleTitle));
        m_queryTable->setItem(i, 3, new QTableWidgetItem(hintText(fc.respondentHint)));
        m_queryTable->setItem(i, 4, new QTableWidgetItem(statusText(fc.sessionState)));
        m_queryTable->setCellWidget(i, 4, makeBadge(statusText(fc.sessionState),
                                                    statusState(fc.sessionState), m_queryTable));
        m_queryTable->setCellWidget(i, 5, makeTaskActions(m_queryTable, fc, false));
        m_queryTable->setRowHeight(i, 44);
    }
}

// ---------------------------------------------------------------------------
// 统计
// ---------------------------------------------------------------------------

QWidget *DoctorShell::buildStatPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("contentArea"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("统计"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("按量表统计任务完成情况；按答案提供者统计已记录答案提供者的答卷数"
                       "，含已保存草稿。"),
        page);
    subtitle->setObjectName(QStringLiteral("muted"));
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    auto *scaleTitle = new QLabel(QStringLiteral("按量表"), page);
    scaleTitle->setObjectName(QStringLiteral("sectionTitle"));
    layout->addWidget(scaleTitle);

    m_statScaleTable = new QTableWidget(page);
    setupTable(m_statScaleTable, {QStringLiteral("量表"), QStringLiteral("任务数"),
                                  QStringLiteral("未开始"), QStringLiteral("草稿"),
                                  QStringLiteral("已提交")});
    m_statScaleTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (int i = 1; i < 5; ++i) {
        m_statScaleTable->horizontalHeader()->setSectionResizeMode(i, QHeaderView::ResizeToContents);
    }
    layout->addWidget(m_statScaleTable, 3);

    auto *respondentTitle = new QLabel(QStringLiteral("按答案提供者"), page);
    respondentTitle->setObjectName(QStringLiteral("sectionTitle"));
    layout->addWidget(respondentTitle);

    m_statRespondentTable = new QTableWidget(page);
    setupTable(m_statRespondentTable, {QStringLiteral("答案提供者"), QStringLiteral("答卷数")});
    m_statRespondentTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_statRespondentTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    layout->addWidget(m_statRespondentTable, 2);

    return page;
}

void DoctorShell::reloadStats()
{
    if (!m_db || !m_statScaleTable) {
        return;
    }
    struct ScaleStat {
        QString title;
        int total = 0;
        int none = 0;
        int draft = 0;
        int submitted = 0;
    };
    QHash<QString, ScaleStat> stats;
    QStringList order;
    for (const RoleDb::FillCode &fc : m_tasks) {
        if (!stats.contains(fc.scaleCode)) {
            stats.insert(fc.scaleCode, ScaleStat{fc.scaleTitle});
            order.append(fc.scaleCode);
        }
        ScaleStat &stat = stats[fc.scaleCode];
        ++stat.total;
        if (fc.sessionState == QStringLiteral("draft")) {
            ++stat.draft;
        } else if (fc.sessionState == QStringLiteral("submitted")) {
            ++stat.submitted;
        } else {
            ++stat.none;
        }
    }

    m_statScaleTable->setRowCount(order.size());
    for (int i = 0; i < order.size(); ++i) {
        const ScaleStat &stat = stats.value(order.at(i));
        m_statScaleTable->setItem(i, 0, new QTableWidgetItem(stat.title));
        m_statScaleTable->setItem(i, 1, new QTableWidgetItem(QString::number(stat.total)));
        m_statScaleTable->setItem(i, 2, new QTableWidgetItem(QString::number(stat.none)));
        m_statScaleTable->setItem(i, 3, new QTableWidgetItem(QString::number(stat.draft)));
        m_statScaleTable->setItem(i, 4, new QTableWidgetItem(QString::number(stat.submitted)));
        m_statScaleTable->setRowHeight(i, 40);
    }

    const QVector<QPair<QString, int>> respondent = m_db->respondentStats();
    m_statRespondentTable->setRowCount(respondent.size());
    for (int i = 0; i < respondent.size(); ++i) {
        m_statRespondentTable->setItem(i, 0,
                                       new QTableWidgetItem(respondentText(respondent.at(i).first)));
        m_statRespondentTable->setItem(i, 1,
                                       new QTableWidgetItem(QString::number(respondent.at(i).second)));
        m_statRespondentTable->setRowHeight(i, 40);
    }
}

// ---------------------------------------------------------------------------
// 医院管理
// ---------------------------------------------------------------------------

QWidget *DoctorShell::buildMergePage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("contentArea"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("多医院数据合并"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("合并外院记录时，新增本地没有的记录，已有记录先比对版本，"
                       "内容不同则列入冲突清单，不自动覆盖。"),
        page);
    subtitle->setObjectName(QStringLiteral("muted"));
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    auto *buttonRow = new QHBoxLayout();
    buttonRow->setSpacing(10);
    auto *pickButton = new QPushButton(QStringLiteral("选择外院库文件…"), page);
    connect(pickButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, QStringLiteral("选择外院库"), QString(),
            QStringLiteral("SQLite 数据库 (*.db *.sqlite);;所有文件 (*)"));
        if (path.isEmpty()) {
            return;
        }
        m_externalDbPath = path;
        m_mergeStatus->setText(QStringLiteral("已选择外院库：%1").arg(path));
    });
    auto *sampleButton = new QPushButton(QStringLiteral("生成演练用外院库"), page);
    connect(sampleButton, &QPushButton::clicked, this, [this] {
        if (!m_db) {
            return;
        }
        QString err;
        const QString samplePath = m_db->databasePath() + ".demo-" + QUuid::createUuid().toString(QUuid::Id128) + ".sqlite";
        if (!m_db->createExternalSample(samplePath, &err)) {
            QMessageBox::warning(this, QStringLiteral("生成失败"), err);
            return;
        }
        m_externalDbPath = samplePath;
        m_mergeStatus->setText(QStringLiteral("已生成演练用外院库 %1。若本地已载入示例患者甲，可演练冲突处理。")
                                   .arg(m_externalDbPath));
    });
    auto *mergeButton = new QPushButton(QStringLiteral("执行合并"), page);
    mergeButton->setObjectName(QStringLiteral("primary"));
    connect(mergeButton, &QPushButton::clicked, this, &DoctorShell::runMerge);
    buttonRow->addWidget(pickButton);
    buttonRow->addWidget(sampleButton);
    buttonRow->addWidget(mergeButton);
    buttonRow->addStretch(1);
    layout->addLayout(buttonRow);

    m_mergeStatus = new QLabel(QStringLiteral("尚未执行合并。"), page);
    m_mergeStatus->setObjectName(QStringLiteral("muted"));
    m_mergeStatus->setWordWrap(true);
    layout->addWidget(m_mergeStatus);

    m_mergeReport = new QPlainTextEdit(page);
    m_mergeReport->setObjectName(QStringLiteral("sqlPreview"));
    m_mergeReport->setReadOnly(true);
    layout->addWidget(m_mergeReport, 1);

    return page;
}

void DoctorShell::runMerge()
{
    if (!m_db) {
        return;
    }
    if (m_externalDbPath.isEmpty() || !QFileInfo::exists(m_externalDbPath)) {
        QMessageBox::warning(this, QStringLiteral("无法合并"),
                             QStringLiteral("请先选择外院库文件，或点「生成演练用外院库」。"));
        return;
    }
    QString err;
    QString report;
    if (!m_db->mergeFrom(m_externalDbPath, &report, &err)) {
        QMessageBox::warning(this, QStringLiteral("合并失败"), err);
        return;
    }
    m_mergeReport->setPlainText(report);
    m_mergeStatus->setText(QStringLiteral("合并完成，已写入审计日志。冲突项需要人工裁定后处理。"));
    refresh();
}

// ---------------------------------------------------------------------------
// 系统设置
// ---------------------------------------------------------------------------

QWidget *DoctorShell::buildSettingsPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("contentArea"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("系统设置"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("备份包含所有医院的档案、账号和答卷。请将文件保存在受保护的位置。"), page);
    subtitle->setObjectName(QStringLiteral("muted"));
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    auto *card = new QFrame(page);
    card->setObjectName(QStringLiteral("card"));
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(16, 14, 16, 14);
    cardLayout->setSpacing(10);

    auto *infoTitle = new QLabel(QStringLiteral("数据库"), card);
    infoTitle->setObjectName(QStringLiteral("sectionTitle"));
    cardLayout->addWidget(infoTitle);

    m_settingsInfo = new QLabel(card);
    m_settingsInfo->setObjectName(QStringLiteral("muted"));
    m_settingsInfo->setWordWrap(true);
    m_settingsInfo->setTextInteractionFlags(Qt::TextSelectableByMouse);
    cardLayout->addWidget(m_settingsInfo);

    auto *buttonRow = new QHBoxLayout();
    buttonRow->setSpacing(10);
    auto *backupButton = new QPushButton(QStringLiteral("备份数据库"), card);
    backupButton->setObjectName(QStringLiteral("primary"));
    connect(backupButton, &QPushButton::clicked, this, &DoctorShell::backupDatabase);
    buttonRow->addWidget(backupButton);
    auto *restore = new QPushButton("从备份恢复…", card);
    buttonRow->addWidget(restore);
    connect(restore, &QPushButton::clicked, this, [this] {
        const auto file = QFileDialog::getOpenFileName(this, "选择完整备份", {}, "数据库 (*.sqlite *.db);;所有文件 (*)");
        if (file.isEmpty()) return;
        if (QMessageBox::warning(this, "恢复全部医院数据",
            "将用以下备份替换当前全部数据（包括账号）。恢复前会自动备份当前库。\n" + file +
            "\n恢复成功后程序将退出。请先保存其他页面的工作。确定继续吗？",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
        if (!confirmExitForms()) return;
        QString err, copy;
        if (!m_db->restoreDatabase(file, &copy, &err)) {
            QMessageBox::warning(this, "未恢复", err + (copy.isEmpty() ? "" : "\n已保留原库快照：" + copy));
            return;
        }
        QMessageBox::information(this, "已恢复，请重新启动", "原库快照已保存至\n" + copy);
        QApplication::exit(0);
    });
    buttonRow->addStretch(1);
    cardLayout->addLayout(buttonRow);

    m_backupResult = new QLabel(card);
    m_backupResult->setObjectName(QStringLiteral("muted"));
    m_backupResult->setWordWrap(true);
    cardLayout->addWidget(m_backupResult);

    layout->addWidget(card);

    layout->addStretch();
    return page;
}

void DoctorShell::reloadSettings()
{
    if (!m_db || !m_settingsInfo) {
        return;
    }

    const QString path = m_db->databasePath();
    QString sizeText = QStringLiteral("—");
    const QFileInfo info(path);
    if (info.exists()) {
        sizeText = QStringLiteral("%1 KB").arg((info.size() + 1023) / 1024);
    }

    QStringList lines;
    lines << QStringLiteral("库文件：%1（%2）").arg(path, sizeText);
    lines << QStringLiteral("当前登录：%1 · %2（%3）")
                 .arg(m_user.hospitalName, m_user.displayName, m_user.account);
    m_settingsInfo->setText(lines.join('\n'));
}

void DoctorShell::backupDatabase()
{
    if (!m_db) {
        return;
    }
    const QString target = QFileDialog::getSaveFileName(this, "保存新备份",
        "ADScale-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".sqlite",
        "数据库 (*.sqlite)");
    if (target.isEmpty()) return;
    QString err;
    if (!m_db->backupDatabase(target, &err)) {
        QMessageBox::warning(this, QStringLiteral("备份失败"), err);
        return;
    }
    m_db->writeAudit(QStringLiteral("admin"), m_user.account, m_user.hospitalCode,
                     QStringLiteral("backup"), QStringLiteral("database"), target,
                     QStringLiteral("手动备份数据库"));
    m_backupResult->setText(QStringLiteral("已备份到：%1").arg(target));
}
