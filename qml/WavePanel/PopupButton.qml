// Dugme unutar popupa:  PopupButton { text: "Podešavanja zvuka…"; onClicked: … }
import QtQuick 2.15

Rectangle {
    id: button
    property alias text: label.text
    property bool flat: false
    signal clicked()
    implicitWidth: label.implicitWidth + 24
    implicitHeight: 30
    radius: Math.min(theme.item_radius, 8)
    color: area.pressed ? theme.active : area.containsMouse ? theme.hover : (flat ? "transparent" : theme.input_bg)
    PanelText {
        id: label
        anchors.centerIn: parent
        color: theme.popup_fg
    }
    MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; onClicked: button.clicked() }
}
