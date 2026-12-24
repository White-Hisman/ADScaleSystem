#ifndef PATIENTLISTPAGE_H
#define PATIENTLISTPAGE_H

#include "Patient.h"

#include <QWidget>

class PatientServiceAdapter;
class Pager;

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

class PatientListPage : public QWidget
{
    Q_OBJECT

public:
    explicit PatientListPage(PatientServiceAdapter *store, QWidget *parent = nullptr);

    void refresh();

signals:
    void addRequested();
    void editRequested(const QString &code);
    void detailRequested(const QString &code);

private:
    void buildUi();
    void applyFilter();
    void fillTable();
    void openSelected();
    QString selectedCode() const;

    PatientServiceAdapter *m_repo = nullptr;
    QLineEdit *m_keyword = nullptr;
    QComboBox *m_gender = nullptr;
    QComboBox *m_status = nullptr;
    QCheckBox *m_desensitize = nullptr;
    QTableWidget *m_table = nullptr;
    QLabel *m_empty = nullptr;
    Pager *m_pager = nullptr;
    QLabel *m_subtitle = nullptr;
    QPushButton *m_editButton = nullptr;
    QVector<Patient> m_filtered;
    int m_page = 1;
};

#endif
