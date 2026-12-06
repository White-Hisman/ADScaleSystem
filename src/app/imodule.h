#ifndef ADS_IMODULE_H
#define ADS_IMODULE_H

#include "common/apptypes.h"

#include <QIcon>
#include <QString>
#include <QWidget>

namespace ads {

class ModuleContext;

// 所有功能页面通过 IModule 接入主窗口。
// 尚未实现的模块由一个"占位模块"实现：它返回说明页而非空白页，
// 并在 status()/owner()/plannedPhase() 中如实标注状态与负责人。
class IModule
{
public:
    virtual ~IModule() = default;

    // 稳定唯一标识，用于导航、激活与跨模块跳转；一经确定不要更改。
    virtual QString id() const = 0;
    virtual QString title() const = 0;
    virtual ModuleCategory category() const = 0;
    virtual ModuleStatus status() const = 0;

    // 负责人（A/B/C/D/E）与计划完成阶段，用于占位说明。
    virtual QString owner() const = 0;
    virtual QString plannedPhase() const = 0;

    virtual QString description() const = 0;
    virtual QIcon icon() const { return QIcon(); }

    // 由主窗口在首次激活时调用；模块通过 context 取服务，不自行创建数据库连接。
    virtual QWidget *createWidget(ModuleContext *context, QWidget *parent = nullptr) = 0;
};

} // namespace ads

#endif // ADS_IMODULE_H
