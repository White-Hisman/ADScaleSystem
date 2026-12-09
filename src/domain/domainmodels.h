#ifndef ADS_DOMAINMODELS_H
#define ADS_DOMAINMODELS_H

#include "common/apptypes.h"

#include <QDate>
#include <QString>

namespace ads {

// 阶段三的基础记录结构。字段与 docs/system-design/系统架构+业务流程.md 的 ER 关系对应。
// 这些结构只承载数据，不含业务逻辑；实际持久化由 C 的数据访问层负责。

struct HospitalRecord
{
    QString id;     // 全局唯一 ID
    QString code;   // 医院编码
    QString name;   // 医院名称
    QString region; // 所在地区（可选）
};

struct PatientRecord
{
    QString uuid;          // 全局唯一 ID
    QString hospitalId;    // 所属医院 ID
    QString localCode;     // 院内编号，仅要求在所属医院内唯一
    QString name;
    QString gender;
    QDate birth;
};

struct VisitRecord
{
    QString uuid;       // 全局唯一 ID
    QString patientUuid;// 关联患者
    VisitType type = VisitType::Baseline;
    QDate date;
    QString status = QStringLiteral("计划中");
    QString note;
};

} // namespace ads

#endif // ADS_DOMAINMODELS_H
