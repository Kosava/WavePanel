// Lista stavki za meni u popupu (kontekstni meniji, meniji iz sistemske trake).
//
//   PopupFrame {
//       padding: 6
//       MenuList {
//           popup: parent.popup
//           items: [
//               { text: "Zatvori", danger: true, run: function() { … } },
//               { separator: true },
//               { text: "Više", children: [ … ] },                 // podmeni
//               { text: "Uključeno", toggle: "checkmark", checked: true },
//           ]
//           onTriggered: function(item) { … }                      // za stavke bez run
//       }
//   }
import QtQuick 2.15

Column {
    id: list
    property var items: []
    property var popup: null             // zatvara se posle izbora
    property real minimumWidth: 170
    property var trail: []               // podmeniji u koje se ušlo
    readonly property var current: trail.length > 0 ? trail[trail.length - 1].children : items
    readonly property bool hasMarks: {
        for (var i = 0; i < current.length; i++)
            if (current[i].toggle || current[i].icon || current[i].iconData) return true
        return false
    }
    readonly property real rowWidth: {
        var w = minimumWidth
        for (var i = 0; i < rows.count; i++) {
            var r = rows.itemAt(i)
            if (r && r.wanted > w) w = r.wanted
        }
        return Math.min(w, 420)
    }
    signal triggered(var item)

    // povratak iz podmenija
    Item {
        visible: list.trail.length > 0
        width: list.rowWidth
        height: 32
        Rectangle {
            anchors.fill: parent
            radius: Math.min(theme.item_radius, 8)
            color: backArea.containsMouse ? theme.hover : "transparent"
        }
        PanelText {
            x: 12
            anchors.verticalCenter: parent.verticalCenter
            text: "‹  " + (list.trail.length > 0 ? list.trail[list.trail.length - 1].text : "")
            color: theme.fg_dim
            font.weight: Font.DemiBold
        }
        MouseArea {
            id: backArea
            anchors.fill: parent
            hoverEnabled: true
            onClicked: list.trail = list.trail.slice(0, -1)
        }
    }

    Repeater {
        id: rows
        model: list.current
        Item {
            id: row
            required property var modelData
            readonly property bool separator: modelData.separator === true
            readonly property bool usable: !separator && modelData.enabled !== false
            readonly property bool submenu: modelData.children !== undefined
            readonly property real textX: list.hasMarks ? 38 : 14
            readonly property real wanted: separator ? 0 : label.implicitWidth + textX + (submenu ? 34 : 16)
            width: list.rowWidth
            height: separator ? 9 : 32

            Rectangle {
                visible: row.separator
                anchors.centerIn: parent
                width: parent.width - 8
                height: 1
                color: theme.popup_border
            }
            Rectangle {
                visible: !row.separator
                anchors.fill: parent
                radius: Math.min(theme.item_radius, 8)
                color: !area.containsMouse || !row.usable ? "transparent"
                     : row.modelData.danger ? Qt.rgba(1, 0.36, 0.36, 0.20) : theme.hover
            }
            // kvačica / tačka za stavke koje se uključuju, inače ikonica
            PanelText {
                visible: !row.separator && row.modelData.toggle !== undefined && row.modelData.checked === true
                x: 13
                anchors.verticalCenter: parent.verticalCenter
                text: row.modelData.toggle === "radio" ? "●" : "✓"
                color: theme.accent
                font.pixelSize: row.modelData.toggle === "radio" ? theme.font_size - 3 : theme.font_size + 1
            }
            Image {
                visible: !row.separator && row.modelData.toggle === undefined && source != ""
                x: 10
                anchors.verticalCenter: parent.verticalCenter
                width: 18; height: 18
                sourceSize: Qt.size(36, 36)
                source: row.modelData.iconData ? row.modelData.iconData
                      : row.modelData.icon ? app.iconUrl(row.modelData.icon) : ""
                opacity: row.usable ? 1 : 0.4
            }
            PanelText {
                id: label
                visible: !row.separator
                anchors.verticalCenter: parent.verticalCenter
                x: row.textX
                width: Math.min(implicitWidth, list.rowWidth - row.textX - (row.submenu ? 30 : 12))
                elide: Text.ElideRight
                text: row.modelData.text || ""
                color: row.modelData.danger && area.containsMouse ? theme.error : theme.popup_fg
                opacity: row.usable ? 1 : 0.4
            }
            PanelText {
                visible: row.submenu
                anchors.right: parent.right
                anchors.rightMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                text: "›"
                color: theme.fg_dim
                font.pixelSize: theme.font_size + 3
            }
            MouseArea {
                id: area
                anchors.fill: parent
                hoverEnabled: true
                enabled: row.usable
                onClicked: {
                    if (row.submenu) {
                        list.trail = list.trail.concat([row.modelData])
                        return
                    }
                    var item = row.modelData
                    if (list.popup) list.popup.close()
                    if (item.run) item.run()
                    else list.triggered(item)
                }
            }
        }
    }
}
