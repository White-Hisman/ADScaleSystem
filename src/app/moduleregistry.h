#ifndef ADS_MODULEREGISTRY_H
#define ADS_MODULEREGISTRY_H

#include "app/imodule.h"
#include "common/apptypes.h"

#include <QHash>
#include <QObject>
#include <QString>
#include <QVector>

namespace ads {

// 模块注册表：集中登记所有功能入口。主窗口据此生成导航，
// 后续成员可按 id 替换占位模块，而无需改动主窗口代码。
class ModuleRegistry : public QObject
{
    Q_OBJECT

public:
    explicit ModuleRegistry(QObject *parent = nullptr);

    // 注册模块；相同 id 会覆盖既有模块（用于用真实模块替换占位模块）。
    // 注册表取得模块所有权。
    void registerModule(IModule *module);

    IModule *find(const QString &id) const;
    QVector<IModule *> modules() const;
    QVector<IModule *> modulesInCategory(ModuleCategory category) const;
    int count() const;

signals:
    void moduleRegistered(const QString &id);

private:
    // 保持插入顺序，便于导航稳定排列。
    QVector<IModule *> m_order;
    QHash<QString, IModule *> m_byId;
};

} // namespace ads

#endif // ADS_MODULEREGISTRY_H
