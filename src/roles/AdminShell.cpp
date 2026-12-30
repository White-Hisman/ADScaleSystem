#include "AdminShell.h"

#include "roles/DemoSeedData.h"

#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace {

void setupTable(QTableWidget *table, const QStringList &headers)
{
    table->setColumnCount(headers.size());
    table->setHorizontalHeaderLabels(headers);
    table->verticalHeader()->setVisible(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);
    table->setWordWrap(false);
    table->setTextElideMode(Qt::ElideNone);
}

// 含 cellWidget（徽标 / 按钮）的列必须固定宽度，ResizeToContents 会裁字。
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

QString roleText(const QString &role)
{
    return role == QStringLiteral("admin") ? QStringLiteral("管理员") : QStringLiteral("医生");
}

} // namespace

AdminShell::AdminShell(RoleDb *db, const RoleDb::User &user, QWidget *parent)
    : QWidget(parent)
    , m_db(db)
    , m_user(user)
{
    setObjectName(QStringLiteral("contentArea"));

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    QFrame *sideBar = makeSideBar(QStringLiteral("系统管理端"), &m_nav, this);
    layout->addWidget(sideBar);

    m_pages = new QStackedWidget(this);
    m_pages->setObjectName(QStringLiteral("contentArea"));
    layout->addWidget(m_pages, 1);

    m_nav->addItem(QStringLiteral("医院管理"));
    m_pages->addWidget(buildHospitalPage());
    m_nav->addItem(QStringLiteral("医生账号"));
    m_pages->addWidget(buildUserPage());
    m_nav->addItem(QStringLiteral("审计日志"));
    m_pages->addWidget(buildAuditPage());
    m_nav->addItem(QStringLiteral("数据交换"));
    m_pages->addWidget(buildExchangePage());

    // 「进入医生工作站」是切换入口，不是管理页，单独做成侧栏底部按钮：
    // 避免它被当成导航项，在登录按键 / 焦点切换时被误触发直接跳走。
    auto *doctorButton = new QPushButton(QStringLiteral("进入医生工作站 →"), sideBar);
    doctorButton->setObjectName(QStringLiteral("primary"));
    doctorButton->setCursor(Qt::PointingHandCursor);
    connect(doctorButton, &QPushButton::clicked, this, &AdminShell::openDoctorRequested);
    if (auto *sideLayout = sideBar->layout()) {
        sideLayout->addWidget(doctorButton);
    }

    connect(m_nav, &QListWidget::currentRowChanged, m_pages, &QStackedWidget::setCurrentIndex);

    refresh();
    showPage(0);
}

void AdminShell::showPage(int index)
{
    if (index < 0 || index >= m_pages->count()) {
        return;
    }
    m_nav->setCurrentRow(index);
    m_pages->setCurrentIndex(index);
}

void AdminShell::refresh()
{
    reloadHospitals();
    reloadUsers();
    reloadAudit();
    reloadExchange();
}

// ---------------------------------------------------------------------------
// 医院管理
// ---------------------------------------------------------------------------

QWidget *AdminShell::buildHospitalPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("contentArea"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("医院管理"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("多医院共用一套系统：机构编码唯一，医生账号按医院隔离，患者与随访按医院归档。"),
        page);
    subtitle->setObjectName(QStringLiteral("muted"));
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    auto *demoRow = new QHBoxLayout;
    demoRow->setSpacing(10);
    auto *demoButton = new QPushButton(QStringLiteral("载入脱敏演示数据"), page);
    demoButton->setObjectName(QStringLiteral("primary"));
    demoButton->setCursor(Qt::PointingHandCursor);
    connect(demoButton, &QPushButton::clicked, this, &AdminShell::loadDemoData);
    m_demoSeedLabel = new QLabel(page);
    m_demoSeedLabel->setObjectName(QStringLiteral("muted"));
    m_demoSeedLabel->setWordWrap(true);
    demoRow->addWidget(demoButton);
    demoRow->addWidget(m_demoSeedLabel, 1);
    layout->addLayout(demoRow);

    auto *formCard = new QFrame(page);
    formCard->setObjectName(QStringLiteral("card"));
    auto *formLayout = new QVBoxLayout(formCard);
    formLayout->setContentsMargins(16, 14, 16, 14);
    formLayout->setSpacing(10);

    auto *row1 = new QHBoxLayout();
    row1->setSpacing(10);
    m_hospitalCodeEdit = new QLineEdit(formCard);
    m_hospitalCodeEdit->setPlaceholderText(QStringLiteral("机构编码，如 HZ-GER"));
    m_hospitalNameEdit = new QLineEdit(formCard);
    m_hospitalNameEdit->setPlaceholderText(QStringLiteral("医院名称"));
    m_hospitalAddressEdit = new QLineEdit(formCard);
    m_hospitalAddressEdit->setPlaceholderText(QStringLiteral("所在地区 / 地址"));
    row1->addWidget(new QLabel(QStringLiteral("编码"), formCard));
    row1->addWidget(m_hospitalCodeEdit, 1);
    row1->addWidget(new QLabel(QStringLiteral("名称"), formCard));
    row1->addWidget(m_hospitalNameEdit, 2);
    row1->addWidget(new QLabel(QStringLiteral("地区"), formCard));
    row1->addWidget(m_hospitalAddressEdit, 1);
    formLayout->addLayout(row1);

    auto *row2 = new QHBoxLayout();
    row2->setSpacing(10);
    m_hospitalContactEdit = new QLineEdit(formCard);
    m_hospitalContactEdit->setPlaceholderText(QStringLiteral("联系人"));
    m_hospitalPhoneEdit = new QLineEdit(formCard);
    m_hospitalPhoneEdit->setPlaceholderText(QStringLiteral("联系电话"));
    m_hospitalSubmitButton = new QPushButton(QStringLiteral("新增医院"), formCard);
    m_hospitalSubmitButton->setObjectName(QStringLiteral("primary"));
    connect(m_hospitalSubmitButton, &QPushButton::clicked, this, &AdminShell::submitHospital);
    m_hospitalCancelButton = new QPushButton(QStringLiteral("取消编辑"), formCard);
    m_hospitalCancelButton->setVisible(false);
    connect(m_hospitalCancelButton, &QPushButton::clicked, this, &AdminShell::cancelHospitalEdit);
    row2->addWidget(new QLabel(QStringLiteral("联系人"), formCard));
    row2->addWidget(m_hospitalContactEdit, 1);
    row2->addWidget(new QLabel(QStringLiteral("电话"), formCard));
    row2->addWidget(m_hospitalPhoneEdit, 1);
    row2->addWidget(m_hospitalSubmitButton);
    row2->addWidget(m_hospitalCancelButton);
    row2->addStretch(1);
    formLayout->addLayout(row2);

    m_hospitalResult = new QLabel(formCard);
    m_hospitalResult->setObjectName(QStringLiteral("muted"));
    m_hospitalResult->setWordWrap(true);
    formLayout->addWidget(m_hospitalResult);
    layout->addWidget(formCard);

    m_hospitalTable = new QTableWidget(page);
    setupTable(m_hospitalTable, {QStringLiteral("医院编码"), QStringLiteral("医院名称"),
                                 QStringLiteral("地区 / 地址"), QStringLiteral("联系人"),
                                 QStringLiteral("联系电话"), QStringLiteral("医生数"),
                                 QStringLiteral("患者数"), QStringLiteral("操作")});
    m_hospitalTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_hospitalTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_hospitalTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_hospitalTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_hospitalTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    fixWidth(m_hospitalTable, 5, 76);
    fixWidth(m_hospitalTable, 6, 76);
    fixWidth(m_hospitalTable, 7, 150);
    layout->addWidget(m_hospitalTable, 1);

    return page;
}

void AdminShell::reloadHospitals()
{
    if (!m_db || !m_hospitalTable) {
        return;
    }
    const QVector<RoleDb::HospitalRow> rows = m_db->hospitalRows();
    m_hospitalTable->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i) {
        const RoleDb::HospitalRow &row = rows.at(i);
        m_hospitalTable->setItem(i, 0, new QTableWidgetItem(row.code));
        m_hospitalTable->setItem(i, 1, new QTableWidgetItem(row.name));
        m_hospitalTable->setItem(i, 2, new QTableWidgetItem(
            row.address.isEmpty() ? QStringLiteral("—") : row.address));
        m_hospitalTable->setItem(i, 3, new QTableWidgetItem(
            row.contactPerson.isEmpty() ? QStringLiteral("—") : row.contactPerson));
        m_hospitalTable->setItem(i, 4, new QTableWidgetItem(
            row.contactPhone.isEmpty() ? QStringLiteral("—") : row.contactPhone));
        m_hospitalTable->setItem(i, 5, new QTableWidgetItem(QString::number(row.doctorCount)));
        m_hospitalTable->setItem(i, 6, new QTableWidgetItem(QString::number(row.patientCount)));

        auto *editButton = new QPushButton(QStringLiteral("编辑"), m_hospitalTable);
        auto *deleteButton = new QPushButton(QStringLiteral("删除"), m_hospitalTable);
        const QString code = row.code;
        const QString name = row.name;
        connect(editButton, &QPushButton::clicked, this,
                [this, code] { beginEditHospital(code); });
        connect(deleteButton, &QPushButton::clicked, this,
                [this, code, name] { removeHospital(code); });
        m_hospitalTable->setCellWidget(i, 7, makeActionCell(m_hospitalTable,
                                                            {editButton, deleteButton}));
        m_hospitalTable->setRowHeight(i, 42);
    }
    if (m_demoSeedLabel) {
        m_demoSeedLabel->setText(
            DemoSeedData::isLoaded(*m_db)
                ? QStringLiteral("脱敏演示数据已载入（虚构医院 / 账号 / 患者 / 答卷），可重复点击校验幂等。")
                : QStringLiteral("首次使用可一键载入脱敏演示数据，便于多医院与答卷流程演示。"));
    }
}

void AdminShell::submitHospital()
{
    if (!m_db) {
        return;
    }
    const QString code = m_hospitalCodeEdit->text().trimmed();
    const QString name = m_hospitalNameEdit->text().trimmed();
    const QString address = m_hospitalAddressEdit->text().trimmed();
    const QString contact = m_hospitalContactEdit->text().trimmed();
    const QString phone = m_hospitalPhoneEdit->text().trimmed();
    QString err;
    const bool editing = !m_editingHospitalCode.isEmpty();

    bool ok = false;
    if (editing) {
        ok = m_db->updateHospital(m_editingHospitalCode, name, address, contact, phone, &err);
    } else {
        // C 的 HospitalDao::insert 只写编码/名称/地址，联系人与电话随后补齐。
        ok = m_db->addHospital(code, name, address, &err);
        if (ok && (!contact.isEmpty() || !phone.isEmpty())) {
            ok = m_db->updateHospital(code, name, address, contact, phone, &err);
        }
    }
    if (!ok) {
        QMessageBox::warning(this, editing ? QStringLiteral("修改失败")
                                           : QStringLiteral("新增失败"), err);
        return;
    }
    const QString targetCode = editing ? m_editingHospitalCode : code;
    m_db->writeAudit(QStringLiteral("admin"), m_user.account, m_user.hospitalCode,
                     editing ? QStringLiteral("update_hospital")
                             : QStringLiteral("create_hospital"),
                     QStringLiteral("hospital"), targetCode,
                     QStringLiteral("%1医院 %2（%3）")
                         .arg(editing ? QStringLiteral("修改") : QStringLiteral("新增"),
                              name, targetCode));
    m_hospitalResult->setText(QStringLiteral("已%1医院 %2。")
                                  .arg(editing ? QStringLiteral("修改") : QStringLiteral("新增"),
                                       name));
    cancelHospitalEdit();
    refresh();
}

void AdminShell::beginEditHospital(const QString &code)
{
    for (const RoleDb::HospitalRow &row : m_db->hospitalRows()) {
        if (row.code != code) {
            continue;
        }
        m_editingHospitalCode = code;
        m_hospitalCodeEdit->setText(row.code);
        m_hospitalCodeEdit->setReadOnly(true);
        m_hospitalNameEdit->setText(row.name);
        m_hospitalAddressEdit->setText(row.address);
        m_hospitalContactEdit->setText(row.contactPerson);
        m_hospitalPhoneEdit->setText(row.contactPhone);
        m_hospitalSubmitButton->setText(QStringLiteral("保存修改"));
        m_hospitalCancelButton->setVisible(true);
        m_hospitalResult->setText(QStringLiteral("正在编辑医院「%1」，编码不可修改。").arg(row.name));
        return;
    }
}

void AdminShell::cancelHospitalEdit()
{
    m_editingHospitalCode.clear();
    m_hospitalCodeEdit->clear();
    m_hospitalCodeEdit->setReadOnly(false);
    m_hospitalNameEdit->clear();
    m_hospitalAddressEdit->clear();
    m_hospitalContactEdit->clear();
    m_hospitalPhoneEdit->clear();
    m_hospitalSubmitButton->setText(QStringLiteral("新增医院"));
    m_hospitalCancelButton->setVisible(false);
}

void AdminShell::removeHospital(const QString &code)
{
    const auto answer = QMessageBox::question(
        this, QStringLiteral("确认删除医院"),
        QStringLiteral("确定删除医院「%1」吗？\n若该医院下仍有医生账号或患者记录，系统会拒绝删除。")
            .arg(code),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }
    QString err;
    if (!m_db->deleteHospital(code, &err)) {
        QMessageBox::warning(this, QStringLiteral("删除失败"), err);
        return;
    }
    m_db->writeAudit(QStringLiteral("admin"), m_user.account, m_user.hospitalCode,
                     QStringLiteral("delete_hospital"), QStringLiteral("hospital"), code,
                     QStringLiteral("删除医院 %1").arg(code));
    m_hospitalResult->setText(QStringLiteral("已删除医院 %1。").arg(code));
    refresh();
}

// ---------------------------------------------------------------------------
// 医生账号
// ---------------------------------------------------------------------------

QWidget *AdminShell::buildUserPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("contentArea"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("医生账号"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("账号按医院编码隔离，密码只存 PBKDF2-HMAC-SHA256 派生值；"
                       "新增、改密、停用与删除均写入哈希链审计日志。"),
        page);
    subtitle->setObjectName(QStringLiteral("muted"));
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    auto *formCard = new QFrame(page);
    formCard->setObjectName(QStringLiteral("card"));
    auto *formLayout = new QVBoxLayout(formCard);
    formLayout->setContentsMargins(16, 14, 16, 14);
    formLayout->setSpacing(10);

    auto *row1 = new QHBoxLayout();
    row1->setSpacing(10);
    m_userHospitalBox = new QComboBox(formCard);
    m_userAccountEdit = new QLineEdit(formCard);
    m_userAccountEdit->setPlaceholderText(QStringLiteral("登录名，如 dr_zhang"));
    m_userNameEdit = new QLineEdit(formCard);
    m_userNameEdit->setPlaceholderText(QStringLiteral("姓名"));
    m_userRoleBox = new QComboBox(formCard);
    m_userRoleBox->addItem(QStringLiteral("医生"), QStringLiteral("doctor"));
    m_userRoleBox->addItem(QStringLiteral("管理员"), QStringLiteral("admin"));
    row1->addWidget(new QLabel(QStringLiteral("医院"), formCard));
    row1->addWidget(m_userHospitalBox, 2);
    row1->addWidget(new QLabel(QStringLiteral("账号"), formCard));
    row1->addWidget(m_userAccountEdit, 1);
    row1->addWidget(new QLabel(QStringLiteral("姓名"), formCard));
    row1->addWidget(m_userNameEdit, 1);
    row1->addWidget(new QLabel(QStringLiteral("角色"), formCard));
    row1->addWidget(m_userRoleBox);
    formLayout->addLayout(row1);

    auto *row2 = new QHBoxLayout();
    row2->setSpacing(10);
    m_userPasswordEdit = new QLineEdit(formCard);
    m_userPasswordEdit->setEchoMode(QLineEdit::Password);
    m_userPasswordEdit->setPlaceholderText(QStringLiteral("初始密码（至少 6 位）"));
    m_userSubmitButton = new QPushButton(QStringLiteral("新增账号"), formCard);
    m_userSubmitButton->setObjectName(QStringLiteral("primary"));
    connect(m_userSubmitButton, &QPushButton::clicked, this, &AdminShell::submitUser);
    m_userCancelButton = new QPushButton(QStringLiteral("取消编辑"), formCard);
    m_userCancelButton->setVisible(false);
    connect(m_userCancelButton, &QPushButton::clicked, this, &AdminShell::cancelUserEdit);
    row2->addWidget(new QLabel(QStringLiteral("密码"), formCard));
    row2->addWidget(m_userPasswordEdit, 1);
    row2->addWidget(m_userSubmitButton);
    row2->addWidget(m_userCancelButton);
    row2->addStretch(1);
    formLayout->addLayout(row2);

    m_userResult = new QLabel(formCard);
    m_userResult->setObjectName(QStringLiteral("muted"));
    m_userResult->setWordWrap(true);
    formLayout->addWidget(m_userResult);
    layout->addWidget(formCard);

    m_userTable = new QTableWidget(page);
    setupTable(m_userTable, {QStringLiteral("医院"), QStringLiteral("账号"), QStringLiteral("姓名"),
                             QStringLiteral("角色"), QStringLiteral("状态"),
                             QStringLiteral("创建时间"), QStringLiteral("操作")});
    m_userTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    fixWidth(m_userTable, 1, 110);
    fixWidth(m_userTable, 2, 110);
    fixWidth(m_userTable, 3, 80);
    fixWidth(m_userTable, 4, 80);
    fixWidth(m_userTable, 5, 150);
    fixWidth(m_userTable, 6, 300);
    layout->addWidget(m_userTable, 1);

    return page;
}

void AdminShell::reloadUsers()
{
    if (!m_db || !m_userTable) {
        return;
    }
    const QString selectedHospital = m_userHospitalBox->currentData().toString();
    m_userHospitalBox->blockSignals(true);
    m_userHospitalBox->clear();
    for (const auto &hospital : m_db->hospitals()) {
        m_userHospitalBox->addItem(hospital.second, hospital.first);
    }
    const int hospitalIndex = m_userHospitalBox->findData(selectedHospital);
    if (hospitalIndex >= 0) {
        m_userHospitalBox->setCurrentIndex(hospitalIndex);
    }
    m_userHospitalBox->blockSignals(false);

    const QVector<RoleDb::User> rows = m_db->users();
    m_userTable->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i) {
        const RoleDb::User &row = rows.at(i);
        QTableWidgetItem *hospitalItem = new QTableWidgetItem(row.hospitalName);
        hospitalItem->setToolTip(QStringLiteral("%1（%2）").arg(row.hospitalName, row.hospitalCode));
        m_userTable->setItem(i, 0, hospitalItem);
        m_userTable->setItem(i, 1, new QTableWidgetItem(row.account));
        m_userTable->setItem(i, 2, new QTableWidgetItem(row.displayName));
        m_userTable->setItem(i, 3, new QTableWidgetItem(roleText(row.role)));
        m_userTable->setCellWidget(i, 4, makeBadge(row.active ? QStringLiteral("启用")
                                                             : QStringLiteral("停用"),
                                                   row.active ? QStringLiteral("done")
                                                              : QStringLiteral("empty"),
                                                   m_userTable));
        m_userTable->setItem(i, 5, new QTableWidgetItem(row.createdAt));

        const bool isSelf = row.account == m_user.account
                            && row.hospitalCode == m_user.hospitalCode;
        auto *editButton = new QPushButton(QStringLiteral("编辑"), m_userTable);
        auto *passButton = new QPushButton(QStringLiteral("改密"), m_userTable);
        auto *toggleButton = new QPushButton(row.active ? QStringLiteral("停用")
                                                        : QStringLiteral("启用"), m_userTable);
        auto *deleteButton = new QPushButton(QStringLiteral("删除"), m_userTable);
        toggleButton->setEnabled(!isSelf);
        deleteButton->setEnabled(!isSelf);
        if (isSelf) {
            toggleButton->setToolTip(QStringLiteral("不能停用当前登录的账号"));
            deleteButton->setToolTip(QStringLiteral("不能删除当前登录的账号"));
        }

        const QString hc = row.hospitalCode;
        const QString acc = row.account;
        const bool active = row.active;
        connect(editButton, &QPushButton::clicked, this,
                [this, hc, acc] { beginEditUser(hc, acc); });
        connect(passButton, &QPushButton::clicked, this,
                [this, hc, acc] { resetUserPassword(hc, acc); });
        connect(toggleButton, &QPushButton::clicked, this,
                [this, hc, acc, active] { toggleUserActive(hc, acc, !active); });
        connect(deleteButton, &QPushButton::clicked, this,
                [this, hc, acc] { removeUser(hc, acc); });
        m_userTable->setCellWidget(i, 6, makeActionCell(m_userTable, {editButton, passButton,
                                                                      toggleButton, deleteButton}));
        m_userTable->setRowHeight(i, 42);
    }
}

void AdminShell::submitUser()
{
    if (!m_db) {
        return;
    }
    const QString hc = m_userHospitalBox->currentData().toString();
    const QString acc = m_userAccountEdit->text().trimmed();
    const QString name = m_userNameEdit->text().trimmed();
    const QString role = m_userRoleBox->currentData().toString();
    const QString password = m_userPasswordEdit->text();
    QString err;
    const bool editing = !m_editingAccount.isEmpty();

    bool ok = false;
    if (editing) {
        ok = m_db->updateUser(m_editingHospitalCodeForUser, m_editingAccount, name, role, &err);
    } else {
        ok = m_db->createUser(hc, acc, name, password, role, &err);
    }
    if (!ok) {
        QMessageBox::warning(this, editing ? QStringLiteral("修改失败")
                                           : QStringLiteral("新增失败"), err);
        return;
    }
    m_db->writeAudit(QStringLiteral("admin"), m_user.account, m_user.hospitalCode,
                     editing ? QStringLiteral("update_user") : QStringLiteral("create_user"),
                     QStringLiteral("user"),
                     QStringLiteral("%1/%2").arg(editing ? m_editingHospitalCodeForUser : hc,
                                                 editing ? m_editingAccount : acc),
                     QStringLiteral("%1账号 %2（角色：%3）")
                         .arg(editing ? QStringLiteral("修改") : QStringLiteral("新增"),
                              editing ? m_editingAccount : acc, roleText(role)));
    m_userResult->setText(QStringLiteral("已%1账号 %2。")
                              .arg(editing ? QStringLiteral("修改") : QStringLiteral("新增"),
                                   editing ? m_editingAccount : acc));
    cancelUserEdit();
    refresh();
}

void AdminShell::beginEditUser(const QString &hospitalCode, const QString &account)
{
    for (const RoleDb::User &row : m_db->users()) {
        if (row.hospitalCode != hospitalCode || row.account != account) {
            continue;
        }
        m_editingHospitalCodeForUser = hospitalCode;
        m_editingAccount = account;
        const int idx = m_userHospitalBox->findData(hospitalCode);
        if (idx >= 0) {
            m_userHospitalBox->setCurrentIndex(idx);
        }
        m_userHospitalBox->setEnabled(false);
        m_userAccountEdit->setText(account);
        m_userAccountEdit->setReadOnly(true);
        m_userNameEdit->setText(row.displayName);
        const int roleIdx = m_userRoleBox->findData(row.role);
        if (roleIdx >= 0) {
            m_userRoleBox->setCurrentIndex(roleIdx);
        }
        m_userPasswordEdit->clear();
        m_userPasswordEdit->setEnabled(false);
        m_userSubmitButton->setText(QStringLiteral("保存修改"));
        m_userCancelButton->setVisible(true);
        m_userResult->setText(QStringLiteral("正在编辑账号「%1」，医院与登录名不可修改；"
                                             "如需改密请点列表中的「改密」。").arg(account));
        return;
    }
}

void AdminShell::cancelUserEdit()
{
    m_editingHospitalCodeForUser.clear();
    m_editingAccount.clear();
    m_userHospitalBox->setEnabled(true);
    m_userAccountEdit->clear();
    m_userAccountEdit->setReadOnly(false);
    m_userNameEdit->clear();
    m_userRoleBox->setCurrentIndex(0);
    m_userPasswordEdit->clear();
    m_userPasswordEdit->setEnabled(true);
    m_userSubmitButton->setText(QStringLiteral("新增账号"));
    m_userCancelButton->setVisible(false);
}

void AdminShell::resetUserPassword(const QString &hospitalCode, const QString &account)
{
    bool ok = false;
    const QString password = QInputDialog::getText(
        this, QStringLiteral("重置密码"),
        QStringLiteral("为 %1 / %2 设置新密码（至少 6 位）：").arg(hospitalCode, account),
        QLineEdit::Password, QString(), &ok);
    if (!ok) {
        return;
    }
    QString err;
    if (!m_db->setUserPassword(hospitalCode, account, password, &err)) {
        QMessageBox::warning(this, QStringLiteral("改密失败"), err);
        return;
    }
    m_db->writeAudit(QStringLiteral("admin"), m_user.account, m_user.hospitalCode,
                     QStringLiteral("reset_password"), QStringLiteral("user"),
                     QStringLiteral("%1/%2").arg(hospitalCode, account),
                     QStringLiteral("重置账号 %1 的登录密码").arg(account));
    m_userResult->setText(QStringLiteral("已重置账号 %1 的密码。").arg(account));
}

void AdminShell::toggleUserActive(const QString &hospitalCode, const QString &account, bool active)
{
    const auto answer = QMessageBox::question(
        this, active ? QStringLiteral("确认启用账号") : QStringLiteral("确认停用账号"),
        QStringLiteral("确定%1账号 %2 / %3 吗？").arg(active ? QStringLiteral("启用")
                                                            : QStringLiteral("停用"),
                                                      hospitalCode, account),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }
    QString err;
    if (!m_db->setUserActive(hospitalCode, account, active, &err)) {
        QMessageBox::warning(this, QStringLiteral("操作失败"), err);
        return;
    }
    m_db->writeAudit(QStringLiteral("admin"), m_user.account, m_user.hospitalCode,
                     active ? QStringLiteral("enable_user") : QStringLiteral("disable_user"),
                     QStringLiteral("user"), QStringLiteral("%1/%2").arg(hospitalCode, account),
                     QStringLiteral("%1账号 %2").arg(active ? QStringLiteral("启用")
                                                           : QStringLiteral("停用"), account));
    m_userResult->setText(QStringLiteral("已%1账号 %2。")
                              .arg(active ? QStringLiteral("启用") : QStringLiteral("停用"),
                                   account));
    refresh();
}

void AdminShell::removeUser(const QString &hospitalCode, const QString &account)
{
    const auto answer = QMessageBox::question(
        this, QStringLiteral("确认删除账号"),
        QStringLiteral("确定删除 %1 / %2 吗？该账号将立即无法登录，操作不可撤销。")
            .arg(hospitalCode, account),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }
    QString err;
    if (!m_db->deleteUser(hospitalCode, account, &err)) {
        QMessageBox::warning(this, QStringLiteral("删除失败"), err);
        return;
    }
    m_db->writeAudit(QStringLiteral("admin"), m_user.account, m_user.hospitalCode,
                     QStringLiteral("delete_user"), QStringLiteral("user"),
                     QStringLiteral("%1/%2").arg(hospitalCode, account),
                     QStringLiteral("删除账号 %1").arg(account));
    m_userResult->setText(QStringLiteral("已删除账号 %1。").arg(account));
    refresh();
}

// ---------------------------------------------------------------------------
// 审计日志
// ---------------------------------------------------------------------------

QWidget *AdminShell::buildAuditPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("contentArea"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("审计日志"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("t_audit_log 用 prev_hash → row_hash 串成哈希链，记录登录、提交、"
                       "医院与医生账号变更；最近 100 条。"),
        page);
    subtitle->setObjectName(QStringLiteral("muted"));
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    m_auditTable = new QTableWidget(page);
    setupTable(m_auditTable, {QStringLiteral("时间"), QStringLiteral("操作者"),
                              QStringLiteral("动作"), QStringLiteral("对象"),
                              QStringLiteral("详情"), QStringLiteral("行哈希")});
    fixWidth(m_auditTable, 0, 150);
    fixWidth(m_auditTable, 1, 140);
    fixWidth(m_auditTable, 2, 130);
    fixWidth(m_auditTable, 3, 140);
    m_auditTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    fixWidth(m_auditTable, 5, 170);
    layout->addWidget(m_auditTable, 1);

    return page;
}

void AdminShell::reloadAudit()
{
    if (!m_db || !m_auditTable) {
        return;
    }
    const QVector<RoleDb::AuditRow> rows = m_db->auditRows(100);
    m_auditTable->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i) {
        const RoleDb::AuditRow &row = rows.at(i);
        m_auditTable->setItem(i, 0, new QTableWidgetItem(row.at));
        m_auditTable->setItem(i, 1, new QTableWidgetItem(row.actor));
        m_auditTable->setItem(i, 2, new QTableWidgetItem(row.action));
        m_auditTable->setItem(i, 3, new QTableWidgetItem(row.target));
        m_auditTable->setItem(i, 4, new QTableWidgetItem(row.detail));
        m_auditTable->setItem(i, 5, new QTableWidgetItem(row.rowHash));
        m_auditTable->setRowHeight(i, 38);
    }
}

// ---------------------------------------------------------------------------
// 数据交换（v1.0.0 统一结果库：离线导出 → 汇总合并 → 验收）
// ---------------------------------------------------------------------------

QWidget *AdminShell::buildExchangePage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("contentArea"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *title = new QLabel(QStringLiteral("数据交换（v1.0.0 统一结果库）"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("各设备 / 各医院离线录入 → 导出 scale_response + scale_result 答卷包 → "
                       "汇总导入总库 → 运行 verify-sqlite.sql 验收。主键 (hospital_id, response_id) "
                       "不冲突；合并按 revision 判新旧，同修订号明细不同时保留本地并报冲突。"),
        page);
    subtitle->setObjectName(QStringLiteral("muted"));
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    auto *actions = new QHBoxLayout;
    actions->setSpacing(8);
    auto *exportSelected = new QPushButton(QStringLiteral("导出选中答卷…"), page);
    auto *exportAll = new QPushButton(QStringLiteral("导出全部答卷…"), page);
    exportAll->setObjectName(QStringLiteral("primary"));
    auto *importButton = new QPushButton(QStringLiteral("导入并合并…"), page);
    auto *detailButton = new QPushButton(QStringLiteral("查看答卷明细"), page);
    auto *summaryButton = new QPushButton(QStringLiteral("汇总统计"), page);
    auto *verifyButton = new QPushButton(QStringLiteral("运行 v1.0.0 验收"), page);
    for (QPushButton *button : {exportSelected, exportAll, importButton, detailButton,
                                summaryButton, verifyButton}) {
        button->setCursor(Qt::PointingHandCursor);
        actions->addWidget(button);
    }
    actions->addStretch(1);
    layout->addLayout(actions);

    m_exchangeTable = new QTableWidget(page);
    setupTable(m_exchangeTable, {QStringLiteral("医院编码"), QStringLiteral("答卷编号"),
                                 QStringLiteral("患者标识"), QStringLiteral("量表"),
                                 QStringLiteral("评估日期"), QStringLiteral("修订号"),
                                 QStringLiteral("明细数")});
    fixWidth(m_exchangeTable, 0, 150);
    fixWidth(m_exchangeTable, 1, 150);
    m_exchangeTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    fixWidth(m_exchangeTable, 3, 120);
    fixWidth(m_exchangeTable, 4, 120);
    fixWidth(m_exchangeTable, 5, 80);
    fixWidth(m_exchangeTable, 6, 80);
    layout->addWidget(m_exchangeTable, 1);

    m_exchangeResult = new QPlainTextEdit(page);
    m_exchangeResult->setReadOnly(true);
    m_exchangeResult->setMaximumHeight(140);
    m_exchangeResult->setPlaceholderText(
        QStringLiteral("导出 / 导入 / 验收结果会显示在这里。"));
    layout->addWidget(m_exchangeResult);

    connect(exportSelected, &QPushButton::clicked, this, [this]() { exportExchange(true); });
    connect(exportAll, &QPushButton::clicked, this, [this]() { exportExchange(false); });
    connect(importButton, &QPushButton::clicked, this, &AdminShell::importExchange);
    connect(detailButton, &QPushButton::clicked, this, &AdminShell::viewExchangeDetail);
    connect(summaryButton, &QPushButton::clicked, this, &AdminShell::summarizeExchange);
    connect(verifyButton, &QPushButton::clicked, this, &AdminShell::verifyExchange);
    connect(m_exchangeTable, &QTableWidget::cellDoubleClicked, this,
            [this](int, int) { viewExchangeDetail(); });
    return page;
}

void AdminShell::reloadExchange()
{
    if (!m_exchangeTable || !m_db) {
        return;
    }
    QString err;
    const QVector<ResultExchange::SheetRow> rows = ResultExchange(m_db->databasePath()).listSheets(&err);
    m_exchangeTable->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i) {
        const ResultExchange::SheetRow &row = rows.at(i);
        m_exchangeTable->setItem(i, 0, new QTableWidgetItem(row.hospitalId));
        m_exchangeTable->setItem(i, 1, new QTableWidgetItem(row.responseId));
        m_exchangeTable->setItem(i, 2, new QTableWidgetItem(row.patientId));
        m_exchangeTable->setItem(i, 3, new QTableWidgetItem(row.scaleCode));
        m_exchangeTable->setItem(i, 4, new QTableWidgetItem(row.assessmentDate));
        m_exchangeTable->setItem(i, 5, new QTableWidgetItem(QString::number(row.revision)));
        m_exchangeTable->setItem(i, 6, new QTableWidgetItem(QString::number(row.detailCount)));
        m_exchangeTable->setRowHeight(i, 34);
    }
    if (!err.isEmpty() && m_exchangeResult) {
        m_exchangeResult->setPlainText(QStringLiteral("读取统一结果表失败：%1").arg(err));
    }
}

void AdminShell::exportExchange(bool onlySelected)
{
    QStringList keys;
    if (onlySelected) {
        const QList<QTableWidgetItem *> selected = m_exchangeTable->selectedItems();
        for (QTableWidgetItem *item : selected) {
            const int row = item->row();
            const QString key = QStringLiteral("%1|%2")
                                    .arg(m_exchangeTable->item(row, 0)->text(),
                                         m_exchangeTable->item(row, 1)->text());
            if (!keys.contains(key)) {
                keys.append(key);
            }
        }
        if (keys.isEmpty()) {
            QMessageBox::information(this, QStringLiteral("导出答卷"),
                                     QStringLiteral("请先在列表中选中至少一份答卷，或改用「导出全部答卷」。"));
            return;
        }
    }

    const QString defaultDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString defaultName = QStringLiteral("adscale-results-%1.sql")
                                    .arg(QDateTime::currentDateTime().toString(
                                        QStringLiteral("yyyyMMdd-HHmmss")));
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出 v1.0.0 答卷交换包"),
        QDir(defaultDir).filePath(defaultName),
        QStringLiteral("答卷交换包 (*.sql);;所有文件 (*)"));
    if (path.isEmpty()) {
        return;
    }

    ResultExchange::Stats stats;
    QString err;
    if (!ResultExchange(m_db->databasePath()).exportPackage(path, keys, &stats, &err)) {
        QMessageBox::warning(this, QStringLiteral("导出失败"), err);
        return;
    }
    m_db->writeAudit(QStringLiteral("admin"), m_user.account, m_user.hospitalCode,
                     QStringLiteral("export_results"), QStringLiteral("package"),
                     QFileInfo(path).fileName(),
                     QStringLiteral("导出 %1 份答卷 / %2 条明细")
                         .arg(stats.exportedSheets).arg(stats.exportedDetails));
    m_exchangeResult->setPlainText(
        QStringLiteral("已导出：%1\n答卷 %2 份，明细 %3 条。\n把该文件带到汇总设备，在管理端「导入并合并」。")
            .arg(path).arg(stats.exportedSheets).arg(stats.exportedDetails));
}

void AdminShell::importExchange()
{
    const QStringList paths = QFileDialog::getOpenFileNames(
        this, QStringLiteral("选择要合并的答卷交换包"),
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
        QStringLiteral("答卷交换包 (*.sql);;所有文件 (*)"));
    if (paths.isEmpty()) {
        return;
    }

    ResultExchange exchange(m_db->databasePath());
    ResultExchange::Stats total;
    QStringList log;
    QString err;
    for (const QString &path : paths) {
        ResultExchange::Stats one;
        if (!exchange.importPackage(path, &one, &err)) {
            QMessageBox::warning(this, QStringLiteral("导入失败"),
                                 QStringLiteral("%1\n%2").arg(QFileInfo(path).fileName(), err));
            return;
        }
        total.addedSheets += one.addedSheets;
        total.updatedSheets += one.updatedSheets;
        total.unchangedSheets += one.unchangedSheets;
        total.conflictSheets += one.conflictSheets;
        total.notes.append(one.notes);
        log.append(QStringLiteral("%1：新增 %2，更新 %3，无变化 %4，冲突 %5")
                       .arg(QFileInfo(path).fileName())
                       .arg(one.addedSheets).arg(one.updatedSheets)
                       .arg(one.unchangedSheets).arg(one.conflictSheets));
    }
    m_db->writeAudit(QStringLiteral("admin"), m_user.account, m_user.hospitalCode,
                     QStringLiteral("merge_results"), QStringLiteral("package"),
                     QString::number(paths.size()),
                     QStringLiteral("合并 %1 个包：新增 %2 / 更新 %3 / 冲突 %4")
                         .arg(paths.size()).arg(total.addedSheets)
                         .arg(total.updatedSheets).arg(total.conflictSheets));
    log.append(total.notes);
    log.append(QStringLiteral("建议接着点击「运行 v1.0.0 验收」确认总库数据合规。"));
    m_exchangeResult->setPlainText(log.join(QLatin1Char('\n')));
    reloadExchange();
}

void AdminShell::verifyExchange()
{
    ResultExchange::Stats stats;
    QString report;
    QString err;
    if (!ResultExchange(m_db->databasePath()).verify(&stats, &report, &err)) {
        QMessageBox::warning(this, QStringLiteral("验收失败"), err);
        return;
    }
    m_db->writeAudit(QStringLiteral("admin"), m_user.account, m_user.hospitalCode,
                     QStringLiteral("verify_results"), QStringLiteral("schema"),
                     QStringLiteral("v1.0.0"),
                     QStringLiteral("验收问题行 %1 条").arg(stats.verifyIssues));
    m_exchangeResult->setPlainText(report);
}

void AdminShell::viewExchangeDetail()
{
    const int row = m_exchangeTable->currentRow();
    if (row < 0 || !m_exchangeTable->item(row, 0) || !m_exchangeTable->item(row, 1)) {
        QMessageBox::information(this, QStringLiteral("查看答卷明细"),
                                 QStringLiteral("请先在列表中选中一份答卷（也可双击行）。"));
        return;
    }
    const QString hospital = m_exchangeTable->item(row, 0)->text();
    const QString response = m_exchangeTable->item(row, 1)->text();
    QString err;
    const QVector<ResultExchange::DetailRow> details =
        ResultExchange::listDetails(hospital, response, &err);
    if (!err.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("读取明细失败"), err);
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("答卷明细：%1 / %2").arg(hospital, response));
    dialog.resize(980, 560);
    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(10);
    auto *caption = new QLabel(
        QStringLiteral("医院 %1 · 答卷 %2 · 共 %3 条明细（v1.0.0 scale_result）")
            .arg(hospital, response).arg(details.size()), &dialog);
    caption->setObjectName(QStringLiteral("muted"));
    layout->addWidget(caption);

    auto *table = new QTableWidget(&dialog);
    setupTable(table, {QStringLiteral("字段编码"), QStringLiteral("实例"), QStringLiteral("用途"),
                       QStringLiteral("值类型"), QStringLiteral("值（JSON）"),
                       QStringLiteral("作答状态"), QStringLiteral("选项码")});
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    fixWidth(table, 1, 80);
    fixWidth(table, 2, 100);
    fixWidth(table, 3, 90);
    table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    fixWidth(table, 5, 120);
    fixWidth(table, 6, 90);
    table->setRowCount(details.size());
    for (int i = 0; i < details.size(); ++i) {
        const ResultExchange::DetailRow &d = details.at(i);
        table->setItem(i, 0, new QTableWidgetItem(d.fieldCode));
        table->setItem(i, 1, new QTableWidgetItem(d.occurrenceKey));
        table->setItem(i, 2, new QTableWidgetItem(d.purpose));
        table->setItem(i, 3, new QTableWidgetItem(d.valueType));
        table->setItem(i, 4, new QTableWidgetItem(d.valueNull ? QStringLiteral("NULL") : d.value));
        table->setItem(i, 5, new QTableWidgetItem(d.answerState));
        table->setItem(i, 6, new QTableWidgetItem(d.optionCode));
        table->setRowHeight(i, 32);
    }
    layout->addWidget(table, 1);

    auto *closeButton = new QPushButton(QStringLiteral("关闭"), &dialog);
    closeButton->setObjectName(QStringLiteral("primary"));
    connect(closeButton, &QPushButton::clicked, &dialog, &QDialog::accept);
    auto *buttonRow = new QHBoxLayout;
    buttonRow->addStretch(1);
    buttonRow->addWidget(closeButton);
    layout->addLayout(buttonRow);
    dialog.exec();
}

void AdminShell::summarizeExchange()
{
    QString err;
    const QVector<ResultExchange::SummaryRow> rows =
        ResultExchange::listSummary(m_db->databasePath(), &err);
    if (!err.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("汇总统计失败"), err);
        return;
    }
    int totalSheets = 0;
    int totalDetails = 0;
    QStringList hospitals;
    QStringList scales;
    QStringList lines;
    lines.append(QStringLiteral("按医院 / 量表的答卷与明细汇总（v1.0.0 统一结果表）："));
    for (const ResultExchange::SummaryRow &row : rows) {
        totalSheets += row.sheets;
        totalDetails += row.details;
        if (!hospitals.contains(row.hospitalId)) hospitals.append(row.hospitalId);
        if (!scales.contains(row.scaleCode)) scales.append(row.scaleCode);
        lines.append(QStringLiteral("医院 %1 · 量表 %2：答卷 %3 份，明细 %4 条")
                         .arg(row.hospitalId, row.scaleCode)
                         .arg(row.sheets).arg(row.details));
    }
    lines.append(QStringLiteral("合计：答卷 %1 份，明细 %2 条，覆盖 %3 家医院 / %4 个量表")
                     .arg(totalSheets).arg(totalDetails)
                     .arg(hospitals.size()).arg(scales.size()));
    m_exchangeResult->setPlainText(lines.join(QLatin1Char('\n')));
}

void AdminShell::loadDemoData()
{
    if (!m_db) {
        return;
    }
    const int reply = QMessageBox::question(
        this, QStringLiteral("载入脱敏演示数据"),
        QStringLiteral("将写入 3 家示例医院、示例医生账号、3 位虚构患者及 5 份已提交答卷"
                       "（另留 1 份待填写任务），全部为虚构脱敏数据，不含真实患者信息。\n\n"
                       "已存在的医院与真实数据不会被覆盖；重复点击不会重复插入。\n\n"
                       "确认载入吗？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (reply != QMessageBox::Yes) {
        return;
    }
    DemoSeedData::Result result;
    QString err;
    if (!DemoSeedData::load(*m_db, &result, &err)) {
        QMessageBox::warning(this, QStringLiteral("载入失败"), err);
        return;
    }
    refresh();
    QMessageBox::information(this, QStringLiteral("载入脱敏演示数据"),
                             DemoSeedData::summaryText(result));
}
