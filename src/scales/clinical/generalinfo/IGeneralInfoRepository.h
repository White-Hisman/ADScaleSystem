#ifndef IGENERALINFOREPOSITORY_H
#define IGENERALINFOREPOSITORY_H

#include "GeneralInfoData.h"

#include <QString>

namespace clinical {

/*!
 * 一般资料的存取抽象。
 *
 * 第三阶段只有 MockGeneralInfoRepository（内存）实现，用于页面自测；
 * C 的数据访问层合入后新增一个 SqlGeneralInfoRepository 实现本接口即可，
 * 页面代码不需要改动。
 *
 * 约定：
 *  - saveDraft/submit 允许 data->patientId < 0，由实现分配 ID 并回写；
 *  - 返回 false 时通过 error 返回可展示的中文原因。
 */
class IGeneralInfoRepository
{
public:
    virtual ~IGeneralInfoRepository() = default;

    virtual bool load(int patientId, GeneralInfoData *data, QString *error) = 0;
    virtual bool saveDraft(GeneralInfoData *data, QString *error) = 0;
    virtual bool submit(GeneralInfoData *data, QString *error) = 0;
};

} // namespace clinical

#endif // IGENERALINFOREPOSITORY_H
