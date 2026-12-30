#ifndef DEMOSEEDDATA_H
#define DEMOSEEDDATA_H

#include "RoleDb.h"

#include <QString>

// 脱敏/合成演示数据包：完全使用虚构医院、虚构姓名、演示专用身份证号段，
// 通过 RoleDb 的真实业务入口（建档 / 随访 / 待填任务 / 答卷提交）写入，
// 因此同时满足 C 的基础表结构与 v1.0.0 统一结果表校验规则。
// 全过程幂等：重复点击不会重复插入、不会把已提交答卷 revision 递增。
class DemoSeedData
{
public:
    struct Result {
        int hospitals = 0;
        int users = 0;
        int patients = 0;
        int visits = 0;
        int tasks = 0;
        int responses = 0;
        bool alreadyLoaded = false;
    };

    static bool isLoaded(const RoleDb &db);
    static bool load(const RoleDb &db, Result *out, QString *err);
    static QString summaryText(const Result &result);
};

#endif // DEMOSEEDDATA_H
