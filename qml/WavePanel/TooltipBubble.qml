import QtQuick 2.15

Rectangle {
    property alias text: label.text
    implicitWidth: Math.min(label.implicitWidth, 420) + 18
    implicitHeight: label.implicitHeight + 10
    color: theme.popup_bg
    radius: app.composited ? Math.min(theme.popup_radius, 8) : 0
    border.color: theme.popup_border
    border.width: 1

    PanelText {
        id: label
        anchors.centerIn: parent
        width: Math.min(implicitWidth, 420)
        color: theme.popup_fg
        font.pixelSize: theme.font_size - 1
        wrapMode: Text.Wrap
    }
}
