cmake_minimum_required(VERSION 3.21)
project(trace VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Svg Network PrintSupport Concurrent)
qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(trace WIN32
    src/main.cpp
    tests/desktop.cpp
    src/core/item.cpp
    src/core/pathjoin.cpp
    src/core/pathedit.cpp
    src/geometry/array.cpp
    src/geometry/boolean.cpp
    src/services/library.cpp
    src/core/document.cpp
    src/rendering/artwork.cpp
    src/rendering/ink.cpp
    src/rendering/toolcursor.cpp
    src/tools/drawing.cpp
    src/tools/selectiondrag.cpp
    src/services/export.cpp
    src/core/documentlayers.cpp
    src/qmlapi/backend.cpp
    src/qmlapi/boarditem.cpp
    src/qmlapi/boardcursor.cpp
    src/qmlapi/windowpointer.h
    src/qmlapi/snapping.cpp
    src/workspace/projectstate.cpp
    src/commands/registry.cpp
    src/commands/items.cpp
    src/commands/query.cpp
    src/commands/project.cpp
    src/commands/layers.cpp
    src/commands/clipboard.cpp
    src/commands/geometry.cpp
    src/commands/selection.cpp
    src/cli/server.cpp
    src/interaction/controller.cpp
    src/rkeyfilter.cpp
    src/services/formula.cpp)

target_include_directories(trace PRIVATE src)
target_compile_definitions(trace PRIVATE TRACE_VERSION="${PROJECT_VERSION}" TRACE_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

target_link_libraries(trace PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2
    Qt6::Svg Qt6::Network Qt6::PrintSupport Qt6::Concurrent)

set_source_files_properties(qml/ThemeCatalog.qml qml/SettingsSchema.qml qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

set_source_files_properties(tests/WorkspaceTests.js PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE QT_RESOURCE_ALIAS "qml/WorkspaceTests.js")
qt_add_qml_module(trace
    URI Trace
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        tests/WorkspaceTests.js
        qml/SettingsSchema.qml
        qml/WorkspaceController.qml
        qml/WorkspaceSettings.qml
        qml/TraceDialog.qml
        qml/PreferencesDialog.qml
        qml/NumberField.qml
        qml/NumericInput.qml
        qml/PreferenceSwitch.qml
        qml/Main.qml
        qml/ContextHint.qml
        qml/HintRules.js
        qml/Theme.qml
        qml/ThemeCatalog.qml
        qml/AppearancePanel.qml
        qml/Icon.qml
        qml/IconData.js
        qml/Card.qml
        qml/Sep.qml
        qml/IconButton.qml
        qml/DockButton.qml
        qml/DotBackground.qml
        qml/BrandMark.qml
        qml/DocPill.qml
        qml/ViewPill.qml
        qml/WindowButtons.qml
        qml/LeftRail.qml
        qml/KeysPanel.qml
        qml/ToolDock.qml
        qml/PageTag.qml
        qml/AttrBar.qml
        qml/Ring.qml
        qml/SubjectBar.qml
        qml/RingHost.qml
        qml/TextPanel.qml
        qml/LayersPanel.qml
        qml/ColorPicker.qml
        qml/StrokeButtons.qml
        qml/StrokeEditor.qml
        qml/StylePanel.qml
        qml/FileMenu.qml
        qml/ObjectMenu.qml
        qml/OperationSymbol.qml
        qml/ArrayDialog.qml
        qml/TraceMenu.qml
        qml/MenuEntry.qml
        qml/MenuRule.qml
        qml/ExportMenu.qml
        qml/ExportCrop.qml
        qml/SearchPanel.qml)

set_target_properties(trace PROPERTIES
    OUTPUT_NAME "Radial"
    MACOSX_BUNDLE OFF)

install(TARGETS trace RUNTIME DESTINATION .)

qt_add_resources(trace branding PREFIX "/" FILES assets/branding/radial.ico)
if(MINGW)
    # Keep paths containing spaces out of windres's preprocessor arguments.
    set(icon_obj "${CMAKE_CURRENT_BINARY_DIR}/radial-icon.obj")
    add_custom_command(OUTPUT "${icon_obj}"
        COMMAND "${CMAKE_RC_COMPILER}" --preprocessor=cpp.exe -O coff radial.rc "${icon_obj}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/assets/branding"
        DEPENDS assets/branding/radial.rc assets/branding/radial.ico VERBATIM)
    target_sources(trace PRIVATE "${icon_obj}")
elseif(WIN32)
    target_sources(trace PRIVATE assets/branding/radial.rc)
endif()
