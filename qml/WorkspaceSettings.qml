import QtQml
import QtCore

Settings {
    id: preferences
    location: typeof isolatedSettingsUrl==="undefined" ? "" : isolatedSettingsUrl
    objectName: "tracePreferences"
    property string theme: SettingsSchema.defaults.theme
    function notifyWorkspace() { editor.workspaceChanged() }
    Component.onCompleted: {
        // Recent files are derived from project actions, not editable preferences.
        for (const key of Object.keys(SettingsSchema.defaults)) {
            if (key !== "recentProjects")
                preferences[key + "Changed"].connect(notifyWorkspace)
        }
        if (!SettingsSchema.valid("theme",theme)) theme=SettingsSchema.defaults.theme
    }
    property int cursorSize: SettingsSchema.defaults.cursorSize
    property bool cursorFollow: SettingsSchema.defaults.cursorFollow
    property bool cursorBadges: SettingsSchema.defaults.cursorBadges
    property bool snapMarkers: SettingsSchema.defaults.snapMarkers
    property bool liveParameters: SettingsSchema.defaults.liveParameters
    property bool cursorContrast: SettingsSchema.defaults.cursorContrast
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
    property string recentProjects: SettingsSchema.defaults.recentProjects
}
