import QtQml
import QtCore

Settings {
    location: typeof isolatedSettingsUrl==="undefined" ? "" : isolatedSettingsUrl
    objectName: "tracePreferences"
    property string theme: SettingsSchema.defaults.theme
    onThemeChanged: editor.workspaceChanged()
    Component.onCompleted: {
        if (!SettingsSchema.valid("theme",theme)) theme=SettingsSchema.defaults.theme
    }
    property int cursorSize: SettingsSchema.defaults.cursorSize
    onCursorSizeChanged: editor.workspaceChanged()
    property bool cursorFollow: SettingsSchema.defaults.cursorFollow
    onCursorFollowChanged: editor.workspaceChanged()
    property bool cursorBadges: SettingsSchema.defaults.cursorBadges
    onCursorBadgesChanged: editor.workspaceChanged()
    property bool snapMarkers: SettingsSchema.defaults.snapMarkers
    onSnapMarkersChanged: editor.workspaceChanged()
    property bool cursorContrast: SettingsSchema.defaults.cursorContrast
    onCursorContrastChanged: editor.workspaceChanged()
    property bool snap: SettingsSchema.defaults.snap
    property bool guides: SettingsSchema.defaults.guides
    property bool snapPoints: SettingsSchema.defaults.snapPoints
    property bool showGrid: SettingsSchema.defaults.showGrid
    property bool snapGrid: SettingsSchema.defaults.snapGrid
    property bool snapPixels: SettingsSchema.defaults.snapPixels
    property int snapTolerance: SettingsSchema.defaults.snapTolerance
    property int gridStep: SettingsSchema.defaults.gridStep
    property bool wheelZoom: SettingsSchema.defaults.wheelZoom
    property int hold: SettingsSchema.defaults.hold
    property int gap: SettingsSchema.defaults.gap
    property url exportFolder: SettingsSchema.defaults.exportFolder
    property string exportNaming: SettingsSchema.defaults.exportNaming
    property string exportFormat: SettingsSchema.defaults.exportFormat
    property int exportDpi: SettingsSchema.defaults.exportDpi
    property bool exportTransparent: SettingsSchema.defaults.exportTransparent
    property string shortcutOverrides: SettingsSchema.defaults.shortcutOverrides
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
    property string recentProjects: SettingsSchema.defaults.recentProjects
}
