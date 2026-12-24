#include "ClinicalRecordStore.h"
#include "ClinicalAnswers.h"
#include "ClinicalDictionary.h"
#include "data/DbConnection.h"
#include "data/ScaleStore.h"
#include "generalinfo/GeneralInfoData.h"

#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QRegularExpression>

namespace clinical {
namespace {
using namespace ads;

// 同一随访的三张基线表共用主键。不同访视和 HAMD 评定序号分开。
QString responseId(const ClinicalRecordKey &key)
{
    const auto scale = ClinicalDictionary::instance().publicScale(key.scale);
    const QJsonArray id{key.hospitalId, key.patientUuid, key.visitUuid, scale, key.slot};
    return "clinical-" + QString::fromLatin1(QCryptographicHash::hash(
        QJsonDocument(id).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256).toHex());
}

template<class To, class From>
To convertSession(const From &s)
{
    return {s.hospitalId, s.responseId, s.patientId, s.scaleCode, s.assessmentDate,
            s.scaleVersion, s.submitterId, s.evaluatorId, s.state, s.elapsedMs,
            s.createdAtMs, s.updatedAtMs, s.notes, s.revision};
}

template<class To, class From>
QVector<To> convertRows(const QVector<From> &rows)
{
    QVector<To> out;
    for (const auto &r : rows)
        out.append(To{r.hospitalId, r.responseId, r.fieldCode, r.occurrenceKey, r.purpose,
                      r.valueType, r.valueJson, r.answerState, r.optionCode});
    return out;
}

struct Snapshot {
    AssessmentSession session;
    Sections sections;
    QJsonObject notes;
};

bool readSnapshot(IAssessmentService *service, const ClinicalRecordKey &key, Snapshot &out, QString &error)
{
    const auto &dict = ClinicalDictionary::instance();
    error = dict.error;
    if (!error.isEmpty())
        return false;
    const auto scale = dict.publicScale(key.scale);
    if (scale.isEmpty() || key.patientUuid.trimmed().isEmpty() || key.visitUuid.trimmed().isEmpty()
        || key.hospitalId.trimmed().isEmpty() || !key.assessmentDate.isValid()
        || key.patientUuid.contains(QRegularExpression("^[0-9]+$"))) {
        error = "缺少有效的医院、脱敏患者标识、随访日期或量表编码。";
        return false;
    }
    if (!service && !DbConnection::instance().isOpen()) {
        error = "数据库未打开，暂时无法读取临床记录。";
        return false;
    }
    const auto &h = key.hospitalId;
    const auto id = responseId(key);
    ScaleStore store;
    auto &s = out.session;
    s = service ? service->loadSession(h, id)
                : convertSession<AssessmentSession>(store.loadSession(h, id));
    if (s.responseId.isEmpty()) {
        s.hospitalId = h;
        s.responseId = id;
        s.patientId = key.patientUuid;
        s.scaleCode = scale;
        s.assessmentDate = key.assessmentDate.toString(Qt::ISODate);
        return true;
    }
    if (s.hospitalId != h || s.responseId != id || s.patientId != key.patientUuid
        || s.scaleCode != scale || (s.state != "draft" && s.state != "submitted")) {
        error = "答卷已作废或所属患者、量表不一致，已停止读写。";
        return false;
    }
    const bool draft = s.state == "draft";
    const auto rows = service
        ? (draft ? service->loadDraftResults(h, id) : service->listResults(h, id))
        : convertRows<AssessmentResultRow>(draft ? store.loadDraftResults(h, id) : store.listResults(h, id));
    out.notes = QJsonDocument::fromJson(s.notes.toUtf8()).object();
    if (out.notes.value("visit").toString() != key.visitUuid
        || out.notes.value("count").toInt(-1) != rows.size()) {
        error = "本地会话或答卷明细不完整，请先核对数据库。";
        return false;
    }
    if (scale == "baseline_profile" && out.notes.contains("private"))
        out.sections["GENERAL"] = out.notes.value("private").toObject().toVariantMap();
    if (!decodeAnswers(scale, rows, out.sections, error))
        return false;
    if (out.notes.value("informantProvided").toBool())
        out.sections["STRUCTURED_INTERVIEW"].insert("INTERVIEW_INFORMANT_STATUS", "provided");
    return true;
}

bool persist(IAssessmentService *service, const AssessmentSession &s, const Results &rows,
             bool submit, QString &error)
{
    if (service) {
        if (!submit)
            return service->saveDraft(s, rows, &error);
        return service->submitResponse(s, rows, 1, &error) == AssessmentStatus::Ok;
    }
    ScaleStore store;
    const auto local = convertSession<ScaleSessionRecord>(s);
    const auto results = convertRows<ScaleResultRecord>(rows);
    if (!submit)
        return store.saveDraft(local, results, &error);
    return store.submitResponse(local, results, 1, &error) == ScaleStore::SubmitStatus::Ok;
}
} // namespace

bool ClinicalRecordStore::load(const ClinicalRecordKey &key, ClinicalRecord &record, QString &error) const
{
    Snapshot snap;
    record = {};
    if (!readSnapshot(m_service, key, snap, error))
        return false;
    const auto &s = snap.session;
    if (s.state.isEmpty())
        return true;
    const auto meta = snap.notes.value(key.scale).toObject();
    record.answers = snap.sections.value(key.scale);
    record.respondent = meta.value("provider").toString("0");
    record.assessor = s.evaluatorId;
    record.operatorId = meta.value("operator").toString(s.submitterId);
    record.version = s.scaleVersion;
    if (!meta.isEmpty())
        record.created = QDateTime::fromMSecsSinceEpoch(s.createdAtMs);
    record.updated = QDateTime::fromMSecsSinceEpoch(s.updatedAtMs);
    if (s.state == "submitted")
        record.submitted = record.updated;
    const auto *form = ClinicalDictionary::instance().definition(key.scale);
    if (form && form->hasTotal && form->isComplete(record.answers))
        record.total = form->totalScore(record.answers);
    return true;
}

bool ClinicalRecordStore::save(const ClinicalRecordKey &key, ClinicalRecord &record,
                               bool submit, QString &error)
{
    QLockFile lock(QDir::temp().filePath(responseId(key) + ".lock"));
    if (!lock.tryLock(0)) {
        error = "这份答卷正在保存，请稍后重试。";
        return false;
    }
    Snapshot snap;
    if (!readSnapshot(m_service, key, snap, error))
        return false;
    auto &s = snap.session;
    if (s.state == "submitted" || s.updatedAtMs != (record.updated.isValid() ? record.updated.toMSecsSinceEpoch() : 0)) {
        error = "记录已经更新或提交，请重新加载后再操作。";
        return false;
    }
    if (submit && record.operatorId.trimmed().isEmpty()) {
        error = "提交前请填写实际录入者。";
        return false;
    }
    auto &notes = snap.notes;
    notes["visit"] = key.visitUuid;
    notes[key.scale] = QJsonObject{{"provider", record.respondent}, {"operator", record.operatorId}};
    snap.sections[key.scale] = record.answers;
    if (key.scale == "GENERAL") {
        auto data = GeneralInfoData::fromFieldMap(record.answers);
        data.dropHiddenConditionalAnswers();
        const auto general = data.toFieldMap();
        snap.sections["GENERAL"] = general;
        QJsonObject local;
        for (auto it = general.cbegin(); it != general.cend(); ++it) {
            if (it.key().startsWith("CONSENT_") || QStringList{"GENERAL_NAME", "GENERAL_ID_CARD",
                    "GENERAL_ADDRESS", "GENERAL_PHONE1", "GENERAL_PHONE2", "GENERAL_WECHAT",
                    "GENERAL_RESEARCHER", "GENERAL_A9_2_OTHER"}.contains(it.key()))
                local.insert(it.key(), QJsonValue::fromVariant(it.value()));
        }
        notes["private"] = local;
    }
    if (s.scaleCode == "baseline_profile" && submit) {
        if (key.scale != "GENERAL") {
            error = "请先保存本页草稿，再从一般资料提交整份基线。";
            return false;
        }
        for (const QString &page : {QString("PAST_HISTORY"), QString("PERSONAL_HISTORY")}) {
            if (!notes.contains(page)) {
                error = "请先填写并保存" + ClinicalDictionary::instance().definition(page)->shortName + "。";
                return false;
            }
            if (!snap.sections.contains(page))
                snap.sections.insert(page, {});
        }
    }
    if (key.scale == "STRUCTURED_INTERVIEW")
        notes["informantProvided"] = record.answers.value("INTERVIEW_INFORMANT_STATUS") == "provided";
    Results rows;
    if (!encodeAnswers(s.scaleCode, snap.sections, submit, rows, error))
        return false;
    for (auto &row : rows) {
        row.hospitalId = s.hospitalId;
        row.responseId = s.responseId;
    }
    notes["count"] = rows.size();
    s.notes = QString::fromUtf8(QJsonDocument(notes).toJson(QJsonDocument::Compact));
    s.scaleVersion = record.version;
    s.submitterId = record.operatorId;
    s.evaluatorId = record.assessor;
    s.state = submit ? "submitted" : "draft";
    s.updatedAtMs = QDateTime::currentMSecsSinceEpoch();
    if (!s.createdAtMs)
        s.createdAtMs = s.updatedAtMs;
    if (!persist(m_service, s, rows, submit, error)) {
        if (error.isEmpty())
            error = "答卷写入失败，请检查数据库状态。";
        return false;
    }
    return load(key, record, error);
}

} // namespace clinical
