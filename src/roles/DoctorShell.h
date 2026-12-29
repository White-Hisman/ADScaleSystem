#ifndef DOCTORSHELL_H
#define DOCTORSHELL_H

#include "RoleDb.h"
#include "ShellUtil.h"

#include <QListWidget>
#include <QStackedWidget>
#include <QWidget>

class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;

// 医生工作站（B 风格：深蓝侧栏 + 内容区），全部数据来自真实 SQLite。
// 页面：工作台 / 患者管理 / 随访管理 / 待填任务 / 答卷查询 / 统计 / 医院管理 /
//       账号与审计 / 数据合并 / 系统设置。
class DoctorShell : public QWidget
{
    Q_OBJECT

public:
    explicit DoctorShell(RoleDb *db, const RoleDb::User &user, QWidget *parent = nullptr);

    void showPage(int index);
    int pageCount() const { return m_pages->count(); }
    void refresh();

    // 追加一个外部模块页面（用于挂载 D / E 的量表模块）。
    // 追加的页面排在 A 自己的 10 页之后，导航顺序稳定。
    void addModulePage(const QString &title, QWidget *page);

private:
    QWidget *buildWorkbenchPage();
    QWidget *buildPatientsPage();
    QWidget *buildVisitsPage();
    QWidget *buildTaskPage();
    QWidget *buildQueryPage();
    QWidget *buildStatPage();
    QWidget *buildHospitalPage();
    QWidget *buildAccountAuditPage();
    QWidget *buildMergePage();
    QWidget *buildSettingsPage();

    void reloadWorkbench();
    void reloadPatients();
    void reloadVisits();
    void reloadTasks();
    void reloadQuery();
    void reloadStats();
    void reloadHospitals();
    void reloadAccountsAndAudit();
    void reloadSettings();

    void createPatient();
    void createVisit();
    void createTask();
    void createHospital();
    QWidget *makeTaskActions(QTableWidget *table, const RoleDb::FillCode &task, bool allowFill);
    void openResponse(const RoleDb::FillCode &task);
    void openScaleForm(const RoleDb::FillCode &task);
    void runMerge();
    void backupDatabase();

    RoleDb *m_db = nullptr;
    RoleDb::User m_user;
    QListWidget *m_nav = nullptr;
    QStackedWidget *m_pages = nullptr;
    QVector<RoleDb::FillCode> m_tasks;

    // 工作台
    QLabel *m_statPatients = nullptr;
    QLabel *m_statVisits = nullptr;
    QLabel *m_statDrafts = nullptr;
    QLabel *m_statSubmitted = nullptr;
    QTableWidget *m_todoTable = nullptr;

    // 患者管理
    QTableWidget *m_patientTable = nullptr;
    QLineEdit *m_patientNameEdit = nullptr;
    QComboBox *m_patientGenderBox = nullptr;
    QDateEdit *m_patientBirthEdit = nullptr;
    QLineEdit *m_patientIdCardEdit = nullptr;
    QLineEdit *m_patientPhoneEdit = nullptr;
    QLabel *m_patientResult = nullptr;

    // 随访管理
    QTableWidget *m_visitTable = nullptr;
    QComboBox *m_visitPatientBox = nullptr;
    QDateEdit *m_visitDateEdit = nullptr;
    QComboBox *m_visitTypeBox = nullptr;
    QLabel *m_visitResult = nullptr;

    // 待填任务
    QComboBox *m_taskPatientBox = nullptr;
    QComboBox *m_taskScaleBox = nullptr;
    QComboBox *m_taskHintBox = nullptr;
    QLabel *m_taskResult = nullptr;
    QTableWidget *m_taskTable = nullptr;

    // 答卷查询
    QComboBox *m_queryPatientBox = nullptr;
    QComboBox *m_queryStateBox = nullptr;
    QTableWidget *m_queryTable = nullptr;

    // 统计
    QTableWidget *m_statScaleTable = nullptr;
    QTableWidget *m_statRespondentTable = nullptr;

    // 医院管理
    QTableWidget *m_hospitalTable = nullptr;
    QLineEdit *m_hospitalCodeEdit = nullptr;
    QLineEdit *m_hospitalNameEdit = nullptr;
    QLineEdit *m_hospitalAddressEdit = nullptr;
    QLabel *m_hospitalResult = nullptr;

    // 账号与审计
    QTableWidget *m_userTable = nullptr;
    QTableWidget *m_auditTable = nullptr;

    // 数据合并
    QPlainTextEdit *m_mergeReport = nullptr;
    QLabel *m_mergeStatus = nullptr;
    QString m_externalDbPath;

    // 系统设置
    QLabel *m_settingsInfo = nullptr;
    QLabel *m_backupResult = nullptr;
    QTableWidget *m_settingsTable = nullptr;
};

#endif
