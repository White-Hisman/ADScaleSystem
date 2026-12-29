#include "demoservices.h"

#include "demopatients.h"

#include <QUuid>

namespace ads {

namespace {
// 与全局唯一 ID 规则一致：真实数据使用 UUID。演示 ID 固定便于测试。
const QString kDemoHospitalId = QStringLiteral("HOSP-DEMO-001");
const QString kDemoPatientUuid = QStringLiteral("PT-DEMO-0001");
}

// ---------- DemoHospitalService ----------

DemoHospitalService::DemoHospitalService(QObject *parent)
    : IHospitalService(parent)
{
    // 全部为虚构数据，不含真实机构或患者信息。
    m_items.append({kDemoHospitalId, QStringLiteral("DEMO-HOSP"),
                    QStringLiteral("示例医院（虚构）"), QStringLiteral("示例地区")});
}

QVector<HospitalRecord> DemoHospitalService::listHospitals() const
{
    return m_items;
}

ServiceResult DemoHospitalService::addHospital(const HospitalRecord &hospital)
{
    if (hospital.name.trimmed().isEmpty()) {
        return ServiceResult::failure(QStringLiteral("医院名称不能为空"));
    }
    for (const HospitalRecord &item : m_items) {
        if (item.code == hospital.code && !hospital.code.isEmpty()) {
            return ServiceResult::failure(QStringLiteral("医院编码已存在"));
        }
    }
    HospitalRecord record = hospital;
    if (record.id.isEmpty()) {
        record.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    m_items.append(record);
    return ServiceResult::success(record.id, QStringLiteral("已添加医院"));
}

ServiceResult DemoHospitalService::updateHospital(const HospitalRecord &hospital)
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).id == hospital.id) {
            m_items[i] = hospital;
            return ServiceResult::success(hospital.id, QStringLiteral("已更新医院"));
        }
    }
    return ServiceResult::failure(QStringLiteral("未找到要更新的医院"));
}

ServiceResult DemoHospitalService::removeHospital(const QString &id)
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).id == id) {
            m_items.removeAt(i);
            return ServiceResult::success(id, QStringLiteral("已删除医院"));
        }
    }
    return ServiceResult::failure(QStringLiteral("未找到要删除的医院"));
}

// ---------- DemoVisitService ----------

DemoVisitService::DemoVisitService(QObject *parent)
    : IVisitService(parent)
{
    VisitRecord baseline;
    baseline.uuid = QStringLiteral("VISIT-DEMO-0001");
    baseline.patientUuid = kDemoPatientUuid;
    baseline.type = VisitType::Baseline;
    baseline.date = QDate(2026, 1, 15);
    baseline.status = QStringLiteral("进行中");
    baseline.note = QStringLiteral("虚构基线随访，用于演示");
    m_items.append(baseline);
}

QVector<VisitRecord> DemoVisitService::listVisits(const QString &patientUuid) const
{
    if (patientUuid.isEmpty()) {
        return m_items;
    }
    QVector<VisitRecord> result;
    for (const VisitRecord &item : m_items) {
        if (item.patientUuid == patientUuid) {
            result.append(item);
        }
    }
    return result;
}

ServiceResult DemoVisitService::addVisit(const VisitRecord &visit)
{
    if (visit.patientUuid.isEmpty()) {
        return ServiceResult::failure(QStringLiteral("随访必须关联患者"));
    }
    VisitRecord record = visit;
    if (record.uuid.isEmpty()) {
        record.uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    m_items.append(record);
    return ServiceResult::success(record.uuid, QStringLiteral("已添加随访"));
}

ServiceResult DemoVisitService::updateVisit(const VisitRecord &visit)
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).uuid == visit.uuid) {
            m_items[i] = visit;
            return ServiceResult::success(visit.uuid, QStringLiteral("已更新随访"));
        }
    }
    return ServiceResult::failure(QStringLiteral("未找到要更新的随访"));
}

ServiceResult DemoVisitService::removeVisit(const QString &uuid)
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).uuid == uuid) {
            m_items.removeAt(i);
            return ServiceResult::success(uuid, QStringLiteral("已删除随访"));
        }
    }
    return ServiceResult::failure(QStringLiteral("未找到要删除的随访"));
}

// ---------- DemoPatientService ----------

DemoPatientService::DemoPatientService(QObject *parent)
    : IPatientService(parent)
    , m_items(demoPatientRecords())
{
    // 演示数据由 demopatients.cpp 统一生成，全部虚构、已脱敏。
    // 真实环境由 C 注册 SqlPatientService 覆盖本实现。
}

QVector<PatientRecord> DemoPatientService::listPatients() const
{
    return m_items;
}

ServiceResult DemoPatientService::addPatient(const PatientRecord &patient)
{
    if (patient.name.trimmed().isEmpty()) {
        return ServiceResult::failure(QStringLiteral("姓名不能为空"));
    }
    PatientRecord record = patient;
    if (record.uuid.isEmpty()) {
        record.uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    m_items.append(record);
    return ServiceResult::success(record.uuid, QStringLiteral("已添加患者"));
}

ServiceResult DemoPatientService::updatePatient(const PatientRecord &patient)
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).uuid == patient.uuid && !patient.uuid.isEmpty()) {
            m_items[i] = patient;
            return ServiceResult::success(patient.uuid, QStringLiteral("已更新患者"));
        }
    }
    return ServiceResult::failure(QStringLiteral("未找到要更新的患者"));
}

ServiceResult DemoPatientService::removePatient(const QString &uuid)
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).uuid == uuid) {
            m_items.removeAt(i);
            return ServiceResult::success(uuid, QStringLiteral("已删除患者"));
        }
    }
    return ServiceResult::failure(QStringLiteral("未找到要删除的患者"));
}

} // namespace ads
