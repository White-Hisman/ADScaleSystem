#ifndef ADS_DEMOPATIENTS_H
#define ADS_DEMOPATIENTS_H

#include "domain/domainmodels.h"

#include <QVector>

namespace ads {

// 演示用患者记录（全部虚构、已脱敏，不含任何真实患者信息）。
// 仅用于演示服务与自动化测试，不参与真实数据通路；真实数据由 C 的
// SqlPatientService 从数据库读取。
QVector<PatientRecord> demoPatientRecords();

} // namespace ads

#endif // ADS_DEMOPATIENTS_H
