qt_add_executable(ChatClient
    WIN32 MACOSX_BUNDLE
    main.cpp
    chatclient.cpp
    chatclient.h
    clientwindow.cpp
    clientwindow.h
    clientwindow.ui
)

target_include_directories(ChatClient
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(ChatClient
    PRIVATE
        Qt6::Core
        Qt6::Widgets
        Qt6::Network
        ChatCommon
)
