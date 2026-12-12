cmake_minimum_required(VERSION 3.21)
set(CMAKE_TOOLCHAIN_FILE "C:/Users/alex1/git/vcpkg/scripts/buildsystems/vcpkg.cmake" CACHE FILEPATH "vcpkg toolchain")
set(VCPKG_TARGET_TRIPLET "x64-windows" CACHE STRING "vcpkg triplet")
project(EMCUDebugger LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
list(PREPEND CMAKE_PREFIX_PATH "C:/Qt/5.15.2/msvc2019_64/lib/cmake/Qt5")
set(Qt5_DIR "C:/Qt/5.15.2/msvc2019_64/lib/cmake/Qt5" CACHE PATH "Qt package directory")
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

set(Qt5Gui_DIR "C:/Qt/5.15.2/msvc2019_64/lib/cmake/Qt5Gui" CACHE PATH "Qt component directory")
set(Qt5_DIR "C:/Qt/5.15.2/msvc2019_64/lib/cmake/Qt5" CACHE PATH "Qt package directory")
set(Qt5Core_DIR "C:/Qt/5.15.2/msvc2019_64/lib/cmake/Qt5Core" CACHE PATH "Qt component directory")
set(Qt5_DIR "C:/Qt/5.15.2/msvc2019_64/lib/cmake/Qt5" CACHE PATH "Qt package directory")
set(Qt5Widgets_DIR "C:/Qt/5.15.2/msvc2019_64/lib/cmake/Qt5Widgets" CACHE PATH "Qt component directory")
set(Qt5_DIR "C:/Qt/5.15.2/msvc2019_64/lib/cmake/Qt5" CACHE PATH "Qt package directory")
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
target_include_directories(EMCUDebugger PRIVATE
    "C:/Users/alex1/git/emcu/core/src/include"
)
if(WIN32)
    add_custom_command(TARGET EMCUDebugger POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "C:/Users/alex1/git/emcu/core/build/$<CONFIG>/EMCU.dll" "$<TARGET_FILE_DIR:EMCUDebugger>"
        VERBATIM)
endif()
set_property(TARGET EMCUDebugger PROPERTY AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/src/ui")
target_link_libraries(EMCUDebugger PRIVATE
    Qt5::Core
    Qt5::Gui
    Qt5::Widgets
    Qt5::SerialPort
    "C:/Users/alex1/git/emcu/core/build/$<CONFIG>/EMCU.lib"
)
