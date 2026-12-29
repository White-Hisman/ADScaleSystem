#include "AssessmentQueryGateway.h"

#include "data/DbConnection.h"
#include "data/ScaleStore.h"

#include <algorithm>

namespace {

ads::AssessmentSession fromStore(const ads::ScaleSessionRecord &record)
{
    ads::AssessmentSession session;
    session.hospitalId = record.hospitalId;
    session.responseId = record.responseId;
    session.patientId = record.patientId;
    session.scaleCode = record.scaleCode;
    session.assessmentDate = record.assessmentDate;
    session.scaleVersion = record.scaleVersion;
    session.submitterId = record.submitterId;
    session.evaluatorId = record.evaluatorId;
    session.state = record.state;
    session.elapsedMs = record.elapsedMs;
    session.createdAtMs = record.createdAtMs;
    session.updatedAtMs = record.updatedAtMs;
    session.notes = record.notes;
    session.revision = record.revision;
    return session;
}

ads::AssessmentResultRow fromStore(const ads::ScaleResultRecord &record)
{
    ads::AssessmentResultRow row;
    row.hospitalId = record.hospitalId;
    row.responseId = record.responseId;
    row.fieldCode = record.fieldCode;
    row.occurrenceKey = record.occurrenceKey;
    row.purpose = record.purpose;
    row.valueType = record.valueType;
    row.valueJson = record.valueJson;
    row.answerState = record.answerState;
    row.optionCode = record.optionCode;
    return row;
}

bool inDateRange(const QString &date, const QString &from, const QString &to)
{
    if (from.isEmpty() && to.isEmpty())
        return true;
    if (date.isEmpty())
        return false;
    if (!from.isEmpty() && date < from)
        return false;
    if (!to.isEmpty() && date > to)
        return false;
    return true;
}

bool matchesKeyword(const ads::AssessmentSession &session, const QString &keyword)
{
    if (keyword.isEmpty())
        return true;
    return session.patientId.contains(keyword, Qt::CaseInsensitive)
        || session.responseId.contains(keyword, Qt::CaseInsensitive)
        || session.hospitalId.contains(keyword, Qt::CaseInsensitive);
}

} // namespace

AssessmentQueryGateway::AssessmentQueryGateway(ads::IAssessmentService *service)
    : m_service(service)
{
}

void AssessmentQueryGateway::setService(ads::IAssessmentService *service)
{
    m_service = service;
}

ads::IAssessmentService *AssessmentQueryGateway::service() const
{
    return m_service;
}

bool AssessmentQueryGateway::isAvailable() const
{
    return m_service != nullptr || ads::DbConnection::instance().isOpen();
}

bool AssessmentQueryGateway::usingService() const
{
    return m_service != nullptr;
}

QString AssessmentQueryGateway::sourceLabel() const
{
    if (m_service)
        return QStringLiteral("数据来源：IAssessmentService（量表评估服务）");
    if (ads::DbConnection::instance().isOpen())
        return QStringLiteral("数据来源：本地统一结果库 scale_response / scale_result"
                              "（IAssessmentService 未注册，按 C 的 ScaleStore 直读）");
    return QStringLiteral("未接入量表结果数据：既没有注册 IAssessmentService，本地数据库也未打开");
}

QVector<ads::AssessmentSession> AssessmentQueryGateway::sessions(const AssessmentQueryFilter &filter,
                                                                 QString *error) const
{
    if (error)
        error->clear();

    QVector<ads::AssessmentSession> all;

    if (m_service) {
        // 服务侧按定稿参数过滤（CO-15）；关键字仍在本地按全文匹配补充。
        all = m_service->listSessions(filter.scaleCode, filter.patientId,
                                      filter.dateFrom, filter.dateTo, filter.state);
    } else if (ads::DbConnection::instance().isOpen()) {
        const ads::ScaleStore store;
        const QVector<ads::ScaleSessionRecord> records = store.listSessions(filter.scaleCode);
        all.reserve(records.size());
        for (const ads::ScaleSessionRecord &record : records) {
            const ads::AssessmentSession session = fromStore(record);
            if (!inDateRange(session.assessmentDate, filter.dateFrom, filter.dateTo))
                continue;
            if (!filter.patientId.isEmpty() && session.patientId != filter.patientId)
                continue;
            if (!filter.state.isEmpty() && session.state != filter.state)
                continue;
            all.append(session);
        }
    } else {
        if (error)
            *error = sourceLabel();
        return {};
    }

    QVector<ads::AssessmentSession> result;
    result.reserve(all.size());
    for (const ads::AssessmentSession &session : all) {
        if (!matchesKeyword(session, filter.keyword.trimmed()))
            continue;
        result.append(session);
    }

    std::sort(result.begin(), result.end(),
              [](const ads::AssessmentSession &left, const ads::AssessmentSession &right) {
                  if (left.assessmentDate != right.assessmentDate)
                      return left.assessmentDate > right.assessmentDate;
                  return left.responseId < right.responseId;
              });

    return result;
}

QVector<ads::AssessmentResultRow> AssessmentQueryGateway::rows(const ads::AssessmentSession &session,
                                                              QString *error) const
{
    if (error)
        error->clear();

    const bool draft = session.state == QStringLiteral("draft");

    if (m_service) {
        return draft ? m_service->loadDraftResults(session.hospitalId, session.responseId)
                     : m_service->listResults(session.hospitalId, session.responseId);
    }

    if (!ads::DbConnection::instance().isOpen()) {
        if (error)
            *error = sourceLabel();
        return {};
    }

    const ads::ScaleStore store;
    const QVector<ads::ScaleResultRecord> records =
        draft ? store.loadDraftResults(session.hospitalId, session.responseId)
              : store.listResults(session.hospitalId, session.responseId);

    QVector<ads::AssessmentResultRow> result;
    result.reserve(records.size());
    for (const ads::ScaleResultRecord &record : records)
        result.append(fromStore(record));
    return result;
}

QStringList AssessmentQueryGateway::scaleCodes(QString *error) const
{
    QVector<ads::AssessmentSession> all = sessions(AssessmentQueryFilter(), error);
    QStringList codes;
    for (const ads::AssessmentSession &session : all) {
        if (!session.scaleCode.isEmpty() && !codes.contains(session.scaleCode))
            codes.append(session.scaleCode);
    }
    codes.sort();
    return codes;
}
