import QtQuick
import QtQuick.Layouts

// 胶囊内的短竖线分组符：1 × 20，在 RowLayout 中始终垂直居中
Rectangle {
    implicitWidth: 1
    implicitHeight: 20
    Layout.preferredWidth: 1
    Layout.preferredHeight: 20
    Layout.alignment: Qt.AlignVCenter
    color: Theme.divider
}
