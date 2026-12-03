import QtQuick

// 右下快捷键帮助胶囊
Card {
    id: root
    width: 56
    height: 48
    radius: 24
    stroke: "#E4E1EF"
    signal clicked()

    Icon {
        anchors.centerIn: parent
        width: 18
        height: 18
        name: "keyboard"
        color: "#4A3E5B"
    }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    TapHandler { onTapped: root.clicked() }
}
