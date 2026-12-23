#ifndef PATIENTDETAILPAGE_H
#define PATIENTDETAILPAGE_H

#include <QWidget>

class PageHeader;
class PatientStore;
class SectionCard;
class StatusBadge;

class QLabel;
class QProgressBar;
class QVBoxLayout;

class PatientDetailPage : public QWidget
{
    Q_OBJECT

public:
    explicit PatientDetailPage(PatientStore *store, QWidget *parent = nullptr);

    void showPatient(const QString &code);
    QString currentCode() const;

signals:
    void editRequested(const QString &code);
    void backRequested();

private:
    void buildUi();
    QWidget *buildMainColumn();
    QWidget *buildAssistColumn();

    PatientStore *m_store = nullptr;
    QString m_code;
    PageHeader *m_header = nullptr;
    StatusBadge *m_badge = nullptr;
    QVBoxLayout *m_infoBody = nullptr;
    QVBoxLayout *m_timelineBody = nullptr;
    QProgressBar *m_progress = nullptr;
    QLabel *m_progressText = nullptr;
    QLabel *m_hintLabel = nullptr;
};

#endif
