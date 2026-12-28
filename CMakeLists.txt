cmake_minimum_required(VERSION 3.21)
project(EMCUDebugger LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(WIN32)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bin")
endif()

if(NOT TARGET EMCU)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../core" core)
endif()

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt5 REQUIRED COMPONENTS Core Gui Widgets SerialPort)

set(SOURCES
    src/main.cpp

    src/include/emulator.h
    src/include/memory_widget.h
    src/include/video_widget.h
    src/include/IEMCUBackend.h
    src/include/EMCU_HW.h

    src/emulator.cpp
    src/EMCU_HW.cpp
    src/memory_widget.cpp
    src/video_widget.cpp
    src/IEMCUBackend.cpp

    src/ui/emulator.ui
    src/resources/resources.qrc
)

add_executable(EMCUDebugger ${SOURCES})

target_include_directories(EMCUDebugger PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/include")

set_property(TARGET EMCUDebugger PROPERTY AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/src/ui")

target_link_libraries(EMCUDebugger PRIVATE
    EMCU
    Qt5::Core
    Qt5::Gui
    Qt5::Widgets
    Qt5::SerialPort
)