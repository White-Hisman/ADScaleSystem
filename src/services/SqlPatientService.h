#ifndef ADS_SQLPATIENTSERVICE_H
#define ADS_SQLPATIENTSERVICE_H

#include "services/servicecontracts.h"

namespace ads {

// =============================================================================
// 患者数据服务 · SQLite 实现（C，第六阶段 C-02 整改）。
//
// 职责：
//   1. 用 PatientDao 把 IPatientService 的四个方法落到 t_patient 真实表；
//   2. 联系人、与患者关系、在访/已归档状态落在本地扩展表 t_patient_profile，
//      不改动第三阶段已交付的 t_patient 结构；
//   3. 对外暴露的 hospitalId 一律是医院编码（hospital_code），
//      统一库 scale_response.hospital_id 同样取医院编码，不使用自增整数；
//   4. 对外暴露的 uuid 一律是 t_patient.patient_uuid（脱敏 UUID），
//      统一库 patient_id 直接取该值，绝不写入 t_patient 的自增整数主键。
//
// 说明：本类只做映射与校验，SQL 仍集中在 Dao.cpp；
//       失败通过 ServiceResult / 空集合回传中文原因，不抛异常。
// =============================================================================
class SqlPatientService : public IPatientService
{
    Q_OBJECT

public:
    explicit SqlPatientService(QObject *parent = nullptr);
    ~SqlPatientService() override = default;

    QVector<PatientRecord> listPatients() const override;
    ServiceResult addPatient(const PatientRecord &patient) override;
    ServiceResult updatePatient(const PatientRecord &patient) override;
    ServiceResult removePatient(const QString &uuid) override;

    // ---- 供其他模块复用的映射辅助（只读，不写库）----

    // 把统一库使用的医院编码解析成 t_hospital.hospital_id；找不到返回 0。
    // 入参可以是医院编码、医院 UUID 或数字主键字符串，便于各模块传值。
    static int hospitalIdForCode(const QString &hospitalCodeOrUuid, QString *err = nullptr);

    // 把院内患者 UUID 解析成 t_patient.patient_id；找不到返回 0。
    static int patientIdForUuid(const QString &patientUuid, QString *err = nullptr);

    // 校验脱敏患者标识：非空、非纯数字（自增整数不得直接进统一库）、长度 1~128。
    static bool isValidPatientId(const QString &patientUuid, QString *error = nullptr);

private:
    // 读一行 t_patient（LEFT JOIN 医院表与扩展表）并转换成 PatientRecord。
    static PatientRecord toRecord(const QVariantMap &row);

    // 把 PatientRecord 转换成 PatientDao 需要的列名映射。
    static QVariantMap toColumns(const PatientRecord &patient, int hospitalId, bool forInsert);

    // 学历文本与受教育年限的互相折算（界面用文本，表里存年限）。
    static QString educationText(int years);
    static int educationYears(const QString &text);

    // 性别文本与字典值的互相折算（界面用“男/女”，表里存 1/2）。
    static QString genderText(int code);
    static int genderCode(const QString &text);
};

} // namespace ads

#endif // ADS_SQLPATIENTSERVICE_H
