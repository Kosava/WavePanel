// Birač boje: zasićenje/svetlina, nijansa, providnost i heks zapis.
import QtQuick 2.15
import QtQuick.Controls 2.15

Popup {
    id: picker
    property string initial: "#5b8cff"
    signal picked(string value)

    property real h: 0.6
    property real s: 0.6
    property real v: 1
    property real a: 1
    readonly property color current: Qt.hsva(h, s, v, a)
    function hex(c) {
        function two(x) { var t = Math.round(x * 255).toString(16); return t.length < 2 ? "0" + t : t }
        return "#" + (c.a < 0.999 ? two(c.a) : "") + two(c.r) + two(c.g) + two(c.b)
    }
    function load(text) {
        probe.color = text
        var c = probe.color
        h = c.hsvHue < 0 ? 0 : c.hsvHue
        s = c.hsvSaturation
        v = c.hsvValue
        a = c.a
    }
    onAboutToShow: load(initial)

    modal: true
    padding: 14
    width: 292
    background: Rectangle { color: "#1b202b"; radius: 12; border.color: "#343c4d" }
    Rectangle { id: probe; visible: false }

    contentItem: Column {
        spacing: 12
        Rectangle {     // zasićenje × svetlina
            id: sv
            width: 264; height: 170; radius: 6
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: "#ffffff" }
                GradientStop { position: 1; color: Qt.hsva(picker.h, 1, 1, 1) }
            }
            Rectangle {
                anchors.fill: parent; radius: 6
                gradient: Gradient {
                    GradientStop { position: 0; color: "#00000000" }
                    GradientStop { position: 1; color: "#000000" }
                }
            }
            Rectangle {
                x: picker.s * parent.width - 7; y: (1 - picker.v) * parent.height - 7
                width: 14; height: 14; radius: 7
                color: "transparent"; border.color: "white"; border.width: 2
            }
            MouseArea {
                anchors.fill: parent
                function pick(mouse) {
                    picker.s = Math.max(0, Math.min(1, mouse.x / width))
                    picker.v = 1 - Math.max(0, Math.min(1, mouse.y / height))
                }
                onPressed: function(mouse) { pick(mouse) }
                onPositionChanged: function(mouse) { pick(mouse) }
            }
        }
        Rectangle {     // nijansa
            width: 264; height: 16; radius: 8
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.000; color: "#ff0000" }
                GradientStop { position: 0.167; color: "#ffff00" }
                GradientStop { position: 0.333; color: "#00ff00" }
                GradientStop { position: 0.500; color: "#00ffff" }
                GradientStop { position: 0.667; color: "#0000ff" }
                GradientStop { position: 0.833; color: "#ff00ff" }
                GradientStop { position: 1.000; color: "#ff0000" }
            }
            Rectangle { x: picker.h * parent.width - 3; y: -2; width: 6; height: 20; radius: 3; color: "white"; border.color: "#222" }
            MouseArea {
                anchors.fill: parent
                function pick(mouse) { picker.h = Math.max(0, Math.min(0.999, mouse.x / width)) }
                onPressed: function(mouse) { pick(mouse) }
                onPositionChanged: function(mouse) { pick(mouse) }
            }
        }
        Row {
            spacing: 8
            Label { text: qsTr("Opacity"); anchors.verticalCenter: parent.verticalCenter; width: 74; color: "#8b93a7" }
            Slider { width: 182; from: 0; to: 1; value: picker.a; onMoved: picker.a = value }
        }
        Row {
            spacing: 8
            Rectangle { width: 36; height: 32; radius: 6; color: picker.current; border.color: "#343c4d" }
            TextField {
                width: 124; height: 32
                text: picker.hex(picker.current)
                onEditingFinished: picker.load(text)
            }
            Button { text: qsTr("Apply"); height: 32; highlighted: true
                     onClicked: { picker.picked(picker.hex(picker.current)); picker.close() } }
        }
    }
}
