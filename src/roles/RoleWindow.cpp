#include <QCloseEvent>
#include "RoleWindow.h"

#include "AdminShell.h"
#include "DoctorShell.h"
#include "LoginPage.h"
#include "PatientShell.h"
#include "ShellUtil.h"
#include "ThemeEngine.h"

#include "app/imodule.h"
#include "app/modulecontext.h"
#include "app/moduleregistry.h"
#include "common/apptypes.h"

#include <QApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace {

// 身份证号脱敏显示：保留前 6 位与后 4 位。
QString maskIdCard(const QString &idCard)
{
    if (idCard.size() < 10) {
        return idCard;
    }
    return idCard.left(6) + QStringLiteral("********") + idCard.right(4);
}

} // namespace

RoleWindow::RoleWindow(RoleDb *db, ads::ModuleContext *context, ads::ModuleRegistry *registry,
                       QWidget *parent)
    : QWidget(parent)
    , m_db(db)
    , m_context(context)
    , m_registry(registry)
{
    setObjectName(QStringLiteral("contentArea"));
    setWindowTitle(QStringLiteral("认知障碍评估工作站"));
    resize(1280, 800);
    setMinimumSize(1024, 660);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // 白色顶栏（B 的 QFrame#topBar）
    m_topBar = new QFrame(this);
    m_topBar->setObjectName(QStringLiteral("topBar"));
    m_topBar->setFixedHeight(56);
    auto *topLayout = new QHBoxLayout(m_topBar);
    topLayout->setContentsMargins(20, 0, 20, 0);
    m_topTitle = new QLabel(QStringLiteral("认知障碍评估工作站"), m_topBar);
    m_topTitle->setObjectName(QStringLiteral("pageTitle"));
    topLayout->addWidget(m_topTitle);
    topLayout->addStretch(1);

    m_identityChip = new QLabel(m_topBar);
    m_identityChip->setObjectName(QStringLiteral("typeBadge"));
    topLayout->addWidget(m_identityChip);

    m_adminButton = new QPushButton(QStringLiteral("管理端"), m_topBar);
    m_adminButton->setProperty("compact", true);
    m_adminButton->setVisible(false);
    m_adminButton->setToolTip(QStringLiteral("切换到医院与医生账号管理端"));
    connect(m_adminButton, &QPushButton::clicked, this, &RoleWindow::enterAdminConsole);
    topLayout->addWidget(m_adminButton);

    m_themeButton = new QPushButton(QStringLiteral("深色"), m_topBar);
    m_themeButton->setProperty("compact", true);
    m_themeButton->setToolTip(QStringLiteral("切换浅色 / 深色主题"));
    connect(m_themeButton, &QPushButton::clicked, this, &RoleWindow::toggleTheme);
    topLayout->addWidget(m_themeButton);

    m_logoutButton = new QPushButton(QStringLiteral("退出登录"), m_topBar);
    m_logoutButton->setProperty("compact", true);
    connect(m_logoutButton, &QPushButton::clicked, this, &RoleWindow::confirmLogout);
    topLayout->addWidget(m_logoutButton);
    rootLayout->addWidget(m_topBar);

    m_stack = new QStackedWidget(this);
    m_stack->setObjectName(QStringLiteral("contentArea"));
    rootLayout->addWidget(m_stack, 1);

    m_loginPage = new LoginPage(m_db, this);
    connect(m_loginPage, &LoginPage::doctorLoginSucceeded, this, &RoleWindow::enterDoctor);
    connect(m_loginPage, &LoginPage::patientLoginSucceeded, this, &RoleWindow::enterPatient);
    m_stack->addWidget(m_loginPage);

    showLogin();
}

void RoleWindow::showLogin()
{
    m_db->endSession();
    m_loginPage->refreshHospitals();
    if (m_context) {
        m_context->setCurrentPatientUuid({});
        m_context->setProperty("staffHospital", {});
        m_context->setProperty("staffAccount", {});
    }
    m_role.clear();
    m_currentUser = RoleDb::User();
    m_adminButton->setVisible(false);
    m_topBar->setVisible(false);
    m_stack->setCurrentWidget(m_loginPage);
    setWindowTitle(QStringLiteral("登录 — 认知障碍评估工作站"));
}

void RoleWindow::enterDoctor(const RoleDb::User &user)
{
    m_db->beginStaffSession(user);
    if (m_context) {
        m_context->setProperty("staffHospital", user.hospitalCode);
        m_context->setProperty("staffAccount", user.account);
    }
    m_currentUser = user;
    if (user.role == QStringLiteral("admin")) {
        enterAdminConsole();
    } else {
        enterDoctorConsole(user);
    }
}

void RoleWindow::enterAdminConsole()
{
    if (!m_db->isAdmin() || !confirmExitForms()) return;
    if (m_adminShell) {
        m_stack->removeWidget(m_adminShell);
        delete m_adminShell;
        m_adminShell = nullptr;
    }
    m_adminShell = new AdminShell(m_db, m_currentUser, this);
    connect(m_adminShell, &AdminShell::openDoctorRequested, this, [this] {
        enterDoctorConsole(m_currentUser);
    });
    m_stack->addWidget(m_adminShell);

    m_role = QStringLiteral("admin");
    m_topBar->setVisible(true);
    m_topTitle->setText(QStringLiteral("系统管理端 · %1").arg(m_currentUser.hospitalName));
    m_identityChip->setText(
        QStringLiteral("管理员 · %1（%2）").arg(m_currentUser.displayName, m_currentUser.account));
    m_adminButton->setVisible(false);
    m_stack->setCurrentWidget(m_adminShell);
    setWindowTitle(QStringLiteral("系统管理端 — 认知障碍评估工作站"));
}

void RoleWindow::enterDoctorConsole(const RoleDb::User &user)
{
    if (m_doctorShell) {
        m_stack->removeWidget(m_doctorShell);
        delete m_doctorShell;
        m_doctorShell = nullptr;
    }
    m_doctorShell = new DoctorShell(m_db, user, this);
    appendScaleModules(m_doctorShell);
    m_stack->addWidget(m_doctorShell);

    m_role = QStringLiteral("doctor");
    m_topBar->setVisible(true);
    m_topTitle->setText(QStringLiteral("认知障碍评估工作站 · %1").arg(user.hospitalName));
    m_identityChip->setText(QStringLiteral("%1 · %2（%3）")
                                .arg(user.role == QStringLiteral("admin")
                                         ? QStringLiteral("管理员")
                                         : QStringLiteral("医生"),
                                     user.displayName, user.account));
    m_adminButton->setVisible(user.role == QStringLiteral("admin"));
    m_stack->setCurrentWidget(m_doctorShell);
    setWindowTitle(QStringLiteral("医生工作站 — 认知障碍评估工作站"));
}

void RoleWindow::enterPatient(const RoleDb::PatientInfo &info)
{
    m_db->beginPatientSession(info);
    if (!m_patientShell) {
        m_patientShell = new PatientShell(m_db, this);
        m_stack->addWidget(m_patientShell);
    }
    m_patientShell->setPatient(info);

    m_role = QStringLiteral("patient");
    m_topBar->setVisible(true);
    m_topTitle->setText(QStringLiteral("认知障碍评估工作站 · %1").arg(info.hospitalName));
    m_identityChip->setText(QStringLiteral("患者 · %1（%2）").arg(info.name, maskIdCard(info.idCard)));
    m_stack->setCurrentWidget(m_patientShell);
    setWindowTitle(QStringLiteral("患者 / 家属填表 — 认知障碍评估工作站"));
}

void RoleWindow::appendScaleModules(DoctorShell *shell)
{
    if (!shell || !m_registry || !m_context) {
        return;
    }
    // 只挂量表分类的模块（D 的临床资料与量表、E 的神经心理量表）。
    // 患者管理、查询统计等由 A 的 DoctorShell 自己的页面提供，不重复挂载。
    const QVector<ads::IModule *> modules =
        m_registry->modulesInCategory(ads::ModuleCategory::Scale);
    for (ads::IModule *module : modules) {
        if (!module) {
            continue;
        }
        QWidget *page = module->createWidget(m_context, shell);
        if (page) {
            shell->addModulePage(module->title(), page);
        }
    }
}

bool RoleWindow::confirmExitForms()
{
    if (!m_doctorShell || m_stack->currentWidget() != m_doctorShell) return true;
    return m_doctorShell->confirmExitForms();
}

void RoleWindow::closeEvent(QCloseEvent *event)
{
    if (confirmExitForms()) event->accept();
    else event->ignore();
}

void RoleWindow::confirmLogout()
{
    const bool isPatient = m_stack->currentWidget() == m_patientShell && m_patientShell;
    const QString detail = isPatient
        ? QStringLiteral("当前正在填表，未保存的作答会丢失。\n已保存的草稿不受影响，凭同一身份证号可继续填写。")
        : QStringLiteral("未提交的草稿会保留在本地，下次登录后可继续填写。");

    const auto answer = QMessageBox::question(
        this, QStringLiteral("确认退出登录"),
        QStringLiteral("%1\n\n确定要退出当前账号吗？").arg(detail),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }
    if (!confirmExitForms()) return;
    showLogin();
    emit loggedOut();
}

void RoleWindow::toggleTheme()
{
    const bool toDark = theme::currentMode() == theme::Mode::Light;
    theme::apply(qApp, toDark ? theme::Mode::Dark : theme::Mode::Light);
    m_themeButton->setText(toDark ? QStringLiteral("浅色") : QStringLiteral("深色"));
}
