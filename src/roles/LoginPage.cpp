#include "LoginPage.h"
#include "ShellUtil.h"

#include <QComboBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

LoginPage::LoginPage(RoleDb *db, QWidget *parent)
    : QWidget(parent)
    , m_db(db)
{
    setObjectName(QStringLiteral("contentArea"));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addStretch(1);

    auto *centerRow = new QHBoxLayout();
    centerRow->addStretch(1);

    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("card"));
    card->setFixedWidth(470);
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(32, 28, 32, 28);
    cardLayout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("认知障碍评估工作站"), card);
    title->setObjectName(QStringLiteral("pageTitle"));
    cardLayout->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("医生使用医院账号登录；患者与家属凭本人身份证号进入，无需账号密码。"),
        card);
    subtitle->setObjectName(QStringLiteral("muted"));
    subtitle->setWordWrap(true);
    cardLayout->addWidget(subtitle);

    m_tabs = new QTabWidget(card);
    m_tabs->addTab(buildDoctorTab(), QStringLiteral("医生登录"));
    m_tabs->addTab(buildPatientTab(), QStringLiteral("患者 / 家属填表"));
    cardLayout->addWidget(m_tabs);

    centerRow->addWidget(card);
    centerRow->addStretch(1);
    outer->addLayout(centerRow);
    outer->addStretch(1);

    // 首次启动时库里没有任何账号，登录页直接提示引导账号，避免卡在登录页。
    if (m_db && !m_db->bootstrapAccount().isEmpty()) {
        auto *footer = new QLabel(
            QStringLiteral("首次启动已创建引导账号：%1 / %2（%3）。请登录后尽快修改密码。")
                .arg(m_db->bootstrapAccount(), m_db->bootstrapPassword(),
                     m_db->bootstrapHospital()),
            this);
        footer->setObjectName(QStringLiteral("muted"));
        footer->setAlignment(Qt::AlignCenter);
        outer->addWidget(footer);
        outer->addSpacing(12);
    }
}

QWidget *LoginPage::buildDoctorTab()
{
    auto *tab = new QWidget(m_tabs);
    auto *layout = new QVBoxLayout(tab);
    layout->setContentsMargins(16, 18, 16, 18);
    layout->setSpacing(12);

    auto *form = new QFormLayout();
    form->setSpacing(10);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    m_hospitalBox = new QComboBox(tab);
    if (m_db) {
        const auto hospitals = m_db->hospitals();
        for (const auto &hospital : hospitals) {
            m_hospitalBox->addItem(hospital.second, hospital.first);   // 显示名, 编码
        }
    }
    form->addRow(new QLabel(QStringLiteral("医院"), tab), m_hospitalBox);

    m_accountEdit = new QLineEdit(tab);
    m_accountEdit->setPlaceholderText(QStringLiteral("工号 / 登录名"));
    form->addRow(new QLabel(QStringLiteral("账号"), tab), m_accountEdit);

    m_passwordEdit = new QLineEdit(tab);
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    m_passwordEdit->setPlaceholderText(QStringLiteral("密码"));
    form->addRow(new QLabel(QStringLiteral("密码"), tab), m_passwordEdit);
    layout->addLayout(form);

    m_doctorError = new QLabel(tab);
    m_doctorError->setObjectName(QStringLiteral("errorText"));
    m_doctorError->setWordWrap(true);
    m_doctorError->setVisible(false);
    layout->addWidget(m_doctorError);

    auto *loginButton = new QPushButton(QStringLiteral("登录医生工作站"), tab);
    loginButton->setObjectName(QStringLiteral("primary"));
    loginButton->setAutoDefault(false);
    connect(loginButton, &QPushButton::clicked, this, &LoginPage::tryDoctorLogin);
    connect(m_passwordEdit, &QLineEdit::returnPressed, this, &LoginPage::tryDoctorLogin);
    layout->addWidget(loginButton);

    auto *hint = new QLabel(
        QStringLiteral("密码只存 PBKDF2-HMAC-SHA256 派生值（12 万次迭代 + 随机盐），登录成功后写入审计日志。"),
        tab);
    hint->setObjectName(QStringLiteral("muted"));
    hint->setWordWrap(true);
    layout->addWidget(hint);

    layout->addStretch(1);
    return tab;
}

QWidget *LoginPage::buildPatientTab()
{
    auto *tab = new QWidget(m_tabs);
    auto *layout = new QVBoxLayout(tab);
    layout->setContentsMargins(16, 18, 16, 18);
    layout->setSpacing(12);

    auto *hint = new QLabel(
        QStringLiteral("请输入患者本人的 18 位身份证号。系统只用于在本机找到您的档案，不需要密码。"),
        tab);
    hint->setObjectName(QStringLiteral("muted"));
    hint->setWordWrap(true);
    layout->addWidget(hint);

    auto *form = new QFormLayout();
    form->setSpacing(10);
    m_idCardEdit = new QLineEdit(tab);
    m_idCardEdit->setPlaceholderText(QStringLiteral("18 位身份证号"));
    m_idCardEdit->setMaxLength(18);
    form->addRow(new QLabel(QStringLiteral("身份证号"), tab), m_idCardEdit);
    layout->addLayout(form);

    m_patientError = new QLabel(tab);
    m_patientError->setObjectName(QStringLiteral("errorText"));
    m_patientError->setWordWrap(true);
    m_patientError->setVisible(false);
    layout->addWidget(m_patientError);

    auto *enterButton = new QPushButton(QStringLiteral("进入填表"), tab);
    enterButton->setObjectName(QStringLiteral("primary"));
    enterButton->setAutoDefault(false);
    connect(enterButton, &QPushButton::clicked, this, &LoginPage::tryPatientLogin);
    connect(m_idCardEdit, &QLineEdit::returnPressed, this, &LoginPage::tryPatientLogin);
    layout->addWidget(enterButton);

    auto *note = new QLabel(
        QStringLiteral("进入后先看到本次随访需要填写的量表；每份量表开始前会询问由谁填写"
                       "（患者本人 / 家属知情者），答案提供者会记入 t_response_party。"),
        tab);
    note->setObjectName(QStringLiteral("muted"));
    note->setWordWrap(true);
    layout->addWidget(note);

    layout->addStretch(1);
    return tab;
}

void LoginPage::tryDoctorLogin()
{
    if (m_loggingIn || !m_db) {
        return;
    }
    m_loggingIn = true;
    struct Guard {
        bool &flag;
        ~Guard() { flag = false; }
    } guard{m_loggingIn};
    const QString hospitalCode = m_hospitalBox->currentData().toString();
    const QString account = m_accountEdit->text().trimmed();
    const QString password = m_passwordEdit->text();
    if (hospitalCode.isEmpty() || account.isEmpty() || password.isEmpty()) {
        m_doctorError->setText(QStringLiteral("请选择医院并输入账号和密码。"));
        m_doctorError->setVisible(true);
        return;
    }

    RoleDb::User user;
    QString err;
    if (!m_db->authenticate(hospitalCode, account, password, &user, &err)) {
        m_doctorError->setText(err);
        m_doctorError->setVisible(true);
        m_db->writeAudit(QStringLiteral("doctor"), account, hospitalCode,
                         QStringLiteral("login_failed"), QStringLiteral("session"),
                         QString(), err);
        return;
    }
    m_doctorError->setVisible(false);
    m_db->writeAudit(QStringLiteral("doctor"), account, hospitalCode, QStringLiteral("login"),
                     QStringLiteral("session"), QString(),
                     QStringLiteral("%1 登录成功").arg(user.displayName));
    // 清空密码并释放焦点，避免同一次回车/点击的后续按键事件落到切换后的界面。
    m_passwordEdit->clear();
    m_passwordEdit->clearFocus();
    emit doctorLoginSucceeded(user);
}

void LoginPage::tryPatientLogin()
{
    if (m_loggingIn || !m_db) {
        return;
    }
    m_loggingIn = true;
    struct Guard {
        bool &flag;
        ~Guard() { flag = false; }
    } guard{m_loggingIn};
    const QString idCard = m_idCardEdit->text().trimmed().toUpper();
    if (idCard.isEmpty()) {
        m_patientError->setText(QStringLiteral("请输入患者本人的身份证号。"));
        m_patientError->setVisible(true);
        return;
    }

    RoleDb::PatientInfo info;
    QString err;
    if (!m_db->verifyIdCard(idCard, &info, &err)) {
        m_patientError->setText(err);
        m_patientError->setVisible(true);
        m_db->writeAudit(QStringLiteral("patient"), idCard, QString(),
                         QStringLiteral("login_failed"), QStringLiteral("patient"),
                         QString(), err);
        return;
    }
    m_patientError->setVisible(false);
    m_db->writeAudit(QStringLiteral("patient"), info.uuid, info.hospitalCode,
                     QStringLiteral("login"), QStringLiteral("patient"), info.uuid,
                     QStringLiteral("凭身份证号进入：%1").arg(info.name));
    emit patientLoginSucceeded(info);
}
