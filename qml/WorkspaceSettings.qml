import QtCore

Settings {
    objectName: "tracePreferences"
    property bool snap: false
    property bool guides: true
    property bool snapPoints: true
    property bool snapGrid: false
    property bool snapPixels: false
    property int snapTolerance: 6
    property int gridStep: 8
    property bool wheelZoom: false
    property int hold: 240
    property int gap: 320
    property url exportFolder: ""
    property string exportNaming: "timestamp"
    property string exportFormat: "svg"
    property int exportDpi: 192
    property bool exportTransparent: false
    property string shortcutOverrides: "{}"
    onSnapChanged: editor.workspaceChanged()
    onGuidesChanged: editor.workspaceChanged()
    onSnapPointsChanged: editor.workspaceChanged()
    onSnapGridChanged: editor.workspaceChanged()
    onSnapPixelsChanged: editor.workspaceChanged()
    onSnapToleranceChanged: editor.workspaceChanged()
    onGridStepChanged: editor.workspaceChanged()
    onWheelZoomChanged: editor.workspaceChanged()
    onHoldChanged: editor.workspaceChanged()
    onGapChanged: editor.workspaceChanged()
    onExportFolderChanged: editor.workspaceChanged()
    onExportNamingChanged: editor.workspaceChanged()
    onExportFormatChanged: editor.workspaceChanged()
    onExportDpiChanged: editor.workspaceChanged()
    onExportTransparentChanged: editor.workspaceChanged()
    onShortcutOverridesChanged: editor.workspaceChanged()
    property string recentProjects: "[]"
}
