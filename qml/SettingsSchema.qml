pragma Singleton
import QtQml

QtObject {
    readonly property var ranges: ({hold:[120,800],gap:[160,900],gridStep:[1,256],snapTolerance:[1,24]})
    readonly property var choices: ({exportNaming:["timestamp","compact-time","project-board"],exportFormat:["png","svg","pdf","jpg"],exportDpi:[96,192,300]})
}
