import QtQuick
import QtQuick.Controls as C

C.Popup {
    id: root
    signal previewStarted()
    signal colorPreviewed(color value, real opacity, var fields)
    property bool pickedColor: false
    property real originalOpacity: 1
    signal previewFinished(bool keep)
    property color currentColor: Theme.artInk
    property real opacityValue: 1
    property real hue: 0.61
    property real saturation: 0.48
    property real brightness: 0.33
    readonly property color preview: Qt.hsva(hue,saturation,brightness,1)
    property bool previewing: false
    property bool applying: false
    property real opacityBeforeScrub: 1
    width: 326
    height: 370
    padding: 14
    focus: true
    modal: true
    dim: false
    closePolicy: C.Popup.CloseOnEscape | C.Popup.CloseOnPressOutside
    function begin(c,alpha) {
        root.currentColor=c
        pickedColor=false
        originalOpacity=alpha
        hue=c.hsvHue<0 ? 0 : c.hsvHue
        saturation=c.hsvSaturation
        brightness=c.hsvValue
        opacityValue=alpha
        applying=false
        open()
    }
    function previewColor(colorInput=true) {
        if (colorInput) pickedColor=true
        // Each preview starts from the transaction snapshot. Send the cumulative edits.
        const fields={}
        if (pickedColor) fields.stroke=preview.toString()
        if (Math.abs(opacityValue-originalOpacity)>1e-8) fields.opacity=opacityValue
        if (!pickedColor && fields.opacity===undefined) {
            if (previewing) { previewing=false; previewFinished(false) }
            return
        }
        if (!previewing) { previewing=true; previewStarted() }
        colorPreviewed(pickedColor ? preview : currentColor,opacityValue,fields)
    }
    function updateOpacity(value) {
        if (value===opacityValue) return
        opacityValue=value
        previewColor(false)
    }
    onAboutToHide: {
        if (previewing) {
            previewing=false
            previewFinished(applying)
        }
    }
    function hex(c) {
        return "#"+[c.r,c.g,c.b].map(v=>Math.round(v*255).toString(16).padStart(2,"0")).join("").toUpperCase()
    }
    background: Rectangle { color:Theme.surface; radius:16; border.color:Theme.divider }
    Column {
        anchors.fill: parent
        spacing: 9
        Text { text:"颜色"; font.family:Theme.sans; font.weight:Font.DemiBold; font.pixelSize:15; color:Theme.ink }
        Item {
            width: parent.width
            height: 124
            Rectangle {
                anchors.fill: parent;radius:8
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position:0;color:"white" }
                    GradientStop { position:1;color:Qt.hsva(root.hue,1,1,1) }
                }
            }
            Rectangle {
                anchors.fill: parent;radius:8
                gradient: Gradient {
                    GradientStop { position:0;color:"transparent" }
                    GradientStop { position:1;color:"black" }
                }
            }
            Rectangle {
                x:root.saturation*parent.width-width/2;y:(1-root.brightness)*parent.height-height/2
                width:12;height:12;radius:6;color:root.preview;border.color:Theme.surface;border.width:2
            }
            MouseArea {
                anchors.fill:parent
                function pick(mouse) {
                    root.saturation=Math.max(0,Math.min(1,mouse.x/width))
                    root.brightness=1-Math.max(0,Math.min(1,mouse.y/height))
                    root.previewColor()
                }
                onPressed: mouse => pick(mouse)
                onPositionChanged: mouse => { if(pressed)pick(mouse) }
            }
        }
        C.Slider {
            id:hueSlider
            width:parent.width;height:23
            from:0;to:1;value:root.hue
            Accessible.name:"色相"
            onMoved: { root.hue=value; root.previewColor() }
            background: Rectangle {
                x:hueSlider.leftPadding;y:7;width:hueSlider.availableWidth;height:9;radius:4.5
                gradient: Gradient {
                    orientation:Gradient.Horizontal
                    GradientStop{position:0;color:"#ff0000"}
                    GradientStop{position:1/6;color:"#ffff00"}
                    GradientStop{position:2/6;color:"#00ff00"}
                    GradientStop{position:3/6;color:"#00ffff"}
                    GradientStop{position:4/6;color:"#0000ff"}
                    GradientStop{position:5/6;color:"#ff00ff"}
                    GradientStop{position:1;color:"#ff0000"}
                }
            }
            handle:Rectangle {
                x:hueSlider.leftPadding+hueSlider.visualPosition*(hueSlider.availableWidth-width);y:4
                width:15;height:15;radius:7.5;color:Qt.hsva(root.hue,1,1,1);border.color:Theme.surface;border.width:2
            }
        }
        C.Slider {
            id:alphaSlider
            objectName: "colorOpacitySlider"
            width:parent.width;height:22
            from:0;to:1;value:root.opacityValue
            Accessible.name:"不透明度"
            onMoved:root.updateOpacity(value)
            background: Rectangle {
                x:alphaSlider.leftPadding;y:7;width:alphaSlider.availableWidth;height:8;radius:4
                gradient: Gradient {
                    orientation:Gradient.Horizontal
                    GradientStop{position:0;color:Theme.sector}
                    GradientStop{position:1;color:root.preview}
                }
            }
            handle:Rectangle {
                x:alphaSlider.leftPadding+alphaSlider.visualPosition*(alphaSlider.availableWidth-width);y:3
                width:15;height:15;radius:7.5;color:root.preview;border.color:Theme.surface;border.width:2
            }
        }
        Row {
            spacing: 8
            Rectangle { width:32;height:34;radius:7;color:root.preview;opacity:root.opacityValue }
            C.TextField {
                width:114;height:34;text:root.hex(root.preview);font.family:Theme.mono
                onEditingFinished: if (/^#[\da-f]{6}$/i.test(text) && text.toUpperCase() !== root.hex(root.preview)) {
                    const c=Qt.color(text)
                    root.hue=c.hsvHue<0?0:c.hsvHue;root.saturation=c.hsvSaturation;root.brightness=c.hsvValue
                    root.previewColor()
                }
            }
            NumberField {
                width:128;height:34;from:0;to:100;fieldLabel:"不透明度百分比"
                value:Math.round(root.opacityValue*100)
                onValueModified:root.updateOpacity(value/100)
                onScrubStarted: root.opacityBeforeScrub=root.opacityValue
                onScrubValue: v => root.updateOpacity(v/100)
                onScrubFinished: keep => { if (!keep) root.updateOpacity(root.opacityBeforeScrub) }
            }
        }
        Row {
            spacing: 7
            Repeater {
                model:["#000000","#233454","#6441D6","#297B9C","#2E876D","#C44452","#FFFFFF"]
                Rectangle {
                    objectName: "pickerSwatch-"+index
                    width:24;height:24;radius:6;color:modelData;border.color:Theme.divider
                    TapHandler { onTapped: {
                        const c=parent.color;root.hue=c.hsvHue<0?0:c.hsvHue
                        root.saturation=c.hsvSaturation;root.brightness=c.hsvValue
                        root.previewColor()
                    } }
                }
            }
        }
        Rectangle {
            anchors.right:parent.right
            objectName: "pickerApply"
            width:78;height:31;radius:16;color:Theme.inkToolbar
            Text { anchors.centerIn:parent;text:"应用";color:Theme.surface;font.family:Theme.sans;font.pixelSize:13 }
            TapHandler { onTapped: {root.applying=true;root.close()} }
        }
    }
}
