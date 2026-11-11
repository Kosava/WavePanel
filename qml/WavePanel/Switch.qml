// Prekidač:  Switch { checked: true; onToggled: function(on) { … } }
import QtQuick 2.15

Rectangle {
    id: sw
    property bool checked: false
    signal toggled(bool checked)
    width: 40; height: 22; radius: 11
    color: checked ? theme.accent : theme.hover
    border.color: theme.popup_border
    border.width: checked ? 0 : 1
    Behavior on color { ColorAnimation { duration: 120 } }
    Rectangle {
        width: 16; height: 16; radius: 8
        y: 3
        x: sw.checked ? sw.width - width - 3 : 3
        color: sw.checked ? theme.accent_fg : theme.fg_dim
        Behavior on x { NumberAnimation { duration: 120 } }
    }
    MouseArea { anchors.fill: parent; onClicked: sw.toggled(!sw.checked) }
}
