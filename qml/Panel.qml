// Panel: pozadina iz teme i tri sekcije (start, center, end) sa pluginima.
import QtQuick 2.15
import WavePanel 1.0

Item {
    id: root

    property var panel
    property var layout: ({ start: [], center: [], end: [] })
    readonly property bool vertical: panel.vertical
    readonly property real gap: Math.max(panel.spacing * 2, 6)

    // za width = "auto": panel je širok koliko i sadržaj
    readonly property real contentLength: {
        var total = 2 * panel.padding, n = 0
        var parts = [startSection, centerSection, endSection]
        for (var i = 0; i < parts.length; i++) {
            var len = vertical ? parts[i].height : parts[i].width
            if (parts[i].count > 0 && len > 0) { total += len; n++ }
        }
        return total + Math.max(0, n - 1) * gap
    }
    implicitWidth: vertical ? panel.thickness : contentLength
    implicitHeight: vertical ? contentLength : panel.thickness

    // X11 bez kompozitora (picom) ne ume providnost: umesto crnih uglova i praznina
    // plutajuće teme dobijaju punu pozadinu.
    Rectangle {
        anchors.fill: parent
        visible: !app.composited
        color: theme.popup_bg
    }
    Rectangle {
        id: background
        anchors.fill: parent
        color: theme.bg
        radius: theme.radius
        border.color: theme.border
        border.width: theme.border_width
    }
    // tanka linija na ivici prema radnoj površini (kad tema ne crta ceo okvir)
    Rectangle {
        visible: theme.radius === 0
        color: theme.edge
        x: panel.position === "left" ? parent.width - 1 : 0
        y: panel.position === "top" ? parent.height - 1 : 0
        width: root.vertical ? 1 : parent.width
        height: root.vertical ? parent.height : 1
    }
    MouseArea {     // klik u prazno zatvara otvoreni popup; desni klik otvara meni panela
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onPressed: function(mouse) {
            panel.closePopup()
            if (mouse.button !== Qt.RightButton) return
            clickSpot.x = mouse.x - 1
            clickSpot.y = mouse.y - 1
            panel.togglePopup(panelMenu, clickSpot)
        }
    }
    Item { id: clickSpot; width: 2; height: 2 }
    Component {
        id: panelMenu
        PopupFrame {
            id: frame
            padding: 6
            MenuList {
                popup: frame.popup
                items: [
                    { text: qsTr("Panel settings…"), run: function() { app.openSettings("panel") } },
                    { text: qsTr("Layout and plugins…"), run: function() { app.openSettings("layout") } },
                    { text: qsTr("Themes…"), run: function() { app.openSettings("themes") } },
                    { separator: true },
                    { text: qsTr("Reload"), run: function() { app.reload() } }
                ]
            }
        }
    }

    Section {
        id: startSection
        panel: root.panel
        model: root.layout.start
        maxLength: !panel.fullWidth ? 100000
                 : (centerSection.count > 0 ? (root.vertical ? centerSection.y : centerSection.x)
                    : endSection.count > 0 ? (root.vertical ? endSection.y : endSection.x)
                    : (root.vertical ? root.height : root.width) - panel.padding) - panel.padding - root.gap
        x: root.vertical ? 0 : panel.padding
        y: root.vertical ? panel.padding : 0
    }
    Section {
        id: centerSection
        panel: root.panel
        model: root.layout.center
        x: root.vertical ? 0 : Math.round((root.width - width) / 2)
        y: root.vertical ? Math.round((root.height - height) / 2) : 0
    }
    Section {
        id: endSection
        panel: root.panel
        model: root.layout.end
        maxLength: !panel.fullWidth ? 100000
                 : (root.vertical ? root.height : root.width) - 2 * panel.padding - root.gap
                   - (centerSection.count > 0
                      ? (root.vertical ? centerSection.y + centerSection.height : centerSection.x + centerSection.width)
                      : (root.vertical ? startSection.height : startSection.width))
        x: root.vertical ? 0 : root.width - width - panel.padding
        y: root.vertical ? root.height - height - panel.padding : 0
    }
}
