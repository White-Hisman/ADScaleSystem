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
    src/ui/theme/Theme.cpp
    src/ui/theme/Theme.h
)

qt_add_resources(ADScaleSystem "app_resources"
    PREFIX "/"
    BASE resources
    FILES
        resources/styles/app.qss
)

target_include_directories(ADScaleSystem PRIVATE
    src
    src/app
)

if(MSVC)
    target_compile_options(ADScaleSystem PRIVATE /utf-8)
endif()

target_link_libraries(ADScaleSystem
    PRIVATE
        Qt::Core
        Qt::Widgets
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
