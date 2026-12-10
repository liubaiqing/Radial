import QtQuick
import QtQuick.Layouts

// 视图与导出胶囊：323 × 54（规范 §2），无分隔线
Card {
    id: root
    width: 323
    height: 54
    radius: height / 2
    stroke: "#DBD8E6"

    property int zoomPercent: 100
    signal zoomOutClicked()
    signal zoomInClicked()
    signal zoomResetClicked()
    signal fitClicked()
    signal exportClicked()

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 7
        anchors.rightMargin: 7
        spacing: 6

        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "minus"; enabled: root.zoomPercent > 1; onClicked: root.zoomOutClicked() }
        Item {
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredWidth: 46
            Layout.preferredHeight: 20
            Text {
                anchors.centerIn: parent
                text: root.zoomPercent + "%"
                font.family: Theme.mono
                font.pixelSize: 13
                color: Theme.ink
            }
            TapHandler { onTapped: root.zoomResetClicked() }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
        }
        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "plus"; enabled: root.zoomPercent < 1600; onClicked: root.zoomInClicked() }
        IconButton { Layout.alignment: Qt.AlignVCenter; icon: "fullscreen"; onClicked: root.fitClicked() }

        Item { Layout.fillWidth: true; Layout.preferredHeight: 1 }

        Rectangle {
            id: exportButton
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredWidth: 104
            Layout.preferredHeight: 40
            radius: 20
            color: hover.hovered ? "#1C1730" : Theme.ink

            RowLayout {
                anchors.centerIn: parent
                spacing: 8
                Icon { Layout.alignment: Qt.AlignVCenter; Layout.preferredWidth: 16; Layout.preferredHeight: 16; name: "arrow-up-right"; color: "#FFFFFF"; weight: 2 }
                Text { Layout.alignment: Qt.AlignVCenter; text: "导出"; font.family: Theme.sans; font.pixelSize: 14; font.weight: Font.DemiBold; color: "#FFFFFF" }
            }
            HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: root.exportClicked() }
        }
    }
}
