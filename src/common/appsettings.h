#ifndef ADS_APPSETTINGS_H
#define ADS_APPSETTINGS_H

#include <QObject>
#include <QSettings>
#include <QString>

namespace ads {

// 应用本地配置。数据库路径、当前医院、当前操作人员等均由此统一管理。
// 配置只保存路径与标识，不保存任何患者数据。
class AppSettings : public QObject
{
    Q_OBJECT

public:
    explicit AppSettings(QObject *parent = nullptr);

    QString dataDirectory() const;
    QString databasePath() const;
    void setDatabasePath(const QString &path);

    QString currentHospitalId() const;
    void setCurrentHospitalId(const QString &id);

    QString currentOperatorId() const;
    void setCurrentOperatorId(const QString &id);

    // 阶段三尚未接入 SQLite，演示模块使用内存数据；接入后应关闭演示模式。
    bool demoMode() const;
    void setDemoMode(bool enabled);

signals:
    void changed(const QString &key);

private:
    QSettings m_settings;
};

} // namespace ads

#endif // ADS_APPSETTINGS_H
