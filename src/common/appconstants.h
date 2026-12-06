#ifndef ADS_APP_CONSTANTS_H
#define ADS_APP_CONSTANTS_H

// 应用级常量。修改版本号时请同步更新 CMakeLists.txt 中的 project(VERSION ...)。
namespace ads {

inline constexpr char kOrganizationName[] = "ADScaleSystem";
inline constexpr char kApplicationName[] = "ADScaleSystem";
inline constexpr char kApplicationVersion[] = "0.3.0-phase3";
inline constexpr char kSettingsFileName[] = "appsettings.ini";
inline constexpr char kDefaultDatabaseFileName[] = "adscale.sqlite";

} // namespace ads

#endif // ADS_APP_CONSTANTS_H
