// Prekidač sa jasnim uključeno/isključeno stanjem na tamnoj pozadini.
import QtQuick 2.15
import QtQuick.Controls 2.15

Switch {
    id: control
    padding: 0
    indicator: Rectangle {
        implicitWidth: 44
        implicitHeight: 24
        x: control.leftPadding
        y: (control.height - height) / 2
        radius: 12
        color: control.checked ? "#5b8cff" : "#343c4d"
        opacity: control.enabled ? 1 : 0.5
        Behavior on color { ColorAnimation { duration: 120 } }
        Rectangle {
            x: control.checked ? parent.width - width - 3 : 3
            y: 3
            width: 18; height: 18; radius: 9
            color: "#ffffff"
            Behavior on x { NumberAnimation { duration: 120 } }
        }
    }
}
