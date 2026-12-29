#ifndef SCALEFORMDIALOG_H
#define SCALEFORMDIALOG_H

#include "DemoDb.h"

#include <QDialog>
#include <QHash>

class QButtonGroup;
class QLabel;
class QPushButton;
class QVBoxLayout;
class QWidget;

// 医生评定录入：字典驱动的表单，保存草稿 / 提交。
// 题目直接读主工程 resources/dict/fields.csv，提交走 IAssessmentService。
class ScaleFormDialog : public QDialog
{
    Q_OBJECT

public:
    ScaleFormDialog(DemoDb *db, const DemoDb::FillCode &task, const QString &operatorId,
                    QWidget *parent = nullptr);

signals:
    void saved();

private:
    void rebuildForm();
    void collectAnswers();
    void saveDraft();
    void submitForm();

    DemoDb *m_db = nullptr;
    DemoDb::FillCode m_task;
    QString m_operatorId;
    QVector<DemoDb::DictField> m_fields;
    QHash<QString, QString> m_answers;
    QHash<QString, QPushButton *> m_optionButtons;
    QLabel *m_headLabel = nullptr;
    QWidget *m_formContent = nullptr;
};

#endif
