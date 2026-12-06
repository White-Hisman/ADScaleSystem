#ifndef PATIENTSTORE_H
#define PATIENTSTORE_H

#include "Patient.h"

#include <QString>
#include <QVector>

class PatientStore
{
public:
    PatientStore();

    const QVector<Patient> &all() const;
    int count() const;
    int activeCount() const;

    bool contains(const QString &code) const;
    Patient get(const QString &code) const;
    QString nextCode() const;

    void add(Patient value);
    bool update(const Patient &value);
    bool remove(const QString &code);

    QVector<Patient> query(const PatientQuery &condition) const;

private:
    void seed();
    int indexOf(const QString &code) const;

    QVector<Patient> m_items;
};

#endif
