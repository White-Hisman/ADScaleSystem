#ifndef PATIENTSHELL_H
#define PATIENTSHELL_H

#include "DemoDb.h"
#include "ShellUtil.h"

#include <QHash>
#include <QListWidget>
#include <QStackedWidget>
#include <QWidget>

class QLabel;
class QPushButton;
class QTableWidget;

// 患者 / 家属填表端（B 风格，常规字号）：
// 凭身份证号进入 → 左侧三栏（个人信息 / 待填写量表 / 填写说明）
// → 选量表 → 选择实际填写人（患者本人 / 家属知情者）→ 字典驱动的表单 → 保存草稿 / 提交。
// 表单题项直接读主工程 resources/dict/fields.csv，提交走 IAssessmentService。
class PatientShell : public QWidget
{
    Q_OBJECT

public:
    explicit PatientShell(DemoDb *db, QWidget *parent = nullptr);

    void setPatient(const DemoDb::PatientInfo &info);
    void showPage(int index);   // 0 个人信息 1 待填写量表 2 填写说明
    void showStep(int step);    // 0 列表 1 选择填写人 2 表单
    void openTask(const QString &taskCode);
    // 只读查看一份已提交的答卷。
    void viewTask(const QString &taskCode);
    // 供截图：打开第一条待填任务。
    void openFirstPendingTask();

signals:
    void submitted(const QString &scaleTitle, const QString &respondent);

private:
    QWidget *buildInfoPage();
    QWidget *buildScalePage();
    QWidget *buildHelpPage();
    void rebuildInfo();
    void rebuildTaskTable();
    void openWhoStep();
    void openFormStep();
    void rebuildForm();
    void collectAnswers();
    void saveDraft();
    void submitForm();

    DemoDb *m_db = nullptr;
    DemoDb::PatientInfo m_info;
    QVector<DemoDb::FillCode> m_tasks;
    DemoDb::FillCode m_fc;

    QListWidget *m_nav = nullptr;
    QStackedWidget *m_pages = nullptr;
    QStackedWidget *m_steps = nullptr;

    QVector<DemoDb::DictField> m_fields;
    QHash<QString, QString> m_answers;   // fieldCode → 选项编码
    QHash<QString, QPushButton *> m_optionButtons;

    // 个人信息页
    QLabel *m_infoName = nullptr;
    QLabel *m_infoMeta = nullptr;
    QWidget *m_infoGrid = nullptr;

    // 待填写量表页
    QLabel *m_todoTitle = nullptr;
    QTableWidget *m_todoTable = nullptr;
    QLabel *m_doneTitle = nullptr;
    QTableWidget *m_doneTable = nullptr;

    // 步骤 1：选择填写人
    QLabel *m_whoTitle = nullptr;
    QLabel *m_whoHint = nullptr;
    QPushButton *m_selfButton = nullptr;
    QPushButton *m_familyButton = nullptr;

    // 步骤 2：表单
    QLabel *m_formTitle = nullptr;
    QLabel *m_formRespondent = nullptr;
    QWidget *m_formContent = nullptr;
};

#endif
