#ifndef ADS_DOMAINMODELS_H
#define ADS_DOMAINMODELS_H

#include "common/apptypes.h"

#include <QDate>
#include <QDateTime>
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

    // ---- 以下字段为患者管理界面所需（B-01 整改新增，均为可选）----
    // C 的持久化实现按列填充即可；未赋值的字段在界面上按“未填写”呈现。
    QString idCard;           // 身份证号
    QString phone;            // 联系电话
    QString education;        // 文化程度
    QString occupation;       // 职业
    QString address;          // 现住址
    QString contactName;      // 联系人姓名
    QString contactRelation;  // 与患者关系
    QString contactPhone;     // 联系人电话
    QString hospitalName;     // 所属医院显示名（可由医院表关联得到，留空时界面回退显示 hospitalId）
    QString status = QStringLiteral("在访"); // 在访 / 已归档
    QString note;             // 备注
    QDate createdAt;          // 建档日期
    QDateTime lastVisit;      // 最近一次随访时间
    int scaleDone = 0;        // 已完成量表项数
    int scaleTotal = 0;       // 计划量表项数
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
