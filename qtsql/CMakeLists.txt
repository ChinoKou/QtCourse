cmake_minimum_required(VERSION 3.19)
project(qtsql LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Sql)

qt_standard_project_setup()
set(CMAKE_AUTORCC ON)

qt_add_executable(qtsql
    WIN32 MACOSX_BUNDLE
    main.cpp
    idatabase.cpp
    idatabase.h
    masterview.cpp
    masterview.h
    masterview.ui
    loginview.cpp
    loginview.h
    loginview.ui
    welcomeview.cpp
    welcomeview.h
    welcomeview.ui
    patientview.cpp
    patientview.h
    patientview.ui
    patientdelegate.cpp
    patientdelegate.h
    patienteditview.cpp
    patienteditview.h
    patienteditview.ui
    departmentview.cpp
    departmentview.h
    departmentview.ui
    doctorview.cpp
    doctorview.h
    doctorview.ui
    historyview.cpp
    historyview.h
    historyview.ui
    res.qrc
)

target_include_directories(qtsql
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(qtsql
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Sql
)

install(TARGETS qtsql
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET qtsql
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
