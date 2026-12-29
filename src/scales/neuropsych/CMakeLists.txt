add_library(e_neuropsych STATIC
    mmse_model.h
    mmse_model.cpp
    common/NeuropsychScaleCatalog.h
    common/NeuropsychScaleCatalog.cpp
    common/NeuropsychAnswerAdapter.h
    common/NeuropsychAnswerAdapter.cpp
    common/NeuropsychScoring.h
    common/NeuropsychScoring.cpp
    common/NeuropsychScalePage.h
    common/NeuropsychScalePage.cpp
    common/NeuropsychModulePage.h
    common/NeuropsychModulePage.cpp
    ess/EssData.h
    ess/EssData.cpp
    ess/EssAnswerAdapter.h
    ess/EssAnswerAdapter.cpp
    ess/EssPage.h
    ess/EssPage.cpp
    e_neuropsych_module.h
    e_neuropsych_module.cpp
)

target_include_directories(e_neuropsych PUBLIC ${CMAKE_SOURCE_DIR}/src)

target_link_libraries(e_neuropsych
    PUBLIC
        Qt6::Core
        Qt6::Widgets
        Qt6::Sql
)
