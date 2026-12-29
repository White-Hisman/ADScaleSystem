#ifndef PATIENTDETAILPAGE_H
#define PATIENTDETAILPAGE_H

#include <QWidget>

class PageHeader;
class PatientServiceAdapter;
class SectionCard;
class StatusBadge;

class QLabel;
class QProgressBar;
class QPushButton;
class QVBoxLayout;

class PatientDetailPage : public QWidget
{
    Q_OBJECT

public:
    explicit PatientDetailPage(PatientServiceAdapter *store, QWidget *parent = nullptr);

    void showPatient(const QString &code);
    QString currentCode() const;
    QString currentUuid() const;
    // 在「操作提示」卡片里给出即时反馈（例如独立演示壳无法跳转）。
    void notify(const QString &text);

signals:
    void editRequested(const QString &code);
    void removedRequested();
    void backRequested();
    // 跳转量表录入：带 PatientRecord::uuid（与 AssessmentSession::patientId 等价）。
    void openScaleRequested(const QString &patientUuid);

private:
    void buildUi();
    QWidget *buildMainColumn();
    QWidget *buildAssistColumn();
    void doRemove();

    PatientServiceAdapter *m_repo = nullptr;
    QString m_code;
    QString m_uuid;
    PageHeader *m_header = nullptr;
    StatusBadge *m_badge = nullptr;
    QPushButton *m_scaleButton = nullptr;
    QPushButton *m_removeButton = nullptr;
    bool m_confirmingRemove = false;
    QVBoxLayout *m_infoBody = nullptr;
    QVBoxLayout *m_timelineBody = nullptr;
    QProgressBar *m_progress = nullptr;
    QLabel *m_progressText = nullptr;
    QLabel *m_hintLabel = nullptr;
    QLabel *m_scaleHint = nullptr;
};

#endif
