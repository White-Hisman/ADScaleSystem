#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
#include <QStylePainter>
#include <QStyleOptionButton>
#include <QVariantAnimation>
#include <QTimer>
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

namespace {
// 仅缩放绘制内容，不挤动周围布局。验证与回弹同时进行。
class LoginButton final : public QPushButton
{
public:
    LoginButton(const QString &text, QWidget *parent) : QPushButton(text, parent)
    {
        setMinimumHeight(44);
        motion.setDuration(220);
        motion.setKeyValueAt(0, 1.0);
        motion.setKeyValueAt(0.23, 0.972);
        motion.setKeyValueAt(0.48, 0.972);
        motion.setKeyValueAt(1, 1.0);
        connect(&motion, &QVariantAnimation::valueChanged, this, [this] { update(); });
        connect(this, &QPushButton::clicked, this, [this] {
            motion.stop();
            motion.start();
        });
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QStylePainter painter(this);
        QStyleOptionButton opt;
        initStyleOption(&opt);
        if (motion.state() == QAbstractAnimation::Running) {
            const auto factor = motion.currentValue().toDouble();
            painter.translate(rect().center());
            painter.scale(factor, factor);
            painter.translate(-rect().center());
            if (motion.currentTime() < 106) opt.state |= QStyle::State_Sunken;
        }
        painter.drawControl(QStyle::CE_PushButton, opt);
    }
private:
    QVariantAnimation motion;
};
}

void LoginPage::refreshHospitals()
{
    const auto selected = m_hospitalBox->currentData();
    m_hospitalBox->clear();
    for (const auto &h : m_db->hospitals()) m_hospitalBox->addItem(h.second, h.first);
    m_hospitalBox->setCurrentIndex(qMax(0, m_hospitalBox->findData(selected)));
    m_idCardEdit->clear();
}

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

    auto *loginButton = new LoginButton(QStringLiteral("登录医生工作站"), tab);
    loginButton->setObjectName(QStringLiteral("primary"));
    loginButton->setAutoDefault(false);
    connect(loginButton, &QPushButton::clicked, this, &LoginPage::tryDoctorLogin);
    connect(m_passwordEdit, &QLineEdit::returnPressed, loginButton, &QPushButton::click);
    layout->addWidget(loginButton);

    auto *hint = new QLabel(
        QStringLiteral("请选择所属医院。管理员登录后可进入系统管理端。"),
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

    auto *enterButton = new LoginButton(QStringLiteral("进入填表"), tab);
    enterButton->setObjectName(QStringLiteral("primary"));
    enterButton->setAutoDefault(false);
    connect(enterButton, &QPushButton::clicked, this, &LoginPage::tryPatientLogin);
    connect(m_idCardEdit, &QLineEdit::returnPressed, enterButton, &QPushButton::click);
    layout->addWidget(enterButton);

    auto *note = new QLabel(
        QStringLiteral("进入后先看到本次随访需要填写的量表；每份量表开始前会询问由谁填写"
                       "（患者本人 / 家属知情者），请按实际情况选择。"),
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
    auto verify = m_db->loginCheck(hospitalCode, account, password, &user, &err);
    m_loggingIn = true;
    auto *button = m_passwordEdit->parentWidget()->findChild<QPushButton *>("primary");
    const auto original = button->text();
    button->setText("正在验证…");
    m_tabs->setEnabled(false);
    m_doctorError->hide();
    auto *watcher = new QFutureWatcher<bool>(this);
    connect(watcher, &QFutureWatcher<bool>::finished, this, [=, this] {
        watcher->deleteLater();
        m_loggingIn = false;
        m_tabs->setEnabled(true);
        button->setText(original);
        if (!watcher->result()) {
            const QString reason = err.isEmpty() ? "密码不正确。" : err;
            m_doctorError->setText(reason);
            m_doctorError->show();
            m_db->writeAudit("doctor", account, hospitalCode, "login_failed", "session", {}, reason);
            return;
        }
        m_db->writeAudit("doctor", account, hospitalCode, "login", "session", {}, user.displayName + " 登录成功");
        m_passwordEdit->clear();
        m_passwordEdit->clearFocus();
        emit doctorLoginSucceeded(user);
    });
    watcher->setFuture(QtConcurrent::run([verify] { return verify && verify(); }));
}

void LoginPage::tryPatientLogin()
{
    if (m_loggingIn || !m_db) {
        return;
    }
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
        m_db->writeAudit(QStringLiteral("patient"), QStringLiteral("未认证"), QString(),
                         QStringLiteral("login_failed"), QStringLiteral("patient"),
                         QString(), err);
        return;
    }
    m_patientError->setVisible(false);
    m_db->writeAudit(QStringLiteral("patient"), info.uuid, info.hospitalCode,
                     QStringLiteral("login"), QStringLiteral("patient"), info.uuid,
                     QStringLiteral("凭身份证号进入：%1").arg(info.name));
    m_idCardEdit->clear();
    // 成功后保留短暂的按压和回弹反馈，不阻塞事件循环。
    m_loggingIn = true;
    m_tabs->setEnabled(false);
    QTimer::singleShot(220, this, [this, info] {
        m_loggingIn = false;
        m_tabs->setEnabled(true);
        emit patientLoginSucceeded(info);
    });
}
