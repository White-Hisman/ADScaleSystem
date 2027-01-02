#ifndef LOGINPAGE_H
#define LOGINPAGE_H

#include "RoleDb.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QTabWidget;

// 登录页（B 风格卡片）：
//   医生 = 医院 + 工号 + 密码，校验 t_user（PBKDF2 派生值）；
//   患者/家属 = 身份证号，校验格式与校验位后按 id_card 查本地档案，不建账号。
class LoginPage : public QWidget
{
    Q_OBJECT

public:
    explicit LoginPage(RoleDb *db, QWidget *parent = nullptr);
    void refreshHospitals();

signals:
    void doctorLoginSucceeded(const RoleDb::User &user);
    void patientLoginSucceeded(const RoleDb::PatientInfo &info);

private:
    QWidget *buildDoctorTab();
    QWidget *buildPatientTab();
    void tryDoctorLogin();
    void tryPatientLogin();

    RoleDb *m_db = nullptr;
    QTabWidget *m_tabs = nullptr;
    QComboBox *m_hospitalBox = nullptr;
    QLineEdit *m_accountEdit = nullptr;
    QLineEdit *m_passwordEdit = nullptr;
    QLabel *m_doctorError = nullptr;
    QLineEdit *m_idCardEdit = nullptr;
    QLabel *m_patientError = nullptr;
    bool m_loggingIn = false;   // 防止 returnPressed 与按钮点击重复触发登录
};

#endif
