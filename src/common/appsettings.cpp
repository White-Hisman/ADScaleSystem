#include "appsettings.h"
#include "appconstants.h"

#include <QCoreApplication>
#include <QDir>
#include <QStandardPaths>

namespace ads {

namespace {
constexpr char kDatabasePath[] = "database/path";
constexpr char kHospitalId[] = "session/hospitalId";
constexpr char kOperatorId[] = "session/operatorId";
constexpr char kDemoMode[] = "app/demoMode";
}

AppSettings::AppSettings(QObject *parent)
    : QObject(parent)
    , m_settings(QSettings::IniFormat,
                 QSettings::UserScope,
                 QString::fromLatin1(kOrganizationName),
                 QString::fromLatin1(kApplicationName),
                 this)
{
}

QString AppSettings::dataDirectory() const
{
    // 用户数据目录，绝不写入源码目录，避免误提交数据库文件。
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (!base.isEmpty()) {
        return base;
    }
    return QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("data"));
}

QString AppSettings::databasePath() const
{
    const QString configured = m_settings.value(QString::fromLatin1(kDatabasePath)).toString();
    if (!configured.isEmpty()) {
        return configured;
    }
    return QDir(dataDirectory()).filePath(QString::fromLatin1(kDefaultDatabaseFileName));
}

void AppSettings::setDatabasePath(const QString &path)
{
    m_settings.setValue(QString::fromLatin1(kDatabasePath), path);
    m_settings.sync();
    emit changed(QString::fromLatin1(kDatabasePath));
}

QString AppSettings::currentHospitalId() const
{
    return m_settings.value(QString::fromLatin1(kHospitalId)).toString();
}

void AppSettings::setCurrentHospitalId(const QString &id)
{
    m_settings.setValue(QString::fromLatin1(kHospitalId), id);
    m_settings.sync();
    emit changed(QString::fromLatin1(kHospitalId));
}

QString AppSettings::currentOperatorId() const
{
    return m_settings.value(QString::fromLatin1(kOperatorId)).toString();
}

void AppSettings::setCurrentOperatorId(const QString &id)
{
    m_settings.setValue(QString::fromLatin1(kOperatorId), id);
    m_settings.sync();
    emit changed(QString::fromLatin1(kOperatorId));
}

bool AppSettings::demoMode() const
{
    return m_settings.value(QString::fromLatin1(kDemoMode), true).toBool();
}

void AppSettings::setDemoMode(bool enabled)
{
    m_settings.setValue(QString::fromLatin1(kDemoMode), enabled);
    m_settings.sync();
    emit changed(QString::fromLatin1(kDemoMode));
}

} // namespace ads
