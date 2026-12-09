// Mreža: stanje veze, Wi-Fi signal, brzina. Koristi NetworkManager ako postoji.
//
// [plugins.network]
// show_name = false           # ime mreže pored ikonice
// show_speed = false          # brzina preuzimanja/slanja pored ikonice
// editor_command = "nm-connection-editor"
import QtQuick 2.15
import WavePanel 1.0

PluginBase {
    id: root

    readonly property var net: app.network
    readonly property string iconName: {
        if (!net.connected) return "network-offline-symbolic|network-wireless-offline-symbolic|network-error-symbolic"
        if (net.type === "wifi") {
            var s = net.strength
            var level = s < 0 ? "good" : s >= 80 ? "excellent" : s >= 55 ? "good" : s >= 30 ? "ok" : s >= 10 ? "weak" : "none"
            return "network-wireless-signal-" + level + "-symbolic|network-wireless-symbolic"
        }
        return "network-wired-symbolic|network-transmit-receive-symbolic"
    }
    readonly property string typeName: net.type === "wifi" ? "Wi-Fi" : net.type === "ethernet" ? qsTr("Wired") : qsTr("Connection")
    readonly property bool showSpeed: opt("show_speed", false)

    onShowSpeedChanged: net.measureSpeed = showSpeed
    Component.onCompleted: if (showSpeed) net.measureSpeed = true
    Component.onDestruction: if (showSpeed) net.measureSpeed = false

    PanelButton {
        id: button
        panel: root.panel
        tooltip: !net.connected ? qsTr("Not connected")
               : root.typeName + ": " + net.name + (net.strength >= 0 ? " (" + net.strength + "%)" : "")
                 + (net.address !== "" ? "\n" + net.address : "")
        active: root.panel.popupOwner === button
        onClicked: root.panel.togglePopup(popup, button, { plugin: root })

        Row {
            spacing: 6
            Icon {
                name: root.iconName
                size: Math.max(14, root.panel.iconSize - 4)
                color: net.connected ? root.fg : root.fgDim
                anchors.verticalCenter: parent.verticalCenter
            }
            PanelText {
                visible: text !== "" && !root.vertical
                text: {
                    var parts = []
                    if (root.opt("show_name", false) && net.connected) parts.push(net.name)
                    if (root.showSpeed && net.connected)
                        parts.push("↓ " + net.formatSpeed(net.downSpeed) + "  ↑ " + net.formatSpeed(net.upSpeed))
                    return parts.join("  ")
                }
                color: root.fg
                font.weight: root.bold ? Font.Bold : theme.font_weight
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    Component {
        id: popup
        PopupFrame {
            id: frame
            property var plugin: null
            readonly property var net: app.network
            // brzina se meri samo dok je popup otvoren (ili ako je show_speed uključen)
            Component.onCompleted: net.measureSpeed = true
            Component.onDestruction: net.measureSpeed = false

            Column {
                spacing: 10
                width: 270
                PanelText {
                    text: frame.net.connected ? frame.net.name : qsTr("Not connected")
                    width: parent.width
                    elide: Text.ElideRight
                    color: theme.popup_fg
                    font.pixelSize: theme.font_size + 2
                    font.weight: Font.DemiBold
                }
                Grid {
                    visible: frame.net.connected
                    columns: 2
                    columnSpacing: 16
                    rowSpacing: 5
                    Repeater {
                        model: {
                            var n = frame.net, rows = [[qsTr("Type"), frame.plugin.typeName]]
                            if (n.strength >= 0) rows.push([qsTr("Signal"), n.strength + "%"])
                            if (n.address !== "") rows.push([qsTr("Address"), n.address])
                            if (n.interfaceName !== "") rows.push([qsTr("Interface"), n.interfaceName])
                            rows.push([qsTr("Download"), n.formatSpeed(n.downSpeed)])
                            rows.push([qsTr("Upload"), n.formatSpeed(n.upSpeed)])
                            var flat = []
                            for (var i = 0; i < rows.length; i++) { flat.push(rows[i][0]); flat.push(rows[i][1]) }
                            return flat
                        }
                        PanelText {
                            required property string modelData
                            required property int index
                            text: modelData
                            color: index % 2 === 0 ? theme.fg_dim : theme.popup_fg
                        }
                    }
                }
                Item {
                    visible: frame.net.managed
                    width: parent.width
                    height: 26
                    PanelText { text: "Wi-Fi"; color: theme.popup_fg; anchors.verticalCenter: parent.verticalCenter }
                    Switch {
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        checked: frame.net.wifiEnabled
                        onToggled: function(on) { frame.net.setWifiEnabled(on) }
                    }
                }
                PopupButton {
                    text: qsTr("Edit connections…")
                    onClicked: { frame.popup.close(); app.run(frame.plugin.opt("editor_command", "nm-connection-editor")) }
                }
            }
        }
    }
}
