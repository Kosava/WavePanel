// Okvir popupa u bojama teme. Sadržaj ide unutra; veličina prati sadržaj.
import QtQuick 2.15

Rectangle {
    id: frame
    property var popup: null             // panel ga postavlja; popup.close() zatvara
    property real padding: 14
    default property alias content: holder.data

    implicitWidth: holder.childrenRect.width + 2 * padding
    implicitHeight: holder.childrenRect.height + 2 * padding
    color: theme.popup_bg
    radius: app.composited ? theme.popup_radius : 0     // bez kompozitora uglovi bi bili crni
    border.color: theme.popup_border
    border.width: 1

    Item {
        id: holder
        x: frame.padding
        y: frame.padding
        width: childrenRect.width
        height: childrenRect.height
    }
}
