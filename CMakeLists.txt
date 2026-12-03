cmake_minimum_required(VERSION 3.19)

project(ADScaleSystem LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

qt_standard_project_setup()

qt_add_executable(ADScaleSystem
    WIN32
    MACOSX_BUNDLE

    src/main.cpp
    src/app/mainwindow.cpp
    src/app/mainwindow.h
    src/app/mainwindow.ui
)

target_link_libraries(ADScaleSystem
    PRIVATE
        Qt::Core
        Qt::Widgets
)

# ---------------------------------------------------------------------------
# D 模块（临床资料与临床量表）第三阶段：一般资料页面独立自测目标
# 说明：页面尚未接入 A 的主窗口导航，先以独立可执行程序自测；
#       合入导航后本目标可删除，不影响正式程序 ADScaleSystem。
# ---------------------------------------------------------------------------
set(GENERALINFO_SOURCES
    src/scales/clinical/generalinfo/GeneralInfoData.cpp
    src/scales/clinical/generalinfo/GeneralInfoData.h
    src/scales/clinical/generalinfo/IGeneralInfoRepository.h
    src/scales/clinical/generalinfo/MockGeneralInfoRepository.cpp
    src/scales/clinical/generalinfo/MockGeneralInfoRepository.h
    src/scales/clinical/generalinfo/GeneralInfoPage.cpp
    src/scales/clinical/generalinfo/GeneralInfoPage.h
)

qt_add_executable(GeneralInfoDemo
    src/scales/clinical/generalinfo/demo_main.cpp
    ${GENERALINFO_SOURCES}
)

target_link_libraries(GeneralInfoDemo
    PRIVATE
        Qt::Core
        Qt::Widgets
)

# ---------------------------------------------------------------------------
# D 模块第三阶段交付物 3：测试数据执行器
# 读取 tests/data/general_info_cases.json，逐例核对加载、校验、提交与落库值；
# 退出码 0 表示全部通过，可直接用于验收与回归。
# ---------------------------------------------------------------------------
qt_add_executable(GeneralInfoSelfTest
    src/scales/clinical/generalinfo/GeneralInfoSelfTest.cpp
    ${GENERALINFO_SOURCES}
)

target_link_libraries(GeneralInfoSelfTest
    PRIVATE
        Qt::Core
        Qt::Widgets
)

target_compile_definitions(GeneralInfoSelfTest
    PRIVATE
        GENERALINFO_CASES="${CMAKE_CURRENT_SOURCE_DIR}/tests/data/general_info_cases.json"
)

include(GNUInstallDirs)

install(TARGETS ADScaleSystem
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET ADScaleSystem
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)

install(SCRIPT ${deploy_script})