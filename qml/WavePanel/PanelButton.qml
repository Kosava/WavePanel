// Dugme na panelu: hover/aktivno stanje iz teme, tri tastera miša, točkić, tooltip.
import QtQuick 2.15

Item {
    id: btn

    property var panel: null
    property string tooltip: ""
    property bool active: false          // npr. dok je otvoren popup ovog dugmeta
    property bool hoverable: true        // false = bez hover efekta (čist prikaz)
    property bool indicator: false       // crta u boji akcenta uz ivicu ekrana (aktivan task)
    property real padding: theme.item_padding
    default property alias content: holder.data
    readonly property bool hovered: area.containsMouse
    readonly property bool vertical: panel ? panel.vertical : false

    signal clicked()
    signal middleClicked()
    signal rightClicked()
    signal scrolled(int direction)       // -1 = gore, +1 = dole

    implicitWidth: vertical ? parent.width : holder.width + 2 * padding
    implicitHeight: vertical ? holder.height + 2 * padding : parent.height
    width: implicitWidth
    height: implicitHeight

    Rectangle {
        anchors.fill: parent
        anchors.topMargin: btn.vertical ? 0 : theme.item_inset
        anchors.bottomMargin: btn.vertical ? 0 : theme.item_inset
        anchors.leftMargin: btn.vertical ? theme.item_inset : 0
        anchors.rightMargin: btn.vertical ? theme.item_inset : 0
        radius: theme.item_radius
        color: (btn.active || area.pressed) ? theme.active
             : (area.containsMouse && btn.hoverable) ? theme.hover : "transparent"
        Behavior on color { ColorAnimation { duration: 110 } }
    }
    Rectangle {
        visible: btn.indicator && theme.task_indicator_height > 0
        color: theme.task_indicator
        radius: Math.min(width, height) / 2
        width: btn.vertical ? theme.task_indicator_height : Math.max(12, btn.width - 16)
        height: btn.vertical ? Math.max(12, btn.height - 16) : theme.task_indicator_height
        x: btn.vertical ? (btn.panel && btn.panel.position === "left" ? 0 : btn.width - width)
                        : (btn.width - width) / 2
        y: btn.vertical ? (btn.height - height) / 2
                        : (btn.panel && btn.panel.position === "top" ? 0 : btn.height - height)
    }
    Item {
        id: holder
        anchors.centerIn: parent
        width: childrenRect.width
        height: childrenRect.height
    }
    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
        onPressed: { tipTimer.stop(); if (btn.panel) btn.panel.hideTooltip() }
        onClicked: function(mouse) {
            if (mouse.button === Qt.MiddleButton) btn.middleClicked()
            else if (mouse.button === Qt.RightButton) btn.rightClicked()
            else btn.clicked()
        }
        onWheel: function(wheel) {
            if (wheel.angleDelta.y !== 0) btn.scrolled(wheel.angleDelta.y > 0 ? -1 : 1)
        }
        onContainsMouseChanged: {
            if (containsMouse && btn.tooltip !== "") tipTimer.restart()
            else { tipTimer.stop(); if (btn.panel) btn.panel.hideTooltip() }
        }
    }
    Timer {
        id: tipTimer
        interval: 550
        onTriggered: if (area.containsMouse && btn.panel && btn.tooltip !== "") btn.panel.showTooltip(btn, btn.tooltip)
    }
    onTooltipChanged: if (tooltip === "" && panel) panel.hideTooltip()
}
