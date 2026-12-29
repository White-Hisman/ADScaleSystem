#ifndef ADS_DEMOPATIENTS_H
#define ADS_DEMOPATIENTS_H

#include "domain/domainmodels.h"

#include <QVector>

namespace ads {

// 演示用患者记录（全部虚构、已脱敏，不含任何真实患者信息）。
// 仅用于演示服务与自动化测试，不参与真实数据通路；真实数据由 C 的
// SqlPatientService 从数据库读取。
QVector<PatientRecord> demoPatientRecords();

// 演示用医院记录（虚构机构）。
// 患者记录的 hospitalId / hospitalName 与本表逐条对应，避免出现「患者带医院编码、
// 医院表里查不到」的悬空引用（D 在《第六阶段跨成员补充说明》中提出的医院来源问题）。
QVector<HospitalRecord> demoHospitalRecords();

} // namespace ads

#endif // ADS_DEMOPATIENTS_H
