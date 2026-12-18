qt_add_executable(ChatServer
    WIN32 MACOSX_BUNDLE
    main.cpp
    chatserver.cpp
    chatserver.h
    clientworker.cpp
    clientworker.h
    loghighlighter.cpp
    loghighlighter.h
    messagetask.cpp
    messagetask.h
    sessiondelegate.cpp
    sessiondelegate.h
    serverwindow.cpp
    serverwindow.h
    serverwindow.ui
    ../ChatCommon/res.qrc
)

target_include_directories(ChatServer
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(ChatServer
    PRIVATE
        Qt6::Core
        Qt6::Widgets
        Qt6::Network
        ChatCommon
)
