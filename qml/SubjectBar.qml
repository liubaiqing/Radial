import QtQuick
import QtQuick.Layouts

// 元件环上方的学科栏：高 40、与环同宽，可横向滚动（规范 §6）
Rectangle {
    id: root
    height: 40
    radius: 20
    color: Theme.surface
    border.width: 1
    border.color: Theme.railBorder

    property var subjects: []
    property string current: ""
    signal picked(string subject)

    Flickable {
        id: flick
        anchors.fill: parent
        anchors.margins: 4
        contentWidth: row.width
        contentHeight: height
        flickableDirection: Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        RowLayout {
            id: row
            spacing: 3
            Repeater {
                model: root.subjects
                delegate: Rectangle {
                    objectName: "ringSubject-" + modelData
                    implicitHeight: 32
                    implicitWidth: Math.floor((flick.width-3*(root.subjects.length-1))/Math.max(1,root.subjects.length))
                    Layout.preferredHeight: 32
                    Layout.preferredWidth: implicitWidth
                    radius: 16
                    color: root.current === modelData ? Theme.ringTab : "transparent"
                    Text {
                        id: label
                        anchors.centerIn: parent
                        text: modelData
                        font.family: Theme.sans
                        font.pixelSize: 13
                        font.weight: root.current === modelData ? Font.DemiBold : Font.Normal
                        color: root.current === modelData ? Theme.contrastInk : Theme.exportInk
                    }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler {
                        onTapped: root.picked(modelData)
                    }
                }
            }
        }
        WheelHandler {
            onWheel: function (event) {
                flick.contentX = Math.max(0, Math.min(flick.contentWidth - flick.width,
                                                      flick.contentX - (event.angleDelta.y + event.angleDelta.x) * 0.6));
            }
        }
    }
}
