#ifndef LOGINPAGE_H
#define LOGINPAGE_H

#include "DemoDb.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QTabWidget;

// 登录页（B 风格卡片）：
//   医生 = 医院 + 工号 + 密码，校验演示库 t_user（PBKDF2 派生值）；
//   患者/家属 = 身份证号，校验格式与校验位后按 id_card 查本地档案，不建账号。
class LoginPage : public QWidget
{
    Q_OBJECT

public:
    explicit LoginPage(DemoDb *db, QWidget *parent = nullptr);

    // 供截图：切到"患者 / 家属填表"页签。
    void showPatientTab();

signals:
    void doctorLoginSucceeded(const DemoDb::User &user);
    void patientLoginSucceeded(const DemoDb::PatientInfo &info);

private:
    QWidget *buildDoctorTab();
    QWidget *buildPatientTab();
    void tryDoctorLogin();
    void tryPatientLogin();

    DemoDb *m_db = nullptr;
    QTabWidget *m_tabs = nullptr;
    QComboBox *m_hospitalBox = nullptr;
    QLineEdit *m_accountEdit = nullptr;
    QLineEdit *m_passwordEdit = nullptr;
    QLabel *m_doctorError = nullptr;
    QLineEdit *m_idCardEdit = nullptr;
    QLabel *m_patientError = nullptr;
};

#endif
