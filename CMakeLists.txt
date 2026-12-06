cmake_minimum_required(VERSION 3.21)
set(CMAKE_TOOLCHAIN_FILE "C:/Users/alex1/git/vcpkg/scripts/buildsystems/vcpkg.cmake" CACHE FILEPATH "vcpkg toolchain")
set(VCPKG_TARGET_TRIPLET "x64-windows" CACHE STRING "vcpkg triplet")
project(EasyMCUEmulator LANGUAGES CXX)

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
find_package(Qt5 REQUIRED COMPONENTS Core Gui Widgets)

set(SOURCES
    src/main.cpp
    src/include/emulator.h
    src/include/memory_widget.h
    src/include/video_widget.h

    src/emulator.cpp
    src/memory_widget.cpp
    src/video_widget.cpp

    src/ui/emulator.ui
    src/resources/resources.qrc
)


add_executable(EasyMCUEmulator ${SOURCES})
target_include_directories(EasyMCUEmulator PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/include")
target_include_directories(EasyMCUEmulator PRIVATE
    "C:/Users/alex1/git/EasyMCU/src/include"
)
if(WIN32)
    add_custom_command(TARGET EasyMCUEmulator POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "C:/Users/alex1/git/EasyMCU/build/$<CONFIG>/EasyMCU.dll" "$<TARGET_FILE_DIR:EasyMCUEmulator>"
        VERBATIM)
endif()
set_property(TARGET EasyMCUEmulator PROPERTY AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/src/ui")
target_link_libraries(EasyMCUEmulator PRIVATE
    Qt5::Core
    Qt5::Gui
    Qt5::Widgets
    "C:/Users/alex1/git/EasyMCU/build/$<CONFIG>/EasyMCU.lib"
)
