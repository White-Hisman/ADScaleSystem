cmake_minimum_required(VERSION 3.19)

project(ADScaleSystem LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Test)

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

target_include_directories(ADScaleSystem PRIVATE src src/app)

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

set(PATIENT_UI_SOURCES
    src/ui/theme/Theme.h
    src/ui/theme/Theme.cpp
    src/ui/widgets/CommonWidgets.h
    src/ui/widgets/CommonWidgets.cpp
    src/ui/patient/Patient.h
    src/ui/patient/Patient.cpp
    src/ui/patient/PatientRules.h
    src/ui/patient/PatientRules.cpp
    src/ui/patient/PatientStore.h
    src/ui/patient/PatientStore.cpp
    src/ui/patient/PatientListPage.h
    src/ui/patient/PatientListPage.cpp
    src/ui/patient/PatientFormPage.h
    src/ui/patient/PatientFormPage.cpp
    src/ui/patient/PatientDetailPage.h
    src/ui/patient/PatientDetailPage.cpp
    src/ui/patient/PatientQueryPage.h
    src/ui/patient/PatientQueryPage.cpp
    src/ui/patient/PatientModuleWindow.h
    src/ui/patient/PatientModuleWindow.cpp
)

qt_add_executable(ADScalePatientDemo
    WIN32
    MACOSX_BUNDLE

    src/ui/patient/demo_main.cpp
    ${PATIENT_UI_SOURCES}
)

qt_add_resources(ADScalePatientDemo "patient_demo_resources"
    PREFIX "/"
    BASE resources
    FILES resources/styles/app.qss
)

target_include_directories(ADScalePatientDemo PRIVATE src)

target_link_libraries(ADScalePatientDemo
    PRIVATE
        Qt::Core
        Qt::Widgets
)

if(MSVC)
    target_compile_options(ADScalePatientDemo PRIVATE /utf-8)
endif()

qt_add_executable(ADScaleRulesTest
    src/ui/patient/rules_test.cpp
    src/ui/patient/Patient.h
    src/ui/patient/Patient.cpp
    src/ui/patient/PatientRules.h
    src/ui/patient/PatientRules.cpp
    src/ui/patient/PatientStore.h
    src/ui/patient/PatientStore.cpp
)

target_include_directories(ADScaleRulesTest PRIVATE src)

target_link_libraries(ADScaleRulesTest PRIVATE Qt::Core)

if(MSVC)
    target_compile_options(ADScaleRulesTest PRIVATE /utf-8)
endif()

qt_add_executable(ADScaleUiTest
    src/ui/patient/ui_test.cpp
    ${PATIENT_UI_SOURCES}
)

qt_add_resources(ADScaleUiTest "ui_test_resources"
    PREFIX "/"
    BASE resources
    FILES resources/styles/app.qss
)

target_include_directories(ADScaleUiTest PRIVATE src)

target_link_libraries(ADScaleUiTest
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Test
)

if(MSVC)
    target_compile_options(ADScaleUiTest PRIVATE /utf-8)
endif()
