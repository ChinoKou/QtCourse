cmake_minimum_required(VERSION 3.19)
project(multi-thread LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Network)

qt_standard_project_setup()
set(CMAKE_AUTORCC ON)

add_subdirectory(ChatCommon)
add_subdirectory(ChatServer)
add_subdirectory(ChatClient)
