#ifndef ADS_SERVICECONTRACTS_H
#define ADS_SERVICECONTRACTS_H

// 跨模块服务契约（接口说明的代码形式）。
// 约定：
//   1. 各负责人只依赖本头文件中的抽象接口，不直接 include 其他成员的实现头文件。
//   2. 服务由应用启动时通过 ModuleContext::registerService() 注册，按接口名取用。
//   3. 阶段三仅定义接口；真实实现由 B/C/D/E 在后续阶段提供。
//      框架内注册的是演示实现（Demo*），数据为虚构数据，且明确标注未完成。

#include "domain/domainmodels.h"

#include <QObject>
#include <QString>
#include <QVector>

namespace ads {

// 通用操作结果，避免用异常跨模块传递错误。
struct ServiceResult
{
    bool ok = false;
    QString message;
    QString id; // 新建记录时返回全局 ID

    static ServiceResult success(const QString &id = QString(), const QString &message = QString())
    {
        ServiceResult r;
        r.ok = true;
        r.id = id;
        r.message = message;
        return r;
    }

    static ServiceResult failure(const QString &message)
    {
        ServiceResult r;
        r.ok = false;
        r.message = message;
        return r;
    }
};

// 医院数据服务（A 负责）。
class IHospitalService : public QObject
{
    Q_OBJECT
public:
    explicit IHospitalService(QObject *parent = nullptr) : QObject(parent) {}
    ~IHospitalService() override = default;

    virtual QVector<HospitalRecord> listHospitals() const = 0;
    virtual ServiceResult addHospital(const HospitalRecord &hospital) = 0;
    virtual ServiceResult updateHospital(const HospitalRecord &hospital) = 0;
    virtual ServiceResult removeHospital(const QString &id) = 0;
};

// 随访数据服务（A 负责，依赖 C 的数据访问实现持久化）。
class IVisitService : public QObject
{
    Q_OBJECT
public:
    explicit IVisitService(QObject *parent = nullptr) : QObject(parent) {}
    ~IVisitService() override = default;

    virtual QVector<VisitRecord> listVisits(const QString &patientUuid = QString()) const = 0;
    virtual ServiceResult addVisit(const VisitRecord &visit) = 0;
    virtual ServiceResult updateVisit(const VisitRecord &visit) = 0;
    virtual ServiceResult removeVisit(const QString &uuid) = 0;
};

// 患者数据服务契约（B/C 负责，阶段三仅声明）。
class IPatientService : public QObject
{
    Q_OBJECT
public:
    explicit IPatientService(QObject *parent = nullptr) : QObject(parent) {}
    ~IPatientService() override = default;

    virtual QVector<PatientRecord> listPatients() const = 0;
    virtual ServiceResult addPatient(const PatientRecord &patient) = 0;
};

} // namespace ads

#endif // ADS_SERVICECONTRACTS_H
