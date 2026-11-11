// Klizač u bojama teme:  Slider { value: 45; to: 100; onMoved: function(v) { … } }
import QtQuick 2.15

Item {
    id: slider
    property real value: 0
    property real from: 0
    property real to: 100
    property bool dimmed: false          // npr. utišan zvuk
    readonly property real ratio: to > from ? Math.max(0, Math.min(1, (value - from) / (to - from))) : 0
    signal moved(real value)

    implicitWidth: 200
    implicitHeight: 24

    function set(x) {
        var r = Math.max(0, Math.min(1, (x - 8) / (width - 16)))
        moved(Math.round(from + r * (to - from)))
    }

    Rectangle {
        id: track
        x: 8
        width: parent.width - 16
        height: 6
        radius: 3
        anchors.verticalCenter: parent.verticalCenter
        color: theme.hover
        Rectangle {
            width: parent.width * slider.ratio
            height: parent.height
            radius: 3
            color: slider.dimmed ? theme.fg_dim : theme.accent
        }
    }
    Rectangle {
        width: 16; height: 16; radius: 8
        x: track.x + track.width * slider.ratio - 8
        anchors.verticalCenter: parent.verticalCenter
        color: theme.dark ? "#ffffff" : theme.accent
        border.color: theme.popup_border
        border.width: 1
    }
    MouseArea {
        anchors.fill: parent
        onPressed: function(mouse) { slider.set(mouse.x) }
        onPositionChanged: function(mouse) { if (pressed) slider.set(mouse.x) }
        onWheel: function(wheel) {
            slider.moved(Math.max(slider.from, Math.min(slider.to, slider.value + (wheel.angleDelta.y > 0 ? 5 : -5))))
        }
    }
}
