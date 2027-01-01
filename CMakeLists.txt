cmake_minimum_required(VERSION 3.19)

project(ADScaleSystem
    VERSION 0.5.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)

# Sql：C 的数据层使用 QSqlDatabase / QSqlQuery（SQLite 驱动随 Qt 提供）。
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Test Sql Concurrent)

qt_standard_project_setup()

# 源码统一为 UTF-8（无 BOM），MSVC 需显式指定，否则中文串按本地代码页解析会乱码。
if(MSVC)
    add_compile_options(/utf-8)
endif()

# 分组仅用于 IDE 中展示，便于团队协作定位文件。
set(COMMON_SOURCES
    src/common/appconstants.h
    src/common/apptypes.h
    src/common/apptypes.cpp
    src/common/appsettings.h
    src/common/appsettings.cpp
)

set(DOMAIN_SOURCES
    src/domain/domainmodels.h
)

set(SERVICE_SOURCES
    src/services/servicecontracts.h
    src/services/demoservices.h
    src/services/demoservices.cpp
    src/services/demopatients.h
    src/services/demopatients.cpp
    # C 的真实数据服务（第六阶段 C-02 / C-03 整改）：
    # IPatientService 落到 t_patient，IAssessmentService 以 ScaleStore 为底座。
    src/services/SqlPatientService.h
    src/services/SqlPatientService.cpp
    src/services/SqlAssessmentService.h
    src/services/SqlAssessmentService.cpp
)

set(APP_SOURCES
    src/app/imodule.h
    src/app/modulecontext.h
    src/app/modulecontext.cpp
    src/app/moduleregistry.h
    src/app/moduleregistry.cpp
    src/app/placeholdermodule.h
    src/app/placeholdermodule.cpp
    src/app/placeholderpage.h
    src/app/placeholderpage.cpp
    src/app/homepage.h
    src/app/homepage.cpp
    src/app/builtinmodules.h
    src/app/builtinmodules.cpp
    src/app/mainwindow.h
    src/app/mainwindow.cpp
    src/app/mainwindow.ui
)

# D 负责的临床资料与量表模块：IModule 适配层 + 一般资料页面初版。
set(CLINICAL_SOURCES
    src/scales/clinical/ClinicalDictionary.cpp
    src/scales/clinical/ClinicalDictionary.h
    src/scales/clinical/ClinicalAnswers.cpp
    src/scales/clinical/ClinicalAnswers.h
    src/scales/clinical/ClinicalModule.h
    src/scales/clinical/ClinicalModule.cpp
    src/scales/clinical/ClinicalRecordStore.cpp
    src/scales/clinical/ClinicalRecordStore.h
    src/scales/clinical/ClinicalModulePage.h
    src/scales/clinical/ClinicalModulePage.cpp
    src/scales/clinical/generalinfo/GeneralInfoData.h
    src/scales/clinical/generalinfo/GeneralInfoData.cpp
    src/scales/clinical/generalinfo/IGeneralInfoRepository.h
    src/scales/clinical/generalinfo/MockGeneralInfoRepository.h
    src/scales/clinical/generalinfo/MockGeneralInfoRepository.cpp
    src/scales/clinical/generalinfo/GeneralInfoPage.h
    src/scales/clinical/generalinfo/GeneralInfoPage.cpp
)

# 患者管理模块（B）：主题、通用控件、四个页面与查询界面。
# PatientModule 是接入主窗口的适配层，PatientModuleWindow 是可独立运行的演示壳。
# B-01 整改后患者数据统一经 IPatientService 读写（PatientServiceAdapter），
# 不再包含内存仓库 PatientStore。
set(PATIENT_UI_SOURCES
    src/ui/theme/Theme.h
    src/ui/theme/Theme.cpp
    src/ui/widgets/CommonWidgets.h
    src/ui/widgets/CommonWidgets.cpp
    src/ui/patient/Patient.h
    src/ui/patient/Patient.cpp
    src/ui/patient/PatientRules.h
    src/ui/patient/PatientRules.cpp
    src/ui/patient/PatientServiceAdapter.h
    src/ui/patient/PatientServiceAdapter.cpp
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

# IModule 适配层只挂在主程序上（依赖 ModuleContext），演示壳与测试直接构造
# PatientModuleWindow 并注入患者服务，避免测试被 APP 层依赖牵连。
set(PATIENT_MODULE_SOURCES
    src/ui/patient/PatientModule.h
    src/ui/patient/PatientModule.cpp
)

# 查询统计模块（B，第六阶段）：量表查询与量表统计两页。
# 答卷读取统一经 AssessmentQueryGateway：已注册 IAssessmentService 时走服务，
# 否则按 D 的口径回落到 C 的 ScaleStore 直读统一结果库，因此本组需要 DATA_SOURCES。
set(QUERY_UI_SOURCES
    src/ui/query/AssessmentQueryGateway.h
    src/ui/query/AssessmentQueryGateway.cpp
    src/ui/query/ScaleQueryPage.h
    src/ui/query/ScaleQueryPage.cpp
    src/ui/query/ScaleStatPage.h
    src/ui/query/ScaleStatPage.cpp
    src/ui/query/ScaleQueryWindow.h
    src/ui/query/ScaleQueryWindow.cpp
)

set(QUERY_MODULE_SOURCES
    src/ui/query/ScaleQueryModule.h
    src/ui/query/ScaleQueryModule.cpp
)

# 通用表单控件（B）：字段字典驱动，按 value_type 适配控件，含分页、计时、进度与复杂表格。
# 该层只依赖字典与 Qt Widgets，不直接访问数据库；明细行由 C 的写入层消费。
set(FORM_SOURCES
    src/ui/forms/FieldSpec.h
    src/ui/forms/FieldSpec.cpp
    src/ui/forms/AnswerValue.h
    src/ui/forms/AnswerValue.cpp
    src/ui/forms/FieldEditors.h
    src/ui/forms/FieldEditors.cpp
    src/ui/forms/FormWidgets.h
    src/ui/forms/FormWidgets.cpp
    src/ui/forms/PagedForm.h
    src/ui/forms/PagedForm.cpp
    src/ui/forms/ScaleFormWorkbench.h
    src/ui/forms/ScaleFormWorkbench.cpp
)

set(FORM_THEME_SOURCES
    src/ui/theme/Theme.h
    src/ui/theme/Theme.cpp
    src/ui/widgets/CommonWidgets.h
    src/ui/widgets/CommonWidgets.cpp
)

# C 负责的数据层：SQLite 连接、基础管理表 DAO、统一结果表写入层。
# schema.sql 与 scale_schema.sql 通过 Qt 资源编译进可执行文件，运行期以
# ":/db/..." 读取，不依赖当前工作目录。
set(DATA_SOURCES
    src/data/DbConnection.h
    src/data/DbConnection.cpp
    src/data/Dao.h
    src/data/Dao.cpp
    src/data/scale_records.h
    src/data/ScaleStore.h
    src/data/ScaleStore.cpp
)

# A 负责的角色界面层：登录门禁、医生工作站、患者填表端，以及叠加在 C 的数据层
# 之上的迁移补丁（账号 / 审计 / 待填任务 / 答案提供者）。只新增表，不改 C 的脚本。
set(ROLE_SOURCES
    src/roles/DemoSeedData.h
    src/roles/DemoSeedData.cpp
    src/roles/RoleDb.h
    src/roles/RoleDb.cpp
    src/roles/ResultExchange.h
    src/roles/ResultExchange.cpp
    src/roles/RoleVisitService.h
    src/roles/RoleVisitService.cpp
    src/roles/RoleWindow.h
    src/roles/RoleWindow.cpp
    src/roles/LoginPage.h
    src/roles/LoginPage.cpp
    src/roles/AdminShell.h
    src/roles/AdminShell.cpp
    src/roles/DoctorShell.h
    src/roles/DoctorShell.cpp
    src/roles/PatientShell.h
    src/roles/PatientShell.cpp
    src/roles/ResponseDialog.h
    src/roles/ResponseDialog.cpp
    src/roles/ScaleFormDialog.h
    src/roles/ScaleFormDialog.cpp
    src/roles/ShellUtil.h
    src/roles/ShellUtil.cpp
    src/roles/ThemeEngine.h
    src/roles/ThemeEngine.cpp
)

# E 负责的神经心理量表静态库：保持主窗口与量表页面解耦。
add_subdirectory(src/scales/neuropsych)

qt_add_executable(ADScaleSystem
    WIN32
    MACOSX_BUNDLE

    src/main.cpp
    ${COMMON_SOURCES}
    ${DOMAIN_SOURCES}
    ${SERVICE_SOURCES}
    ${APP_SOURCES}
    ${CLINICAL_SOURCES}
    ${PATIENT_UI_SOURCES}
    ${PATIENT_MODULE_SOURCES}
    ${QUERY_UI_SOURCES}
    ${QUERY_MODULE_SOURCES}
    ${FORM_SOURCES}
    ${DATA_SOURCES}
    ${ROLE_SOURCES}
)

# A 的迁移补丁脚本（账号 / 审计 / 待填任务 / 答案提供者），按版本号顺序执行。
# 资源别名 = 文件相对 BASE 的路径，因此 BASE 要指到 sql 目录，
# 运行期路径才是 :/auth-sql/001_auth_audit.sql。
qt_add_resources(ADScaleSystem "auth_migrations"
    PREFIX "/auth-sql"
    BASE src/auth/sql
    FILES src/auth/sql/001_auth_audit.sql
          src/auth/sql/002_fill_code_party.sql
)

# Inter 字体（Fontsource，SIL OFL 1.1）：只用于拉丁字母与数字，中文回退系统字体。
qt_add_resources(ADScaleSystem "role_fonts"
    PREFIX "/fonts"
    BASE resources/fonts
    FILES resources/fonts/inter-400.ttf
          resources/fonts/inter-500.ttf
          resources/fonts/inter-600.ttf
          resources/fonts/inter-700.ttf
)

qt_add_resources(ADScaleSystem "app_resources"
    PREFIX "/"
    BASE resources
    FILES resources/styles/app.qss
)

qt_add_resources(ADScaleSystem "clinical_mapping"
    PREFIX "/"
    BASE resources
    FILES resources/dict/field_mapping.csv
)

qt_add_resources(ADScaleSystem "app_dictionary"
    PREFIX "/"
    BASE resources
    FILES resources/dict/fields.csv
)

# 数据层脚本：本地启动初始化脚本 + 统一结果表一次性安装脚本。
qt_add_resources(ADScaleSystem "data_resources"
    PREFIX "/db"
    BASE src/data
    FILES src/data/schema.sql
    FILES src/data/scale_schema.sql
)

# v1.0.0 官方验收脚本：随程序打包，管理端「数据交换」在独立连接中执行。
qt_add_resources(ADScaleSystem "verify_script"
    PREFIX "/verify"
    BASE scripts
    FILES scripts/verify-sqlite.sql
)

target_include_directories(ADScaleSystem
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/src/app
        ${CMAKE_CURRENT_SOURCE_DIR}/src/roles
)

target_link_libraries(ADScaleSystem
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Sql
        Qt::Concurrent
        e_neuropsych
)

# Windows 下构建后自动把 Qt 与编译器运行库复制到 exe 同目录。
# 这样团队成员可以直接从 build 目录双击运行，无需在 PATH 中配置 Qt/MinGW。
# 否则会出现“找不到 libgcc_s_seh-1.dll / Qt6Core.dll”等系统错误。
if(WIN32)
    get_target_property(_qt_qmake_executable Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(_qt_bin_dir "${_qt_qmake_executable}" DIRECTORY)
    find_program(WINDEPLOYQT_EXECUTABLE
        NAMES windeployqt
        HINTS "${_qt_bin_dir}"
    )
    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET ADScaleSystem POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E env
                    "PATH=${_qt_bin_dir};$ENV{PATH}"
                    "${WINDEPLOYQT_EXECUTABLE}"
                    --compiler-runtime
                    --no-translations
                    --no-opengl-sw
                    "$<TARGET_FILE:ADScaleSystem>"
            COMMENT "Deploying Qt and compiler runtime libraries next to the executable..."
            VERBATIM
        )
    else()
        message(WARNING
            "windeployqt not found. The built exe may fail to start from Explorer "
            "with a missing-DLL error. Run windeployqt --compiler-runtime manually.")
    endif()
endif()

source_group("Common" FILES ${COMMON_SOURCES})
source_group("Domain" FILES ${DOMAIN_SOURCES})
source_group("Services" FILES ${SERVICE_SOURCES})
source_group("App" FILES ${APP_SOURCES})
source_group("Scales/Clinical (D)" FILES ${CLINICAL_SOURCES})
source_group("Data (C)" FILES ${DATA_SOURCES})

# ---------------------------------------------------------------------------
# D 模块（临床资料与临床量表）独立自测目标
# 说明：ADScaleSystem 已通过 ClinicalModule 接入导航；本目标保留用于
#       页面单独调试（不启动主窗口），合入正式程序后仍可作为回归工具。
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

source_group("Ui" FILES ${PATIENT_UI_SOURCES})
source_group("Ui/Forms (B)" FILES ${FORM_SOURCES})
source_group("Ui/Query (B)" FILES ${QUERY_UI_SOURCES} ${QUERY_MODULE_SOURCES})

# 患者模块独立演示程序：不依赖主窗口，便于单独验收界面，支持 --shots 批量导出截图。
qt_add_executable(ADScalePatientDemo
    WIN32
    MACOSX_BUNDLE

    src/ui/patient/demo_main.cpp
    src/services/servicecontracts.h
    src/services/demoservices.h
    src/services/demoservices.cpp
    src/services/demopatients.h
    src/services/demopatients.cpp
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

# 校验规则单元测试：纯控制台，不加载界面。
# 整改后患者数据经 IPatientService 读取，用例以演示服务作为数据源。
qt_add_executable(ADScaleRulesTest
    src/ui/patient/rules_test.cpp
    src/ui/patient/Patient.h
    src/ui/patient/Patient.cpp
    src/ui/patient/PatientRules.h
    src/ui/patient/PatientRules.cpp
    src/ui/patient/PatientServiceAdapter.h
    src/ui/patient/PatientServiceAdapter.cpp
    src/services/servicecontracts.h
    src/services/demoservices.h
    src/services/demoservices.cpp
    src/services/demopatients.h
    src/services/demopatients.cpp
)

target_include_directories(ADScaleRulesTest PRIVATE src)

target_link_libraries(ADScaleRulesTest PRIVATE Qt::Core)

# 患者服务层用例（B-01 整改新增）：验证界面适配层完全经 IPatientService 读写，
# 覆盖字段映射、增删改查、失败传播与接口向后兼容。
qt_add_executable(ADScalePatientServiceTest
    src/ui/patient/service_test.cpp
    src/ui/patient/Patient.h
    src/ui/patient/Patient.cpp
    src/ui/patient/PatientServiceAdapter.h
    src/ui/patient/PatientServiceAdapter.cpp
    src/services/servicecontracts.h
    src/services/demoservices.h
    src/services/demoservices.cpp
    src/services/demopatients.h
    src/services/demopatients.cpp
)

target_include_directories(ADScalePatientServiceTest PRIVATE src)

target_link_libraries(ADScalePatientServiceTest PRIVATE Qt::Core)

# 界面交互测试：向真实控件注入鼠标事件。
qt_add_executable(ADScaleUiTest
    src/ui/patient/ui_test.cpp
    src/services/servicecontracts.h
    src/services/demoservices.h
    src/services/demoservices.cpp
    src/services/demopatients.h
    src/services/demopatients.cpp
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

# ---------------------------------------------------------------------------
# D 模块第四阶段：主程序与独立演示共用量表定义及渲染器。
# ---------------------------------------------------------------------------
set(SCALEFORM_SOURCES
    src/scales/clinical/scaleform/ScaleDefinition.h
    src/scales/clinical/scaleform/ScaleDefinition.cpp
    src/scales/clinical/scaleform/ScaleFormWidget.h
    src/scales/clinical/scaleform/ScaleFormWidget.cpp
    src/scales/clinical/scaleform/ScaleLibrary.h
    src/scales/clinical/scaleform/ScaleLibrary.cpp
    src/scales/clinical/scaleform/IScaleAnswerStore.h
    src/scales/clinical/scaleform/MockScaleAnswerStore.h
    src/scales/clinical/scaleform/MockScaleAnswerStore.cpp
)

target_sources(ADScaleSystem PRIVATE ${SCALEFORM_SOURCES})

qt_add_executable(ScaleFormDemo
    src/scales/clinical/scaleform/demo_main.cpp
    ${SCALEFORM_SOURCES}
)

target_include_directories(ScaleFormDemo PRIVATE src)

target_link_libraries(ScaleFormDemo
    PRIVATE
        Qt::Core
        Qt::Widgets
)

# ---------------------------------------------------------------------------
# 通用表单控件（B）独立演示程序：字典驱动的分页表单、八种类型控件与复杂表格。
# 支持 --shots <目录> 批量导出截图，便于阶段报告与评审。
# ---------------------------------------------------------------------------
qt_add_executable(ADScaleFormsDemo
    WIN32
    MACOSX_BUNDLE

    src/ui/forms/demo_main.cpp
    ${FORM_SOURCES}
    ${FORM_THEME_SOURCES}
)

qt_add_resources(ADScaleFormsDemo "forms_demo_resources"
    PREFIX "/"
    BASE resources
    FILES resources/styles/app.qss
)

qt_add_resources(ADScaleFormsDemo "forms_demo_dictionary"
    PREFIX "/"
    BASE resources
    FILES resources/dict/fields.csv
)

target_include_directories(ADScaleFormsDemo PRIVATE src)

target_link_libraries(ADScaleFormsDemo
    PRIVATE
        Qt::Core
        Qt::Widgets
)

source_group("Scales/Clinical/ScaleForm (D)" FILES ${SCALEFORM_SOURCES})

# ---------------------------------------------------------------------------
# D 模块第四阶段交付物 2：SCD-Q9 数据驱动自测
# 读取 tests/data/scdq9_cases.json，核对定义层计分、独立参照与界面渲染器；
# 退出码 0 表示全部通过，可直接用于验收与回归。
# ---------------------------------------------------------------------------
qt_add_executable(ScaleFormSelfTest
    src/scales/clinical/scaleform/ScaleFormSelfTest.cpp
    ${SCALEFORM_SOURCES}
)

target_include_directories(ScaleFormSelfTest PRIVATE src)

target_link_libraries(ScaleFormSelfTest
    PRIVATE
        Qt::Core
        Qt::Widgets
)

target_compile_definitions(ScaleFormSelfTest
    PRIVATE
        SCDQ9_CASES="${CMAKE_CURRENT_SOURCE_DIR}/tests/data/scdq9_cases.json"
        PAST_HISTORY_CASES="${CMAKE_CURRENT_SOURCE_DIR}/tests/data/past_history_cases.json"
        PERSONAL_HISTORY_CASES="${CMAKE_CURRENT_SOURCE_DIR}/tests/data/personal_history_cases.json"
)

# ---------------------------------------------------------------------------
# 字段字典与答案模型单元测试：纯控制台，校验 943 个字段的解析、13 种
# answer_state、八种 value_type 的校验与 JSON 落库形态。
# ---------------------------------------------------------------------------
qt_add_executable(ADScaleFormsTest
    src/ui/forms/forms_test.cpp
    src/ui/forms/FieldSpec.h
    src/ui/forms/FieldSpec.cpp
    src/ui/forms/AnswerValue.h
    src/ui/forms/AnswerValue.cpp
)

target_include_directories(ADScaleFormsTest PRIVATE src)

target_compile_definitions(ADScaleFormsTest
    PRIVATE
        ADSCALE_DICT_CSV="${CMAKE_CURRENT_SOURCE_DIR}/resources/dict/fields.csv"
)

target_link_libraries(ADScaleFormsTest PRIVATE Qt::Core)

# ---------------------------------------------------------------------------
# 表单控件交互测试：向真实控件注入鼠标事件，覆盖分页、校验、缺失状态、
# 词语录入、计时器、复杂表格与进度控件。
# ---------------------------------------------------------------------------
qt_add_executable(ADScaleFormsUiTest
    src/ui/forms/forms_ui_test.cpp
    ${FORM_SOURCES}
    ${FORM_THEME_SOURCES}
)

qt_add_resources(ADScaleFormsUiTest "forms_ui_test_resources"
    PREFIX "/"
    BASE resources
    FILES resources/styles/app.qss
)

qt_add_resources(ADScaleFormsUiTest "forms_ui_test_dictionary"
    PREFIX "/"
    BASE resources
    FILES resources/dict/fields.csv
)

target_include_directories(ADScaleFormsUiTest PRIVATE src)

target_link_libraries(ADScaleFormsUiTest
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Test
)

# ---------------------------------------------------------------------------
# 查询统计模块（B）独立演示程序：在内存库里写入演示答卷，再渲染量表查询与
# 量表统计两页；支持 --shots <目录> 批量导出截图，便于阶段报告与评审。
# ---------------------------------------------------------------------------
qt_add_executable(ADScaleQueryDemo
    src/ui/query/demo_main.cpp
    src/services/servicecontracts.h
    ${QUERY_UI_SOURCES}
    ${FORM_THEME_SOURCES}
    ${DATA_SOURCES}
)

qt_add_resources(ADScaleQueryDemo "query_demo_db"
    PREFIX "/db"
    BASE src/data
    FILES src/data/schema.sql
    FILES src/data/scale_schema.sql
)

target_include_directories(ADScaleQueryDemo PRIVATE src)

target_link_libraries(ADScaleQueryDemo
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Sql
)

# ---------------------------------------------------------------------------
# 查询统计界面自测（B，第六阶段）：内存库写入统一结果表数据后驱动真实界面，
# 覆盖筛选、明细联动、统计汇总、跳转与无数据源提示；退出码 0 即通过。
# ---------------------------------------------------------------------------
qt_add_executable(ADScaleQueryUiTest
    src/ui/query/query_ui_test.cpp
    src/services/servicecontracts.h
    ${QUERY_UI_SOURCES}
    ${FORM_THEME_SOURCES}
    ${DATA_SOURCES}
)

qt_add_resources(ADScaleQueryUiTest "query_ui_test_db"
    PREFIX "/db"
    BASE src/data
    FILES src/data/schema.sql
    FILES src/data/scale_schema.sql
)

target_include_directories(ADScaleQueryUiTest PRIVATE src)

target_link_libraries(ADScaleQueryUiTest
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Sql
        Qt::Test
)

# ---------------------------------------------------------------------------
# C 模块第三阶段交付物：数据层自测执行器
# 临时目录真实建库，跑增删改查、幂等重启与基础管理表往返；退出码 0 即通过。
# ---------------------------------------------------------------------------
qt_add_executable(DbSelfTest
    src/data/db_selftest.cpp
    ${DATA_SOURCES}
)

qt_add_resources(DbSelfTest "db_test_resources"
    PREFIX "/db"
    BASE src/data
    FILES src/data/schema.sql
)

target_include_directories(DbSelfTest PRIVATE src)

target_link_libraries(DbSelfTest
    PRIVATE
        Qt::Core
        Qt::Sql
)

# ---------------------------------------------------------------------------
# C 模块第四五阶段交付物：量表结果写入层自测执行器
# 覆盖草稿不入库、首次生效、幂等重试、更正 revision 递增、作废级联、
# 缺失值落库与本地会话元数据；退出码 0 即通过。
# ---------------------------------------------------------------------------
qt_add_executable(ScaleStoreSelfTest
    src/data/scale_store_selftest.cpp
    ${DATA_SOURCES}
)

qt_add_resources(ScaleStoreSelfTest "scale_test_resources"
    PREFIX "/db"
    BASE src/data
    FILES src/data/schema.sql
    FILES src/data/scale_schema.sql
)

target_include_directories(ScaleStoreSelfTest PRIVATE src)

target_link_libraries(ScaleStoreSelfTest
    PRIVATE
        Qt::Core
        Qt::Sql
)

# ---------------------------------------------------------------------------
# C 模块第六阶段整改交付物：服务层自测执行器（C-02 / C-03）
# 覆盖 患者服务真实落库与脱敏标识、量表草稿/生效/更正/作废/过滤全链路；
# 退出码 0 即通过。
# ---------------------------------------------------------------------------
qt_add_executable(SqlServiceSelfTest
    src/data/sql_service_selftest.cpp
    ${DATA_SOURCES}
    ${SERVICE_SOURCES}
)

qt_add_resources(SqlServiceSelfTest "service_test_resources"
    PREFIX "/db"
    BASE src/data
    FILES src/data/schema.sql
    FILES src/data/scale_schema.sql
)

target_include_directories(SqlServiceSelfTest PRIVATE src)

target_link_libraries(SqlServiceSelfTest
    PRIVATE
        Qt::Core
        Qt::Sql
)

# ---------------------------------------------------------------------------
# E 模块 ESS 统一答案适配层测试：读取 tests/data/ess_cases.json，
# 逐例核对适配层的状态映射、结果行、上下文与往返转换。
# 只依赖 Qt Core，不链接 Widgets 或完整 E 模块。
# ---------------------------------------------------------------------------
qt_add_executable(EssAnswerSelfTest
    src/scales/neuropsych/ess/EssAnswerSelfTest.cpp
    src/scales/neuropsych/ess/EssAnswerAdapter.cpp
    src/scales/neuropsych/ess/EssData.cpp
    src/ui/forms/FieldSpec.cpp
    src/ui/forms/AnswerValue.cpp
)

target_include_directories(EssAnswerSelfTest PRIVATE src)

target_link_libraries(EssAnswerSelfTest PRIVATE Qt::Core)

target_compile_definitions(EssAnswerSelfTest
    PRIVATE
        ESS_CASES="${CMAKE_CURRENT_SOURCE_DIR}/tests/data/ess_cases.json"
        ESS_FIELDS="${CMAKE_CURRENT_SOURCE_DIR}/resources/dict/fields.csv"
)

# ---------------------------------------------------------------------------
# E 模块第六阶段整改 E-02/E-03：字典驱动适配层自测。
# 覆盖 17 个公共编码的字段总量、core 字段、合法样例转统一明细与回读、
# NA/未知选项、0 分有效值、多选顺序、计时字段与 MMSE 总分规则。
# ---------------------------------------------------------------------------
qt_add_executable(ENeuropsychAdapterSelfTest
    tests/neuropsych/ENeuropsychAdapterSelfTest.cpp
    tests/neuropsych/NeuropsychTestSupport.h
    src/scales/neuropsych/common/NeuropsychScaleCatalog.cpp
    src/scales/neuropsych/common/NeuropsychAnswerAdapter.cpp
    src/scales/neuropsych/common/NeuropsychScoring.cpp
    src/ui/forms/FieldSpec.cpp
    src/ui/forms/AnswerValue.cpp
)

target_include_directories(ENeuropsychAdapterSelfTest PRIVATE src)

target_link_libraries(ENeuropsychAdapterSelfTest PRIVATE Qt::Core)

target_compile_definitions(ENeuropsychAdapterSelfTest
    PRIVATE
        NEUROPSYCH_FIELDS="${CMAKE_CURRENT_SOURCE_DIR}/resources/dict/fields.csv"
        NEUROPSYCH_MAPPING="${CMAKE_CURRENT_SOURCE_DIR}/resources/dict/field_mapping.csv"
)

# ---------------------------------------------------------------------------
# E 模块第六阶段整改 E-02：统一库流水线 + 字典驱动页面集成自测。
# 17 个量表逐量走 ScaleStore（草稿→提交→回读→更正），并用真实页面验证
# 保存草稿、提交、载入、只读锁定以及 NA 选项 option_code 的落库。
# ---------------------------------------------------------------------------
qt_add_executable(ENeuropsychIntegrationSelfTest
    src/services/servicecontracts.h
    tests/neuropsych/ENeuropsychIntegrationSelfTest.cpp
    tests/neuropsych/NeuropsychTestSupport.h
    src/app/modulecontext.h
    src/app/modulecontext.cpp
    src/common/appsettings.h
    src/common/appsettings.cpp
    src/common/apptypes.cpp
    src/data/DbConnection.h
    src/data/DbConnection.cpp
    src/data/ScaleStore.h
    src/data/ScaleStore.cpp
    ${FORM_SOURCES}
    ${FORM_THEME_SOURCES}
)

qt_add_resources(ENeuropsychIntegrationSelfTest "e_integration_db_resources"
    PREFIX "/db"
    BASE src/data
    FILES src/data/schema.sql
    FILES src/data/scale_schema.sql
)

qt_add_resources(ENeuropsychIntegrationSelfTest "e_integration_dictionary"
    PREFIX "/"
    BASE resources
    FILES resources/dict/fields.csv
)

target_include_directories(ENeuropsychIntegrationSelfTest PRIVATE src)

target_link_libraries(ENeuropsychIntegrationSelfTest
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Sql
        e_neuropsych
)

target_compile_definitions(ENeuropsychIntegrationSelfTest
    PRIVATE
        NEUROPSYCH_FIELDS="${CMAKE_CURRENT_SOURCE_DIR}/resources/dict/fields.csv"
)

include(GNUInstallDirs)

# D：用真实临床页面、字典和 ScaleStore 验证草稿、提交与回读。
qt_add_executable(ClinicalIntegrationSelfTest
    tests/clinical/ClinicalIntegrationSelfTest.cpp
    ${CLINICAL_SOURCES} ${SCALEFORM_SOURCES} ${DATA_SOURCES}
    ${COMMON_SOURCES} ${SERVICE_SOURCES}
    src/app/modulecontext.cpp src/app/modulecontext.h
    src/ui/forms/FieldSpec.cpp src/ui/forms/AnswerValue.cpp
)
qt_add_resources(ClinicalIntegrationSelfTest "clinical_test_dict"
    PREFIX "/" BASE resources
    FILES resources/dict/fields.csv resources/dict/field_mapping.csv
)
qt_add_resources(ClinicalIntegrationSelfTest "clinical_test_db"
    PREFIX "/db" BASE src/data
    FILES src/data/schema.sql src/data/scale_schema.sql
)
target_include_directories(ClinicalIntegrationSelfTest PRIVATE src)
target_link_libraries(ClinicalIntegrationSelfTest PRIVATE Qt::Widgets Qt::Sql)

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

# 与正式角色入口共用源码及 Qt 资源，测试只打开临时数据库。
get_target_property(PHASE1_SOURCES ADScaleSystem SOURCES)
list(REMOVE_ITEM PHASE1_SOURCES src/main.cpp)
qt_add_executable(RoleWorkflowTest EXCLUDE_FROM_ALL
    tests/roles/RoleWorkflowTest.cpp
    ${PHASE1_SOURCES}
)
target_include_directories(RoleWorkflowTest PRIVATE src src/app src/roles)
target_link_libraries(RoleWorkflowTest PRIVATE Qt::Widgets Qt::Test Qt::Sql Qt::Concurrent e_neuropsych)
