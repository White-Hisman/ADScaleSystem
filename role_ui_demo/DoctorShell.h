#ifndef DOCTORSHELL_H
#define DOCTORSHELL_H

#include "DemoDb.h"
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

// 医生工作站（B 风格：深蓝侧栏 + 内容区），全部数据来自演示库（真实 SQLite）。
// 页面：工作台 / 患者管理 / 随访管理 / 待填任务 / 答卷查询 / 统计 / 医院管理 /
//       账号与审计 / 数据合并 / 系统设置。
class DoctorShell : public QWidget
{
    Q_OBJECT

public:
    explicit DoctorShell(DemoDb *db, const DemoDb::User &user, QWidget *parent = nullptr);

    void showPage(int index);
    int pageCount() const { return m_pages->count(); }
    void refresh();

    // 供截图：执行一次合并并展示报告。
    void runMergeForDemo();
    // 供截图：打开某份答卷的查看对话框（不阻塞）。
    void openResponseForDemo();
    // 供截图：展开患者出生日期的日历弹窗，返回弹窗对象供单独截图（不阻塞）。
    QWidget *openBirthCalendarForDemo();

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
    void openResponse(const DemoDb::FillCode &task);
    void openScaleForm(const DemoDb::FillCode &task);
    void backupDatabase();

    DemoDb *m_db = nullptr;
    DemoDb::User m_user;
    QListWidget *m_nav = nullptr;
    QStackedWidget *m_pages = nullptr;
    QVector<DemoDb::FillCode> m_tasks;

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
