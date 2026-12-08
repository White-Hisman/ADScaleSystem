add_library(e_neuropsych
    mmse_model.h
    mmse_model.cpp
)

target_link_libraries(e_neuropsych
    Qt6::Core
)
