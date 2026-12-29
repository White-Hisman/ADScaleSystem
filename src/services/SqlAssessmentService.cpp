#include "services/SqlAssessmentService.h"

#include "data/DbConnection.h"
#include "services/SqlPatientService.h"

#include <QSqlDatabase>

namespace ads {

namespace {

// 契约里的 state 取值与本地表一致；这里只做兜底，避免空串写进 NOT NULL 列。
QString stateOrDefault(const QString &state)
{
    const QString value = state.trimmed();
    return value.isEmpty() ? QStringLiteral("draft") : value;
}

} // namespace

SqlAssessmentService::SqlAssessmentService(QObject *parent)
    : IAssessmentService(parent)
{
}

// -----------------------------------------------------------------------------
// 结构体映射
// -----------------------------------------------------------------------------
ScaleSessionRecord SqlAssessmentService::toStoreSession(const AssessmentSession &session)
{
    ScaleSessionRecord s;
    s.hospitalId = session.hospitalId.trimmed();
    s.responseId = session.responseId.trimmed();
    s.patientId = session.patientId.trimmed();
    s.scaleCode = session.scaleCode.trimmed();
    s.assessmentDate = session.assessmentDate.trimmed();
    s.scaleVersion = session.scaleVersion;
    s.submitterId = session.submitterId;
    s.evaluatorId = session.evaluatorId;
    s.state = stateOrDefault(session.state);
    s.elapsedMs = session.elapsedMs;
    s.createdAtMs = session.createdAtMs;
    s.updatedAtMs = session.updatedAtMs;
    s.notes = session.notes;
    s.revision = session.revision;
    return s;
}

AssessmentSession SqlAssessmentService::toContractSession(const ScaleSessionRecord &session)
{
    AssessmentSession s;
    s.hospitalId = session.hospitalId;
    s.responseId = session.responseId;
    s.patientId = session.patientId;
    s.scaleCode = session.scaleCode;
    s.assessmentDate = session.assessmentDate;
    s.scaleVersion = session.scaleVersion;
    s.submitterId = session.submitterId;
    s.evaluatorId = session.evaluatorId;
    s.state = session.state;
    s.elapsedMs = session.elapsedMs;
    s.createdAtMs = session.createdAtMs;
    s.updatedAtMs = session.updatedAtMs;
    s.notes = session.notes;
    s.revision = session.revision;
    return s;
}

ScaleResultRecord SqlAssessmentService::toStoreRow(const AssessmentResultRow &row)
{
    ScaleResultRecord r;
    r.hospitalId = row.hospitalId.trimmed();
    r.responseId = row.responseId.trimmed();
    r.fieldCode = row.fieldCode;                 // 点号、方括号、大小写原样保留
    r.occurrenceKey = row.occurrenceKey.trimmed().isEmpty()
        ? QStringLiteral("default")
        : row.occurrenceKey.trimmed();
    r.purpose = row.purpose;
    r.valueType = row.valueType;
    r.valueJson = row.valueJson;
    r.answerState = row.answerState;
    r.optionCode = row.optionCode;
    return r;
}

AssessmentResultRow SqlAssessmentService::toContractRow(const ScaleResultRecord &row)
{
    AssessmentResultRow r;
    r.hospitalId = row.hospitalId;
    r.responseId = row.responseId;
    r.fieldCode = row.fieldCode;
    r.occurrenceKey = row.occurrenceKey;
    r.purpose = row.purpose;
    r.valueType = row.valueType;
    r.valueJson = row.valueJson;
    r.answerState = row.answerState;
    r.optionCode = row.optionCode;
    return r;
}

AssessmentStatus SqlAssessmentService::toStatus(ScaleStore::SubmitStatus status)
{
    switch (status) {
    case ScaleStore::SubmitStatus::Ok:
        return AssessmentStatus::Ok;
    case ScaleStore::SubmitStatus::Conflict:
        return AssessmentStatus::Conflict;
    case ScaleStore::SubmitStatus::RevisionMismatch:
        return AssessmentStatus::RevisionMismatch;
    case ScaleStore::SubmitStatus::NotFound:
        return AssessmentStatus::NotFound;
    case ScaleStore::SubmitStatus::Failed:
    default:
        return AssessmentStatus::Failed;
    }
}

// -----------------------------------------------------------------------------
// 校验
// -----------------------------------------------------------------------------
bool SqlAssessmentService::validateForSubmit(const AssessmentSession &session,
                                             const QVector<AssessmentResultRow> &results,
                                             QString *err)
{
    if (session.hospitalId.trimmed().isEmpty()) {
        if (err) {
            *err = QStringLiteral("医院编码为空，无法写入统一结果表。");
        }
        return false;
    }
    if (session.responseId.trimmed().isEmpty()) {
        if (err) {
            *err = QStringLiteral("答卷标识为空，无法写入统一结果表。");
        }
        return false;
    }
    if (session.scaleCode.trimmed().isEmpty()) {
        if (err) {
            *err = QStringLiteral("量表编码为空，无法写入统一结果表。");
        }
        return false;
    }
    // 患者标识必须是脱敏 UUID；纯数字自增主键在这里被拦截。
    if (!SqlPatientService::isValidPatientId(session.patientId, err)) {
        return false;
    }
    if (results.isEmpty()) {
        if (err) {
            *err = QStringLiteral("答卷没有任何明细行，至少需要一个已采集字段才能生效。");
        }
        return false;
    }
    for (const auto &row : results) {
        if (row.fieldCode.trimmed().isEmpty()) {
            if (err) {
                *err = QStringLiteral("存在空的字段编码，无法写入统一结果表。");
            }
            return false;
        }
        if (row.answerState.trimmed().isEmpty()) {
            if (err) {
                *err = QStringLiteral("字段 %1 缺少答案状态（answer_state）。").arg(row.fieldCode);
            }
            return false;
        }
    }
    return true;
}

// -----------------------------------------------------------------------------
// 草稿
// -----------------------------------------------------------------------------
bool SqlAssessmentService::saveDraft(const AssessmentSession &session,
                                     const QVector<AssessmentResultRow> &results,
                                     QString *err)
{
    if (session.hospitalId.trimmed().isEmpty() || session.responseId.trimmed().isEmpty()) {
        if (err) {
            *err = QStringLiteral("医院编码或答卷标识为空，无法保存草稿。");
        }
        return false;
    }
    if (!SqlPatientService::isValidPatientId(session.patientId, err)) {
        return false;
    }

    ScaleStore store;
    ScaleSessionRecord s = toStoreSession(session);
    s.state = QStringLiteral("draft"); // 草稿只写本地扩展层，状态固定为 draft
    QVector<ScaleResultRecord> rows;
    rows.reserve(results.size());
    for (const auto &row : results) {
        rows.append(toStoreRow(row));
    }
    return store.saveDraft(s, rows, err);
}

AssessmentSession SqlAssessmentService::loadSession(const QString &hospitalId,
                                                    const QString &responseId) const
{
    ScaleStore store;
    return toContractSession(store.loadSession(hospitalId.trimmed(), responseId.trimmed()));
}

QVector<AssessmentResultRow> SqlAssessmentService::loadDraftResults(const QString &hospitalId,
                                                                   const QString &responseId) const
{
    ScaleStore store;
    QVector<AssessmentResultRow> out;
    const auto rows = store.loadDraftResults(hospitalId.trimmed(), responseId.trimmed());
    out.reserve(rows.size());
    for (const auto &row : rows) {
        out.append(toContractRow(row));
    }
    return out;
}

bool SqlAssessmentService::deleteDraft(const QString &hospitalId,
                                       const QString &responseId,
                                       QString *err)
{
    ScaleStore store;
    return store.deleteDraft(hospitalId.trimmed(), responseId.trimmed(), err);
}

// -----------------------------------------------------------------------------
// 正式生效 / 更正 / 作废
// -----------------------------------------------------------------------------
AssessmentStatus SqlAssessmentService::submitResponse(const AssessmentSession &session,
                                                      const QVector<AssessmentResultRow> &results,
                                                      int expectedRevision,
                                                      QString *err)
{
    if (!validateForSubmit(session, results, err)) {
        return AssessmentStatus::Failed;
    }

    ScaleStore store;
    QVector<ScaleResultRecord> rows;
    rows.reserve(results.size());
    for (const auto &row : results) {
        rows.append(toStoreRow(row));
    }
    ScaleSessionRecord s = toStoreSession(session);
    s.state = QStringLiteral("submitted");
    return toStatus(store.submitResponse(s, rows, expectedRevision, err));
}

AssessmentStatus SqlAssessmentService::correctResponse(const AssessmentSession &session,
                                                       const QVector<AssessmentResultRow> &results,
                                                       int expectedRevision,
                                                       QString *err)
{
    if (!validateForSubmit(session, results, err)) {
        return AssessmentStatus::Failed;
    }

    ScaleStore store;
    QVector<ScaleResultRecord> rows;
    rows.reserve(results.size());
    for (const auto &row : results) {
        rows.append(toStoreRow(row));
    }
    ScaleSessionRecord s = toStoreSession(session);
    s.state = QStringLiteral("submitted");
    return toStatus(store.correctResponse(s, rows, expectedRevision, err));
}

AssessmentStatus SqlAssessmentService::voidResponse(const QString &hospitalId,
                                                    const QString &responseId,
                                                    int expectedRevision,
                                                    QString *err)
{
    if (hospitalId.trimmed().isEmpty() || responseId.trimmed().isEmpty()) {
        if (err) {
            *err = QStringLiteral("医院编码或答卷标识为空，无法作废。");
        }
        return AssessmentStatus::Failed;
    }
    ScaleStore store;
    return toStatus(store.voidResponse(hospitalId.trimmed(), responseId.trimmed(),
                                       expectedRevision, err));
}

// -----------------------------------------------------------------------------
// 查询
// -----------------------------------------------------------------------------
AssessmentResponse SqlAssessmentService::getResponse(const QString &hospitalId,
                                                     const QString &responseId) const
{
    ScaleStore store;
    const ScaleResponseRecord r = store.getResponse(hospitalId.trimmed(), responseId.trimmed());
    AssessmentResponse out;
    out.hospitalId = r.hospitalId;
    out.responseId = r.responseId;
    out.patientId = r.patientId;
    out.scaleCode = r.scaleCode;
    out.assessmentDate = r.assessmentDate;
    out.revision = r.revision;
    return out;
}

QVector<AssessmentResultRow> SqlAssessmentService::listResults(const QString &hospitalId,
                                                               const QString &responseId) const
{
    ScaleStore store;
    QVector<AssessmentResultRow> out;
    const auto rows = store.listResults(hospitalId.trimmed(), responseId.trimmed());
    out.reserve(rows.size());
    for (const auto &row : rows) {
        out.append(toContractRow(row));
    }
    return out;
}

QVector<AssessmentSession> SqlAssessmentService::listSessions(const QString &scaleCode,
                                                             const QString &patientId,
                                                             const QString &dateFrom,
                                                             const QString &dateTo,
                                                             const QString &state) const
{
    ScaleStore store;
    QVector<AssessmentSession> out;
    const auto sessions = store.listSessions(scaleCode.trimmed(), patientId.trimmed(),
                                             dateFrom.trimmed(), dateTo.trimmed(), state.trimmed());
    out.reserve(sessions.size());
    for (const auto &session : sessions) {
        out.append(toContractSession(session));
    }
    return out;
}

} // namespace ads
