#pragma once

#include <QDateTime>
#include <QString>
#include <QVariantMap>
#include <optional>

namespace clinical {

// 由随访服务的稳定标识定位，HAMD 的两份独立评定使用不同的 slot。
struct ClinicalRecordKey
{
    QString hospitalId;
    QString patientUuid;
    QString visitUuid;
    QString scale;
    int slot = 1;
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

// 第四阶段本地演示存储。正式统一库写入由 C 的服务负责。
class ClinicalRecordStore
{
public:
    explicit ClinicalRecordStore(const QString &directory);
    bool load(const ClinicalRecordKey &key, ClinicalRecord &record, QString &error) const;
    bool save(const ClinicalRecordKey &key, ClinicalRecord &record, bool submit, QString &error);

private:
    QString path(const ClinicalRecordKey &key) const;
    QString m_directory;
};

} // namespace clinical
