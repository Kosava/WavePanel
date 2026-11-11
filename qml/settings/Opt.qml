// Jedan red podešavanja: naziv, objašnjenje i kontrola desno.
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

RowLayout {
    property string label: ""
    property string hint: ""
    default property alias control: slot.data
    width: parent ? parent.width : 400
    spacing: 16
    Column {
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignVCenter
        Label { text: label; width: parent.width; elide: Text.ElideRight }
        Label { visible: hint !== ""; text: hint; width: parent.width; wrapMode: Text.Wrap; color: "#8b93a7"; font.pixelSize: 11 }
    }
    Row { id: slot; Layout.alignment: Qt.AlignVCenter; spacing: 8 }
}
