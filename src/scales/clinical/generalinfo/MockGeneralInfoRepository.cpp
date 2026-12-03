#include "MockGeneralInfoRepository.h"

namespace clinical {

bool MockGeneralInfoRepository::load(int patientId, GeneralInfoData *data, QString *error)
{
    if (!data) {
        if (error)
            *error = QStringLiteral("内部错误：数据对象为空");
        return false;
    }
    if (patientId <= 0) {
        if (error)
            *error = QStringLiteral("缺少患者 ID，无法加载一般资料");
        return false;
    }
    const auto it = m_records.constFind(patientId);
    if (it == m_records.constEnd()) {
        if (error)
            *error = QStringLiteral("未找到患者 ID %1 的一般资料").arg(patientId);
        return false;
    }

    *data = it.value();
    return true;
}

bool MockGeneralInfoRepository::saveDraft(GeneralInfoData *data, QString *error)
{
    return store(data, false, error);
}

bool MockGeneralInfoRepository::submit(GeneralInfoData *data, QString *error)
{
    return store(data, true, error);
}

bool MockGeneralInfoRepository::store(GeneralInfoData *data, bool asSubmitted, QString *error)
{
    if (!data) {
        if (error)
            *error = QStringLiteral("内部错误：数据对象为空");
        return false;
    }

    if (data->patientId <= 0)
        data->patientId = m_nextPatientId++;

    m_records.insert(data->patientId, *data);

    if (asSubmitted)
        m_submitted.insert(data->patientId);

    return true;
}

bool MockGeneralInfoRepository::isSubmitted(int patientId) const
{
    return m_submitted.contains(patientId);
}

} // namespace clinical
