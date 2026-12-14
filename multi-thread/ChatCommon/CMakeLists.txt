add_library(ChatCommon INTERFACE)

target_include_directories(ChatCommon
    INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(ChatCommon
    INTERFACE
        Qt6::Core
)
