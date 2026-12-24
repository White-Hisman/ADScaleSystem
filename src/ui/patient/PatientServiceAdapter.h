#ifndef PATIENTSERVICEADAPTER_H
#define PATIENTSERVICEADAPTER_H

#include "Patient.h"

#include <QString>
#include <QVector>

namespace ads {
class IPatientService;
struct PatientRecord;
}

// 患者界面与患者数据服务之间的适配层（B-01 整改核心）。
//
// 约定：
//   1. 界面（四个页面与 PatientModuleWindow）只依赖本类，不再直接持有内存仓库；
//   2. 本类内部通过 ads::IPatientService 读取与写入，服务由 ModuleContext 注入；
//   3. 服务未注册时，读取返回空集合、写入返回失败，并通过 lastError() 给出可展示的提示。
class PatientServiceAdapter
{
public:
    explicit PatientServiceAdapter(ads::IPatientService *service = nullptr);

    void setService(ads::IPatientService *service);
    ads::IPatientService *service() const;
    bool isAvailable() const;

    // 最近一次操作的失败原因，供界面直接展示；成功时为空。
    QString lastError() const;

    QVector<Patient> all() const;
    int count() const;
    int activeCount() const;
    bool contains(const QString &code) const;
    Patient get(const QString &code) const;
    QString nextCode() const;

    bool add(const Patient &value, QString *error = nullptr);
    bool update(const Patient &value, QString *error = nullptr);
    bool remove(const QString &code, QString *error = nullptr);

    QVector<Patient> query(const PatientQuery &condition) const;

    // 领域记录与界面模型互转，服务层用例直接验证映射是否丢字段。
    static Patient toPatient(const ads::PatientRecord &record);
    static ads::PatientRecord toRecord(const Patient &value);

private:
    int indexOf(const QVector<Patient> &items, const QString &code) const;

    ads::IPatientService *m_service = nullptr;
    mutable QString m_lastError;
};

#endif
