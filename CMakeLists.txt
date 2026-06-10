cmake_minimum_required(VERSION 3.16)
project(FiniteAutomataSimulator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Find Qt6 (fallback to Qt5 if needed)
find_package(Qt6 COMPONENTS Core Gui Widgets QUIET)
if(NOT Qt6_FOUND)
    find_package(Qt5 5.15 COMPONENTS Core Gui Widgets REQUIRED)
    set(QT_VERSION_MAJOR 5)
else()
    set(QT_VERSION_MAJOR 6)
endif()

set(SOURCES
    src/main.cpp
    src/Automaton.cpp
    src/Parser.cpp
    src/Simulator.cpp
    src/GraphRenderer.cpp
    src/MainWindow.cpp
)

set(HEADERS
    src/Automaton.h
    src/Parser.h
    src/Simulator.h
    src/GraphRenderer.h
    src/MainWindow.h
)

add_executable(automata_sim ${SOURCES} ${HEADERS})

if(QT_VERSION_MAJOR EQUAL 6)
    target_link_libraries(automata_sim PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets)
else()
    target_link_libraries(automata_sim PRIVATE Qt5::Core Qt5::Gui Qt5::Widgets)
endif()

# Platform-specific
if(WIN32)
    set_target_properties(automata_sim PROPERTIES WIN32_EXECUTABLE TRUE)
endif()
if(APPLE)
    set_target_properties(automata_sim PROPERTIES MACOSX_BUNDLE TRUE)
endif()

target_include_directories(automata_sim PRIVATE src)
