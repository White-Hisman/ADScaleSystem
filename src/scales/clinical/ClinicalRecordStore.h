#pragma once

#include <QDateTime>
#include <QString>
#include <QVariantMap>
#include <optional>

namespace ads { class IAssessmentService; }

namespace clinical {

// 由随访服务的稳定标识定位，HAMD 的两份独立评定使用不同的 slot。
struct ClinicalRecordKey
{
    QString hospitalId;
    QString patientUuid;
    QString visitUuid;
    QString scale;
    int slot = 1;
    QDate assessmentDate;
};

struct ClinicalRecord
{
    QVariantMap answers;
    QString respondent;
    QString operatorId;
    QString assessor;
    QString version;
    QDateTime created;
    QDateTime updated;
    QDateTime submitted;
    std::optional<double> total;
};

// 服务注册后优先使用统一接口。当前 A 集成版通过同一连接调用 C 的 ScaleStore。
class ClinicalRecordStore
{
public:
    explicit ClinicalRecordStore(ads::IAssessmentService *service = nullptr) : m_service(service) {}
    bool load(const ClinicalRecordKey &key, ClinicalRecord &record, QString &error) const;
    bool save(const ClinicalRecordKey &key, ClinicalRecord &record, bool submit, QString &error);

private:
    ads::IAssessmentService *m_service;
};

} // namespace clinical
