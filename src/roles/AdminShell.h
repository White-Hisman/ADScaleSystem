#ifndef ADMINSHELL_H
#define ADMINSHELL_H

#include "ResultExchange.h"
#include "RoleDb.h"
#include "ShellUtil.h"

#include <QListWidget>
#include <QStackedWidget>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;

// 系统管理端（B 风格：深蓝侧栏 + 白顶栏），专门管理医院与医生账号。
// 只由 role = admin 的账号进入；与医生工作站之间可一键切换。
// 页面：医院管理 / 医生账号 / 审计日志 / 数据交换，侧栏底部为「进入医生工作站 →」。
class AdminShell : public QWidget
{
    Q_OBJECT

public:
    explicit AdminShell(RoleDb *db, const RoleDb::User &user, QWidget *parent = nullptr);

    void showPage(int index);
    int pageCount() const { return m_pages->count(); }
    void refresh();

signals:
    // 请求切换到医生工作站（保留当前登录身份）。
    void openDoctorRequested();

private:
    QWidget *buildHospitalPage();
    QWidget *buildUserPage();
    QWidget *buildAuditPage();
    QWidget *buildExchangePage();

    void reloadHospitals();
    void reloadUsers();
    void reloadAudit();
    void reloadExchange();

    void exportExchange(bool onlySelected);
    void importExchange();
    void verifyExchange();
    void viewExchangeDetail();
    void summarizeExchange();
    void loadDemoData();

    void submitHospital();
    void beginEditHospital(const QString &code);
    void removeHospital(const QString &code);
    void cancelHospitalEdit();

    void submitUser();
    void beginEditUser(const QString &hospitalCode, const QString &account);
    void resetUserPassword(const QString &hospitalCode, const QString &account);
    void toggleUserActive(const QString &hospitalCode, const QString &account, bool active);
    void removeUser(const QString &hospitalCode, const QString &account);
    void cancelUserEdit();

    RoleDb *m_db = nullptr;
    RoleDb::User m_user;
    QListWidget *m_nav = nullptr;
    QStackedWidget *m_pages = nullptr;

    // 医院管理
    QTableWidget *m_hospitalTable = nullptr;
    QLineEdit *m_hospitalCodeEdit = nullptr;
    QLineEdit *m_hospitalNameEdit = nullptr;
    QLineEdit *m_hospitalAddressEdit = nullptr;
    QLineEdit *m_hospitalContactEdit = nullptr;
    QLineEdit *m_hospitalPhoneEdit = nullptr;
    QPushButton *m_hospitalSubmitButton = nullptr;
    QPushButton *m_hospitalCancelButton = nullptr;
    QLabel *m_hospitalResult = nullptr;
    QLabel *m_demoSeedLabel = nullptr;
    QString m_editingHospitalCode;

    // 医生账号
    QTableWidget *m_userTable = nullptr;
    QComboBox *m_userHospitalBox = nullptr;
    QComboBox *m_userRoleBox = nullptr;
    QLineEdit *m_userAccountEdit = nullptr;
    QLineEdit *m_userNameEdit = nullptr;
    QLineEdit *m_userPasswordEdit = nullptr;
    QPushButton *m_userSubmitButton = nullptr;
    QPushButton *m_userCancelButton = nullptr;
    QLabel *m_userResult = nullptr;
    QString m_editingHospitalCodeForUser;
    QString m_editingAccount;

    // 审计日志
    QTableWidget *m_auditTable = nullptr;

    // v1.0.0 统一结果库数据交换
    QTableWidget *m_exchangeTable = nullptr;
    QPlainTextEdit *m_exchangeResult = nullptr;
};

#endif // ADMINSHELL_H
