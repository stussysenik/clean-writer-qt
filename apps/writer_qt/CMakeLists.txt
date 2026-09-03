cmake_minimum_required(VERSION 3.24)
project(writer_qt VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

# Qt 6 Quick + QML modules.
find_package(Qt6 6.4 REQUIRED COMPONENTS Quick Controls2)

# The engine is a header-only C++ target in src/kernel/include.
set(ENGINE_INC ${CMAKE_SOURCE_DIR}/../../src/kernel/include)

qt_standard_project_setup(REQUIRES 6.4)

set(QML_SOURCES
    qml/main.qml
    qml/components/Editor.qml
    qml/components/SongPanel.qml
    qml/components/ThemeSwatches.qml
    qml/components/Ribbon.qml
    qml/components/SyntaxPanel.qml
    qml/components/Toolbar.qml
    qml/components/CommandPalette.qml
    qml/components/Journal.qml
    qml/components/ThemeCustomizer.qml
)

qt_add_executable(writer_qt
    src/main.cpp
    src/writer_engine.cpp
    src/writer_engine.h
)

# QML module — QML_FILES are embedded into the binary so it runs standalone.
qt_add_qml_module(writer_qt
    URI CleanWriter
    VERSION 1.0
    QML_FILES ${QML_SOURCES}
)

target_include_directories(writer_qt PRIVATE src ${ENGINE_INC})

target_link_libraries(writer_qt PRIVATE
    Qt6::Quick
    Qt6::Controls2
)

# Install rules.
install(TARGETS writer_qt BUNDLE DESTINATION . DESTINATION ${CMAKE_INSTALL_BINDIR})
