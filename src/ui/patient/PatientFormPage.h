#ifndef PATIENTFORMPAGE_H
#define PATIENTFORMPAGE_H

#include "Patient.h"

#include <QWidget>

class FormField;
class PatientServiceAdapter;
class PageHeader;
class SectionCard;

class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPlainTextEdit;

class PatientFormPage : public QWidget
{
    Q_OBJECT

public:
    explicit PatientFormPage(PatientServiceAdapter *store, QWidget *parent = nullptr);

    // 建档医院候选：由患者模块从 IHospitalService 取，界面只负责选择。
    // 传空列表时表单进入「未配置医院」状态，保存被拦截并给出原因。
    void setHospitals(const QVector<HospitalOption> &hospitals);
    int hospitalCount() const;
    QString currentHospitalId() const;

    void startCreate();
    void startEdit(const QString &code);
    int validate();
    void submit();

signals:
    void saved(const QString &code);
    void cancelled();

private:
    void buildUi();
    QWidget *buildFormColumn();
    QWidget *buildAssistColumn();
    void loadFrom(const Patient &value);
    Patient collect() const;
    void clearErrors();
    void rebuildHospitalCombo(const QString &keepId);
    QString hospitalDisplayName(const QString &hospitalId) const;

    PatientServiceAdapter *m_repo = nullptr;
    QVector<HospitalOption> m_hospitals;
    PageHeader *m_header = nullptr;
    QLabel *m_codeValue = nullptr;
    QLabel *m_summary = nullptr;

    QLineEdit *m_name = nullptr;
    QComboBox *m_gender = nullptr;
    QDateEdit *m_birth = nullptr;
    QLineEdit *m_idCard = nullptr;
    QComboBox *m_education = nullptr;
    QLineEdit *m_occupation = nullptr;

    QLineEdit *m_phone = nullptr;
    QLineEdit *m_address = nullptr;
    QLineEdit *m_contactName = nullptr;
    QComboBox *m_relation = nullptr;
    QLineEdit *m_contactPhone = nullptr;

    QComboBox *m_hospital = nullptr;
    QDateEdit *m_createdAt = nullptr;
    QComboBox *m_status = nullptr;
    QPlainTextEdit *m_note = nullptr;

    FormField *m_nameField = nullptr;
    FormField *m_genderField = nullptr;
    FormField *m_birthField = nullptr;
    FormField *m_idCardField = nullptr;
    FormField *m_phoneField = nullptr;
    FormField *m_contactField = nullptr;
    FormField *m_relationField = nullptr;
    FormField *m_contactPhoneField = nullptr;
    FormField *m_hospitalField = nullptr;
    FormField *m_createdField = nullptr;

    bool m_editMode = false;
    QString m_code;
};

#endif
