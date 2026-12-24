#include "modulecontext.h"
#include "common/appsettings.h"

namespace ads {

ModuleContext::ModuleContext(QObject *parent)
    : QObject(parent)
{
}

ModuleContext::~ModuleContext() = default;

void ModuleContext::setSettings(AppSettings *settings)
{
    m_settings = settings;
}

AppSettings *ModuleContext::settings() const
{
    return m_settings;
}

void ModuleContext::setRegistry(ModuleRegistry *registry)
{
    m_registry = registry;
}

ModuleRegistry *ModuleContext::registry() const
{
    return m_registry;
}

void ModuleContext::registerServiceImpl(const char *interfaceName, QObject *service)
{
    if (!service) {
        return;
    }
    const QString key = QString::fromLatin1(interfaceName);
    if (m_services.contains(key)) {
        // 后出现的服务覆盖先出现的，便于真实实现替换演示实现。
        m_services.value(key)->deleteLater();
    }
    service->setParent(this);
    m_services.insert(key, service);
}

QObject *ModuleContext::serviceImpl(const char *interfaceName) const
{
    return m_services.value(QString::fromLatin1(interfaceName), nullptr);
}

bool ModuleContext::hasService(const char *interfaceName) const
{
    return m_services.contains(QString::fromLatin1(interfaceName));
}

void ModuleContext::setCurrentPatientUuid(const QString &patientUuid)
{
    m_currentPatientUuid = patientUuid;
}

QString ModuleContext::currentPatientUuid() const
{
    return m_currentPatientUuid;
}

void ModuleContext::requestActivation(const QString &moduleId)
{
    emit activateModuleRequested(moduleId);
}

void ModuleContext::requestActivation(const QString &moduleId, const QString &patientUuid)
{
    setCurrentPatientUuid(patientUuid);
    emit activateModuleRequested(moduleId);
}

void ModuleContext::requestStatusMessage(const QString &message)
{
    emit statusMessageRequested(message);
}

} // namespace ads
