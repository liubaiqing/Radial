import QtQuick
import QtQuick.Layouts

// 属性浮层：位置、尺寸、颜色、线宽、字体、公式开关、元件参数
Card {
    id: root
    width: 300
    height: content.implicitHeight + 28
    radius: 18
    stroke: "#DCD8E7"
    elevation: 1.4

    property QtObject backend
    property var info: ({})
    signal closed()

    function refresh() { info = backend ? backend.selectionInfo() : ({}) }

    function commit(fields) {
        if (!info.id)
            return;
        const request = { op: "update", id: info.id };
        for (const key in fields)
            request[key] = fields[key];
        backend.command(request);
        root.refresh();
    }

    ColumnLayout {
        id: content
        anchors.fill: parent
        anchors.margins: 14
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Text { text: "对象属性"; font.family: Theme.sans; font.pixelSize: 15; font.weight: Font.DemiBold; color: Theme.ink; Layout.fillWidth: true }
            Text { text: "×"; font.pixelSize: 18; color: "#6A6080"; HoverHandler { cursorShape: Qt.PointingHandCursor } TapHandler { onTapped: root.closed() } }
        }
        Text {
            Layout.fillWidth: true
            text: root.info.label ? root.info.label : "未选择对象"
            font.family: Theme.sans
            font.pixelSize: 12
            color: "#635D7E"
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.divider }

        GridLayout {
            Layout.fillWidth: true
            columns: 4
            rowSpacing: 6
            columnSpacing: 8
            visible: root.info.count === 1

            Text { text: "X"; font.family: Theme.mono; font.pixelSize: 12; color: "#635D7E" }
            Field { value: Math.round(root.info.x || 0); onCommitted: (v) => root.commit({ x: v }) }
            Text { text: "Y"; font.family: Theme.mono; font.pixelSize: 12; color: "#635D7E" }
            Field { value: Math.round(root.info.y || 0); onCommitted: (v) => root.commit({ y: v }) }

            Text { text: root.info.type === "text" || root.info.type === "formula" ? "字号" : "尺寸"; font.family: Theme.sans; font.pixelSize: 12; color: "#635D7E" }
            Field { value: Number(root.info.size || 1).toFixed(2); onCommitted: (v) => root.commit({ size: v }) }
            Text { text: "线宽"; font.family: Theme.sans; font.pixelSize: 12; color: "#635D7E" }
            Field { value: Number(root.info.width || 1.7).toFixed(1); onCommitted: (v) => root.commit({ width: v }) }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: root.info.count === 1
            Text { text: "描边"; font.family: Theme.sans; font.pixelSize: 12; color: "#635D7E" }
            ColorField { current: root.info.strokeName || "#233454"; onPicked: (c) => root.commit({ stroke: c }) }
            Text { text: "填充"; font.family: Theme.sans; font.pixelSize: 12; color: "#635D7E" }
            ColorField { current: root.info.hasFill ? root.info.fillName : "#E8DEF9"; onPicked: (c) => root.commit({ fill: c }) }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: root.info.count === 1 && (root.info.type === "text" || root.info.type === "formula")
            Text { text: "公式"; font.family: Theme.sans; font.pixelSize: 12; color: "#635D7E" }
            Rectangle {
                implicitWidth: 40; implicitHeight: 22; radius: 11
                color: root.info.type === "formula" ? Theme.accent : "#D9D5E4"
                Rectangle {
                    width: 18; height: 18; radius: 9; y: 2
                    x: root.info.type === "formula" ? 20 : 2
                    color: "#FFFFFF"
                }
                TapHandler { onTapped: root.commit({ mode: root.info.type === "formula" ? "text" : "formula" }) }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: root.info.count === 1
            Repeater {
                model: [["左对齐", { op: "align", axis: "left" }],
                        ["居中", { op: "align", axis: "center" }],
                        ["翻转", { op: "flip" }],
                        ["复制", { op: "copy", dx: 16, dy: 16 }]]
                delegate: Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 28
                    radius: 14
                    color: actHover.hovered ? "#EFECF5" : "transparent"
                    border.width: 1
                    border.color: "#DDDAEC"
                    Text { anchors.centerIn: parent; text: modelData[0]; font.family: Theme.sans; font.pixelSize: 12; color: "#514A64" }
                    HoverHandler { id: actHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: { backend.command(modelData[1]); root.refresh() } }
                }
            }
        }

        component Field: Rectangle {
            id: field
            Layout.fillWidth: true
            implicitHeight: 28
            radius: 7
            color: "#FFFFFF"
            border.width: 1
            border.color: entry.activeFocus ? "#7754AE" : "#CBD4DF"
            property var value
            signal committed(var v)
            TextInput {
                id: entry
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                verticalAlignment: TextInput.AlignVCenter
                text: field.value !== undefined ? String(field.value) : ""
                font.family: Theme.mono
                font.pixelSize: 12
                color: Theme.ink
                selectByMouse: true
                onEditingFinished: {
                    const number = Number(text);
                    if (!isNaN(number))
                        field.committed(number);
                }
            }
        }

        component ColorField: Rectangle {
            id: swatch
            implicitWidth: 30
            implicitHeight: 24
            radius: 12
            color: current && current !== "none" ? current : "#E8DEF9"
            border.width: 1
            border.color: "#C4BED2"
            property string current
            signal picked(string color)
            TapHandler {
                onTapped: {
                    const next = Qt.darker(swatch.color, 1.35);
                    swatch.picked(next.toString());
                }
            }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
        }
    }
}
