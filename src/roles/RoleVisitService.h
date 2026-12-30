#ifndef ADS_ROLEVISITSERVICE_H
#define ADS_ROLEVISITSERVICE_H

#include "services/servicecontracts.h"

namespace ads {

// 随访数据服务 · SQLite 实现（A 的适配层，不改 C 的源文件）。
//
// 背景：C 只提供了 IPatientService 与 IAssessmentService 的 SQLite 实现，
// ModuleContext 里的 IVisitService 一直停在内存演示服务（DemoVisitService）。
// 真实患者 UUID 与演示随访的 patientUuid 对不上，导致 D 的 ClinicalModulePage
// 在 refreshVisits() 时把全部随访过滤掉，表单区因无可选随访而隐藏。
//
// 本类复用 C 的 DbConnection / VisitDao / SqlPatientService::patientIdForUuid，
// 直接读写 t_visit，让通过 ModuleContext 取 IVisitService 的页面与 A 的
// DoctorShell 看到同一份真实随访数据。注册时覆盖 DemoVisitService。
class RoleVisitService : public IVisitService
{
    Q_OBJECT

public:
    explicit RoleVisitService(QObject *parent = nullptr);

    QVector<VisitRecord> listVisits(const QString &patientUuid = QString()) const override;
    ServiceResult addVisit(const VisitRecord &visit) override;
    ServiceResult updateVisit(const VisitRecord &visit) override;
    ServiceResult removeVisit(const QString &uuid) override;
};

} // namespace ads

#endif // ADS_ROLEVISITSERVICE_H
