#ifndef ADS_MODULECONTEXT_H
#define ADS_MODULECONTEXT_H

#include <QHash>
#include <QObject>
#include <QString>

class QWidget;

namespace ads {

class AppSettings;
class IModule;
class ModuleRegistry;

// 模块上下文：向各模块提供公共能力，避免模块之间直接互相 include。
//  - settings()：应用配置（数据库路径、当前医院/操作人员、演示模式）
//  - registerService<T>() / service<T>()：按接口名注册与获取服务
//  - activateModule()：跨模块跳转（由主窗口连接）
class ModuleContext : public QObject
{
    Q_OBJECT

public:
    explicit ModuleContext(QObject *parent = nullptr);
    ~ModuleContext() override;

    void setSettings(AppSettings *settings);
    AppSettings *settings() const;

    void setRegistry(ModuleRegistry *registry);
    ModuleRegistry *registry() const;

    // 服务的生命周期由 ModuleContext 管理（QObject 父子关系）。
    template <typename T>
    void registerService(T *service)
    {
        registerServiceImpl(T::staticMetaObject.className(), service);
    }

    template <typename T>
    T *service() const
    {
        return qobject_cast<T *>(serviceImpl(T::staticMetaObject.className()));
    }

    bool hasService(const char *interfaceName) const;

signals:
    // 主窗口连接此信号以切换页面。
    void activateModuleRequested(const QString &moduleId);
    void statusMessageRequested(const QString &message);

public slots:
    void requestActivation(const QString &moduleId);
    void requestStatusMessage(const QString &message);

private:
    void registerServiceImpl(const char *interfaceName, QObject *service);
    QObject *serviceImpl(const char *interfaceName) const;

    AppSettings *m_settings = nullptr;
    ModuleRegistry *m_registry = nullptr;
    QHash<QString, QObject *> m_services;
};

} // namespace ads

#endif // ADS_MODULECONTEXT_H
