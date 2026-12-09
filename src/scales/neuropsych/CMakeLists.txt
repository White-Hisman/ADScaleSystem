add_library(e_neuropsych
    mmse_model.h
    mmse_model.cpp
    e_neuropsych_module.h
    e_neuropsych_module.cpp
)

target_link_libraries(e_neuropsych
    Qt6::Core
    Qt6::Widgets
)
