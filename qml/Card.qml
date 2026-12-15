import QtQuick

// 浮动胶囊 / 白色卡片：白底 + 细边 + 轻投影（分层模拟，避免着色器开销）
Item {
    id: root
    property color fill: Theme.surface
    property color stroke: "transparent"
    property real radius: height / 2
    property real elevation: 1.0
    default property alias content: face.data

    Rectangle {
        anchors.fill: face
        anchors.margins: -1
        anchors.topMargin: 2
        radius: root.radius + 1
        color: Theme.shadowInk
        opacity: 0.055 * root.elevation
    }
    Rectangle {
        anchors.fill: face
        anchors.topMargin: 4
        radius: root.radius + 4
        color: Theme.shadowInk
        opacity: 0.04 * root.elevation
    }
    Rectangle {
        id: face
        anchors.fill: parent
        radius: root.radius
        color: root.fill
        border.width: root.stroke.a > 0 ? 1 : 0
        border.color: root.stroke
        clip: true
        MouseArea {
            z: -1
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onWheel: wheel => wheel.accepted = true
        }
    }
}
