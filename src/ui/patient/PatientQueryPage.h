#ifndef PATIENTQUERYPAGE_H
#define PATIENTQUERYPAGE_H

#include "Patient.h"

#include <QWidget>

class PatientServiceAdapter;
class SectionCard;

class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QTableWidget;

class PatientQueryPage : public QWidget
{
    Q_OBJECT

public:
    explicit PatientQueryPage(PatientServiceAdapter *store, QWidget *parent = nullptr);

    void refresh();

signals:
    void detailRequested(const QString &code);

private:
    void buildUi();
    QWidget *buildStatCard(const QString &caption, QLabel **valueLabel, QWidget *parent);
    void runQuery();
    void reset();
    void fillTable();

    PatientServiceAdapter *m_repo = nullptr;
    QLineEdit *m_keyword = nullptr;
    QComboBox *m_gender = nullptr;
    QComboBox *m_ageGroup = nullptr;
    QComboBox *m_status = nullptr;
    QLineEdit *m_fromText = nullptr;
    QLineEdit *m_toText = nullptr;
    QTableWidget *m_table = nullptr;
    QLabel *m_empty = nullptr;
    QLabel *m_totalValue = nullptr;
    QLabel *m_activeValue = nullptr;
    QLabel *m_ageValue = nullptr;
    QLabel *m_doneValue = nullptr;
    QVector<Patient> m_result;
};

#endif
