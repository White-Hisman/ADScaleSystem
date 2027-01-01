#ifndef ROLEWINDOW_H
#define ROLEWINDOW_H

#include "RoleDb.h"

#include <QWidget>

class QFrame;
class QLabel;
class QPushButton;
class QStackedWidget;

namespace ads {
class ModuleContext;
class ModuleRegistry;
}

class LoginPage;
class AdminShell;
class DoctorShell;
class PatientShell;

// 角色窗口：登录页 → 系统管理端 / 医生工作站 / 患者填表端。
//
// 登录是强制的：启动后一律先显示登录页，没有跳过入口。
//   - role = admin 登录成功后进入 AdminShell（医院与医生账号管理），
//     可一键切换到医生工作站；
//   - role = doctor 登录成功后进入 DoctorShell，
//     并把注册表里量表分类的模块（D / E）追加到导航末尾；
//   - 患者 / 家属凭身份证号进入 PatientShell。
class RoleWindow : public QWidget
{
    Q_OBJECT

public:
    RoleWindow(RoleDb *db, ads::ModuleContext *context, ads::ModuleRegistry *registry,
               QWidget *parent = nullptr);

    // 当前登录身份；未登录时 role 为空。
    QString currentRole() const { return m_role; }

signals:
    // 退出登录回到登录页后发出。
    void loggedOut();

private slots:
    void enterDoctor(const RoleDb::User &user);
    void enterPatient(const RoleDb::PatientInfo &info);
    void enterAdminConsole();
    void enterDoctorConsole(const RoleDb::User &user);
    void confirmLogout();
    void toggleTheme();

private:
    bool confirmExitForms();
    void closeEvent(QCloseEvent *event) override;
    void showLogin();
    void appendScaleModules(DoctorShell *shell);

    RoleDb *m_db = nullptr;
    ads::ModuleContext *m_context = nullptr;
    ads::ModuleRegistry *m_registry = nullptr;
    QString m_role;   // admin / doctor / patient
    RoleDb::User m_currentUser;

    QFrame *m_topBar = nullptr;
    QLabel *m_topTitle = nullptr;
    QLabel *m_identityChip = nullptr;
    QPushButton *m_adminButton = nullptr;
    QPushButton *m_themeButton = nullptr;
    QPushButton *m_logoutButton = nullptr;
    QStackedWidget *m_stack = nullptr;
    LoginPage *m_loginPage = nullptr;
    AdminShell *m_adminShell = nullptr;
    DoctorShell *m_doctorShell = nullptr;
    PatientShell *m_patientShell = nullptr;
};

#endif // ROLEWINDOW_H
