// Grupa podešavanja sa naslovom.
import QtQuick 2.15
import QtQuick.Controls 2.15

Rectangle {
    property string title: ""
    default property alias content: column.data
    width: parent ? parent.width : 400
    height: column.height + 28
    radius: 12
    color: "#181c26"
    border.color: "#232a38"
    Column {
        id: column
        x: 18
        y: 14
        width: parent.width - 36
        spacing: 12
        Label { visible: title !== ""; text: title; font.pixelSize: 14; font.weight: Font.DemiBold; color: "#aeb6c8" }
    }
}
