#include "moduleregistry.h"

namespace ads {

ModuleRegistry::ModuleRegistry(QObject *parent)
    : QObject(parent)
{
}

void ModuleRegistry::registerModule(IModule *module)
{
    if (!module) {
        return;
    }
    if (m_byId.contains(module->id())) {
        IModule *old = m_byId.value(module->id());
        const int index = m_order.indexOf(old);
        if (index >= 0) {
            m_order[index] = module;
        } else {
            m_order.append(module);
        }
        delete old; // 注册表取得模块所有权；被替换的旧模块直接释放。
    } else {
        m_order.append(module);
    }
    m_byId.insert(module->id(), module);
    emit moduleRegistered(module->id());
}

IModule *ModuleRegistry::find(const QString &id) const
{
    return m_byId.value(id, nullptr);
}

QVector<IModule *> ModuleRegistry::modules() const
{
    return m_order;
}

QVector<IModule *> ModuleRegistry::modulesInCategory(ModuleCategory category) const
{
    QVector<IModule *> result;
    for (IModule *module : m_order) {
        if (module->category() == category) {
            result.append(module);
        }
    }
    return result;
}

int ModuleRegistry::count() const
{
    return m_order.size();
}

} // namespace ads
