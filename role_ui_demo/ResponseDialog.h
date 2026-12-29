#ifndef RESPONSEDIALOG_H
#define RESPONSEDIALOG_H

#include "DemoDb.h"

#include <QDialog>

class QLabel;
class QTableWidget;

// 医生"查看答卷"：显示一份答卷的题目、答案、答案提供者与提交信息。
class ResponseDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ResponseDialog(DemoDb *db, const DemoDb::FillCode &task, QWidget *parent = nullptr);

private:
    DemoDb *m_db = nullptr;
    QLabel *m_headLabel = nullptr;
    QLabel *m_metaLabel = nullptr;
    QTableWidget *m_table = nullptr;
};

#endif
