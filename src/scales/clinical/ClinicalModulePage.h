#pragma once

#include "ClinicalRecordStore.h"
#include "domain/domainmodels.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTabBar;
class QStackedWidget;
namespace clinical {
class GeneralInfoPage;
class ScaleFormWidget;
}

namespace ads {
class ModuleContext;

class ClinicalModulePage : public QWidget
{
    Q_OBJECT

public:
    explicit ClinicalModulePage(ModuleContext *context, QWidget *parent = nullptr);

private:
    struct Encounter {
        PatientRecord patient;
        VisitRecord visit;
    };

    void activatePatient(const QString &uuid);
    void refreshVisits();
    void openRecord();
    void save(bool submit);
    void showRecordStatus();
    void markDirty();
    bool confirmDiscard();
    void showMessage(const QString &text, bool error = false);

    ModuleContext *m_context;
    clinical::ClinicalRecordStore m_store;
    clinical::ClinicalRecordKey m_key;
    clinical::ClinicalRecord m_record;
    QList<Encounter> m_encounters;
    QString m_patientFilter;
    QString m_emptyReason;
    QPushButton *m_showAll;
    QComboBox *m_visit;
    QTabBar *m_tabs;
    QComboBox *m_slot;
    QComboBox *m_respondent;
    QLineEdit *m_operator;
    QLabel *m_assessorLabel;
    QLineEdit *m_assessor;
    QStackedWidget *m_pages;
    clinical::GeneralInfoPage *m_general;
    clinical::ScaleFormWidget *m_form = nullptr;
    QLabel *m_status;
    QLabel *m_progress;
    QPushButton *m_save;
    QPushButton *m_submit;
    bool m_dirty = false;
    bool m_loading = false;
    int m_visitIndex = -1;
    int m_tabIndex = 0;
    int m_slotIndex = 0;
};

} // namespace ads
