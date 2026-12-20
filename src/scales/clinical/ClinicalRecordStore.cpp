#include "ClinicalRecordStore.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>

namespace clinical {
namespace {

QJsonObject identity(const ClinicalRecordKey &key)
{
    return {{"hospitalId", key.hospitalId}, {"patientUuid", key.patientUuid},
            {"visitUuid", key.visitUuid}, {"scale", key.scale}, {"slot", key.slot}};
}

} // namespace

ClinicalRecordStore::ClinicalRecordStore(const QString &directory)
    : m_directory(directory)
{
}

QString ClinicalRecordStore::path(const ClinicalRecordKey &key) const
{
    const auto id = QJsonDocument(identity(key)).toJson(QJsonDocument::Compact);
    const auto file = QCryptographicHash::hash(id, QCryptographicHash::Sha256).toHex();
    return QDir(m_directory).filePath(QString::fromLatin1(file) + ".json");
}

bool ClinicalRecordStore::load(const ClinicalRecordKey &key, ClinicalRecord &record,
                               QString &error) const
{
    record = {};
    QFile file(path(key));
    if (!file.exists())
        return true;
    if (!file.open(QIODevice::ReadOnly)) {
        error = file.errorString();
        return false;
    }
    const auto obj = QJsonDocument::fromJson(file.readAll()).object();
    const auto date = [&obj](const QString &name) {
        return QDateTime::fromString(obj.value(name).toString(), Qt::ISODateWithMs);
    };
    record.created = date("created");
    record.updated = date("updated");
    record.submitted = date("submitted");
    if (obj.value("key").toObject() != identity(key) || !obj.value("answers").isObject()
        || !record.created.isValid() || !record.updated.isValid()
        || (obj.value("status") != "draft" && obj.value("status") != "submitted")
        || (obj.value("status") == "submitted") != record.submitted.isValid()) {
        error = QStringLiteral("记录内容异常，已停止加载以免覆盖原文件。");
        return false;
    }
    record.answers = obj.value("answers").toObject().toVariantMap();
    record.respondent = obj.value("respondent").toString();
    record.operatorId = obj.value("operator").toString();
    record.assessor = obj.value("assessor").toString();
    record.version = obj.value("version").toString();
    if (obj.value("total").isDouble())
        record.total = obj.value("total").toDouble();
    return true;
}

bool ClinicalRecordStore::save(const ClinicalRecordKey &key, ClinicalRecord &record,
                               bool submit, QString &error)
{
    if (key.patientUuid.isEmpty() || key.visitUuid.isEmpty() || key.scale.isEmpty()
        || m_directory.isEmpty() || !QDir().mkpath(m_directory)) {
        error = QStringLiteral("缺少随访信息或无法创建本地记录目录。");
        return false;
    }
    QLockFile lock(path(key) + ".lock");
    if (!lock.tryLock()) {
        error = QStringLiteral("记录正在使用或目录不可写，请稍后再试。");
        return false;
    }
    ClinicalRecord previous;
    if (!load(key, previous, error))
        return false;
    if (previous.submitted.isValid() || previous.updated != record.updated) {
        error = QStringLiteral("记录已提交或已在其他窗口修改，请重新加载。");
        return false;
    }
    const auto now = QDateTime::currentDateTimeUtc();
    const auto created = previous.created.isValid() ? previous.created : now;
    QJsonObject obj{{"key", identity(key)}, {"version", record.version},
                    {"answers", QJsonObject::fromVariantMap(record.answers)},
                    {"respondent", record.respondent}, {"operator", record.operatorId},
                    {"assessor", record.assessor}, {"status", submit ? "submitted" : "draft"},
                    {"created", created.toString(Qt::ISODateWithMs)},
                    {"updated", now.toString(Qt::ISODateWithMs)}};
    if (submit)
        obj.insert("submitted", now.toString(Qt::ISODateWithMs));
    if (record.total)
        obj.insert("total", *record.total);
    QSaveFile file(path(key));
    const auto bytes = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        error = file.errorString();
        return false;
    }
    record.created = created;
    record.updated = now;
    if (submit)
        record.submitted = now;
    return true;
}

} // namespace clinical
