#ifndef ADS_DEMOSERVICES_H
#define ADS_DEMOSERVICES_H

#include "services/servicecontracts.h"

namespace ads {

// 阶段三演示实现：内存存储 + 虚构数据，未接入 SQLite。
// 真实实现由 C 提供并通过 ModuleContext 注册后即可覆盖这些服务。
class DemoHospitalService : public IHospitalService
{
    Q_OBJECT
public:
    explicit DemoHospitalService(QObject *parent = nullptr);

    QVector<HospitalRecord> listHospitals() const override;
    ServiceResult addHospital(const HospitalRecord &hospital) override;
    ServiceResult updateHospital(const HospitalRecord &hospital) override;
    ServiceResult removeHospital(const QString &id) override;

private:
    QVector<HospitalRecord> m_items;
};

class DemoVisitService : public IVisitService
{
    Q_OBJECT
public:
    explicit DemoVisitService(QObject *parent = nullptr);

    QVector<VisitRecord> listVisits(const QString &patientUuid = QString()) const override;
    ServiceResult addVisit(const VisitRecord &visit) override;
    ServiceResult updateVisit(const VisitRecord &visit) override;
    ServiceResult removeVisit(const QString &uuid) override;

private:
    QVector<VisitRecord> m_items;
};

class DemoPatientService : public IPatientService
{
    Q_OBJECT
public:
    explicit DemoPatientService(QObject *parent = nullptr);

    QVector<PatientRecord> listPatients() const override;
    ServiceResult addPatient(const PatientRecord &patient) override;
    ServiceResult updatePatient(const PatientRecord &patient) override;
    ServiceResult removePatient(const QString &uuid) override;

private:
    QVector<PatientRecord> m_items;
};

} // namespace ads

#endif // ADS_DEMOSERVICES_H
