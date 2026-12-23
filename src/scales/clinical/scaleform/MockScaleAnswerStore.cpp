#include "MockScaleAnswerStore.h"

namespace clinical {

QString MockScaleAnswerStore::key(int patientId, int visitId, const QString &scaleCode)
{
    return QStringLiteral("%1/%2/%3").arg(patientId).arg(visitId).arg(scaleCode);
}

ScaleAnswerSnapshot MockScaleAnswerStore::load(int patientId, int visitId,
                                               const QString &scaleCode) const
{
    const auto it = m_entries.constFind(key(patientId, visitId, scaleCode));
    if (it == m_entries.constEnd())
        return {};

    ScaleAnswerSnapshot snapshot;
    snapshot.answers = it->answers;
    snapshot.status = it->status;
    snapshot.found = true;
    return snapshot;
}

bool MockScaleAnswerStore::saveDraft(int patientId, int visitId, const QString &scaleCode,
                                     const QVariantMap &answers)
{
    Entry &entry = m_entries[key(patientId, visitId, scaleCode)];
    entry.answers = answers;
    if (entry.status != 1)
        entry.status = 0;
    return true;
}

bool MockScaleAnswerStore::submit(int patientId, int visitId, const QString &scaleCode,
                                  const QVariantMap &answers, double totalScore)
{
    Entry &entry = m_entries[key(patientId, visitId, scaleCode)];
    entry.answers = answers;
    entry.status = 1;
    entry.totalScore = totalScore;
    return true;
}

} // namespace clinical
