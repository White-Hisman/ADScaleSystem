#ifndef MOCKGENERALINFOREPOSITORY_H
#define MOCKGENERALINFOREPOSITORY_H

#include "IGeneralInfoRepository.h"

#include <QHash>
#include <QSet>

namespace clinical {

/*!
 * 内存实现，仅用于第三阶段页面自测与演示。
 * 不写文件、不写数据库，进程退出即丢失——不会产生需要清理的“测试数据库”。
 */
class MockGeneralInfoRepository : public IGeneralInfoRepository
{
public:
    bool load(int patientId, GeneralInfoData *data, QString *error) override;
    bool saveDraft(GeneralInfoData *data, QString *error) override;
    bool submit(GeneralInfoData *data, QString *error) override;

    bool isSubmitted(int patientId) const;
    int count() const { return m_records.size(); }

private:
    bool store(GeneralInfoData *data, bool asSubmitted, QString *error);

    QHash<int, GeneralInfoData> m_records;
    QSet<int> m_submitted;
    int m_nextPatientId = 1;
};

} // namespace clinical

#endif // MOCKGENERALINFOREPOSITORY_H
