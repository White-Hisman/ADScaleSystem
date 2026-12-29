cmake_minimum_required(VERSION 3.19)

project(RoleUiDemo LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Sql)

qt_standard_project_setup()

# 主工程根目录：本演示只“引用”主工程的资源与 C 的数据层源码，不修改它们。
set(MAIN_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)

qt_add_executable(RoleUiDemo
    main.cpp
    ShellUtil.h
    ShellUtil.cpp
    ThemeEngine.h
    ThemeEngine.cpp
    DemoDb.h
    DemoDb.cpp
    LoginPage.h
    LoginPage.cpp
    DoctorShell.h
    DoctorShell.cpp
    PatientShell.h
    PatientShell.cpp
    ResponseDialog.h
    ResponseDialog.cpp
    ScaleFormDialog.h
    ScaleFormDialog.cpp

    # C 的数据层与服务层：原样编译进演示工程，用于验证“界面接真实数据”。
    # servicecontracts.h 含 Q_OBJECT，必须列入源文件才会被 AUTOMOC 处理。
    ${MAIN_ROOT}/src/services/servicecontracts.h
    ${MAIN_ROOT}/src/common/apptypes.cpp
    ${MAIN_ROOT}/src/data/DbConnection.cpp
    ${MAIN_ROOT}/src/data/Dao.cpp
    ${MAIN_ROOT}/src/data/ScaleStore.cpp
    ${MAIN_ROOT}/src/services/SqlPatientService.cpp
    ${MAIN_ROOT}/src/services/SqlAssessmentService.cpp
)

target_include_directories(RoleUiDemo
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${MAIN_ROOT}/src
)

target_link_libraries(RoleUiDemo PRIVATE Qt::Core Qt::Widgets Qt::Sql)

# B 的样式表：直接引用主工程 resources/styles/app.qss，资源路径与 B 的
# Theme::styleSheet() 完全一致（:/styles/app.qss）。
qt_add_resources(RoleUiDemo "b_style"
    PREFIX "/styles"
    BASE ${MAIN_ROOT}/resources/styles
    FILES ${MAIN_ROOT}/resources/styles/app.qss
)

# C 的建库脚本：与主工程相同的资源路径（:/db/schema.sql、:/db/scale_schema.sql）。
qt_add_resources(RoleUiDemo "db_scripts"
    PREFIX "/db"
    BASE ${MAIN_ROOT}/src/data
    FILES ${MAIN_ROOT}/src/data/schema.sql
          ${MAIN_ROOT}/src/data/scale_schema.sql
)

# 字段字典：演示的表单题项直接读主工程 resources/dict/fields.csv。
qt_add_resources(RoleUiDemo "dictionary"
    PREFIX "/dict"
    BASE ${MAIN_ROOT}/resources/dict
    FILES ${MAIN_ROOT}/resources/dict/fields.csv
)

# 第三方资源（随工程保存，不联网）：
#   - Inter 字体（Fontsource，SIL OFL 1.1）用于拉丁字母与数字，中文回退系统字体
#   - Radix Colors 色阶数值已内联在 ThemeEngine.cpp，assets/radix/*.ts 仅作来源留档
qt_add_resources(RoleUiDemo "fonts"
    PREFIX "/fonts"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts
    FILES assets/fonts/inter-400.ttf
          assets/fonts/inter-500.ttf
          assets/fonts/inter-600.ttf
          assets/fonts/inter-700.ttf
)

# 本演示自带的“整改补丁”迁移脚本（账号/审计/填写码/答案提供者），只作用于演示库。
qt_add_resources(RoleUiDemo "demo_migrations"
    PREFIX "/demo-sql"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}/sql
    FILES sql/001_auth_audit.sql
          sql/002_fill_code_party.sql
)
