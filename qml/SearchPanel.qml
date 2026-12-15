import QtQuick
import QtQuick.Layouts

// Ctrl+K 全量元件搜索（104 个母版 + 8 个会话元件）
Card {
    id: root
    width: 380
    height: 68 + list.contentHeight
    radius: 16
    stroke: Theme.menuBorder
    elevation: 1.5

    property QtObject backend
    property var results: []
    signal picked(string name)
    signal closed()

    function refresh(query) {
        results = backend ? backend.searchComponents(query) : [];
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 36
            radius: 8
            color: Theme.surface
            border.width: 1
            border.color: input.activeFocus ? Theme.inputFocus : Theme.inputOutline
            TextInput {
                id: input
                anchors.fill: parent
                anchors.margins: 8
                verticalAlignment: TextInput.AlignVCenter
                font.family: Theme.sans
                font.pixelSize: 14
                color: Theme.ink
                onTextChanged: root.refresh(text)
                onAccepted: if (root.results.length > 0) root.picked(root.results[0].name)
                Keys.onEscapePressed: root.closed()
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(320, contentHeight)
            clip: true
            model: root.results
            delegate: Rectangle {
                width: list.width
                height: 30
                radius: 7
                color: itemHover.hovered ? Theme.sector : "transparent"
                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.name + "　·　" + modelData.group
                    font.family: Theme.sans
                    font.pixelSize: 12
                    color: Theme.searchInk
                }
                HoverHandler { id: itemHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: root.picked(modelData.name) }
            }
        }
    }
    onVisibleChanged: if (visible) { input.text = ""; input.forceActiveFocus() }
}
