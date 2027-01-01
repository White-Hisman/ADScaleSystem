#pragma once

#include "RoleDb.h"
#include <QDialog>

class PagedFormView;
class QComboBox;
class QLabel;

// 医生和患者共用字段控件，身份与写入权限由当前登录会话决定。
class ScaleFormDialog : public QDialog
{
    Q_OBJECT
public:
    ScaleFormDialog(RoleDb *db, const RoleDb::FillCode &task, const QString &operatorId,
                    QWidget *parent = nullptr);
    void reject() override;

private:
    bool persist(bool submit);
    RoleDb *m_db;
    RoleDb::FillCode m_task;
    PagedFormView *m_form;
    QComboBox *m_source;
    QComboBox *m_relation;
    QLabel *m_feedback;
    bool m_dirty = false;
};
