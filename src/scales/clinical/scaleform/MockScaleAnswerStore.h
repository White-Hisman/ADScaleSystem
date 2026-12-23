#ifndef MOCKSCALEANSWERSTORE_H
#define MOCKSCALEANSWERSTORE_H

#include "IScaleAnswerStore.h"

#include <QHash>

namespace clinical {

//! 进程内实现：用于第三/第四阶段自测，关闭程序即丢失，不产生测试数据库。
class MockScaleAnswerStore : public IScaleAnswerStore
{
public:
    ScaleAnswerSnapshot load(int patientId, int visitId, const QString &scaleCode) const override;
    bool saveDraft(int patientId, int visitId, const QString &scaleCode,
                   const QVariantMap &answers) override;
    bool submit(int patientId, int visitId, const QString &scaleCode,
                const QVariantMap &answers, double totalScore) override;

private:
    struct Entry
    {
        QVariantMap answers;
        int status = 0;
        double totalScore = 0.0;
    };

    static QString key(int patientId, int visitId, const QString &scaleCode);

    QHash<QString, Entry> m_entries;
};

} // namespace clinical

#endif // MOCKSCALEANSWERSTORE_H
