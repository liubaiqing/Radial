import QtQuick

// 视图与导出胶囊
Card {
    id: root
    height: Theme.pillHeight
    width: row.implicitWidth + 14
    radius: height / 2
    stroke: "#DBD8E6"

    property int zoomPercent: 100
    signal zoomOutClicked()
    signal zoomInClicked()
    signal zoomResetClicked()
    signal fitClicked()
    signal exportClicked()

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 6

        IconButton {
            icon: "minus"
            enabled: root.zoomPercent > 60
            onClicked: root.zoomOutClicked()
        }
        Text {
            width: 46
            horizontalAlignment: Text.AlignHCenter
            text: root.zoomPercent + "%"
            font.family: Theme.mono
            font.pixelSize: 13
            color: Theme.ink
            anchors.verticalCenter: parent.verticalCenter
        }
        IconButton {
            icon: "plus"
            enabled: root.zoomPercent < 140
            onClicked: root.zoomInClicked()
        }
        IconButton {
            icon: "maximize"
            onClicked: root.fitClicked()
        }
        Rectangle { width: 1; height: 20; color: Theme.divider }

        Rectangle {
            id: exportButton
            width: exportRow.implicitWidth + 34
            height: 40
            radius: 20
            color: hover.hovered ? "#1C1730" : Theme.ink
            anchors.verticalCenter: parent.verticalCenter

            Row {
                id: exportRow
                anchors.centerIn: parent
                spacing: 8
                Icon { width: 16; height: 16; name: "arrow-up-right"; color: "#FFFFFF"; weight: 2; anchors.verticalCenter: parent.verticalCenter }
                Text {
                    text: "导出"
                    font.family: Theme.sans
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    color: "#FFFFFF"
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
            HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: root.exportClicked() }
        }
    }
}
