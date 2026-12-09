// Jačina zvuka. Točkić menja jačinu, srednji klik utišava, klik otvara klizač.
//
// [plugins.volume]
// show_percent = false
// step = 5
// max_volume = 100            # do 150 za pojačanje preko 100%
// mixer_command = "pavucontrol"
import QtQuick 2.15
import WavePanel 1.0

PluginBase {
    id: root

    readonly property var vol: app.volume
    readonly property int maxVolume: Math.max(100, Number(opt("max_volume", 100)) || 100)
    readonly property string iconName: {
        if (vol.muted || vol.volume === 0) return "audio-volume-muted-symbolic"
        if (vol.volume < 34) return "audio-volume-low-symbolic"
        if (vol.volume < 67) return "audio-volume-medium-symbolic"
        return "audio-volume-high-symbolic"
    }
    shown: vol.available

    PanelButton {
        id: button
        panel: root.panel
        tooltip: (vol.muted ? qsTr("Muted") : qsTr("Volume: %1%").arg(vol.volume)) + (vol.device !== "" ? "\n" + vol.device : "")
        active: root.panel.popupOwner === button
        onClicked: root.panel.togglePopup(popup, button, { plugin: root })
        onMiddleClicked: vol.toggleMute()
        onScrolled: function(direction) { vol.changeBy(-direction * (Number(root.opt("step", 5)) || 5), root.maxVolume) }

        Row {
            spacing: 6
            Icon {
                name: root.iconName
                size: Math.max(14, root.panel.iconSize - 4)
                color: vol.muted ? root.fgDim : root.fg
                anchors.verticalCenter: parent.verticalCenter
            }
            PanelText {
                visible: root.opt("show_percent", false) && !root.vertical
                text: vol.volume + "%"
                color: vol.muted ? root.fgDim : root.fg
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
            Column {
                spacing: 12
                width: 280
                PanelText { text: qsTr("Sound"); color: theme.popup_fg; font.pixelSize: theme.font_size + 2; font.weight: Font.DemiBold }
                PanelText {
                    visible: text !== ""
                    width: parent.width
                    text: app.volume.device
                    color: theme.fg_dim
                    elide: Text.ElideRight
                }
                Row {
                    spacing: 8
                    Rectangle {
                        width: 32; height: 32; radius: theme.item_radius
                        color: muteArea.containsMouse ? theme.hover : "transparent"
                        Icon {
                            anchors.centerIn: parent
                            name: frame.plugin.iconName
                            size: 18
                            color: app.volume.muted ? theme.fg_dim : theme.popup_fg
                        }
                        MouseArea { id: muteArea; anchors.fill: parent; hoverEnabled: true; onClicked: app.volume.toggleMute() }
                    }
                    Slider {
                        width: 194
                        height: 32
                        to: frame.plugin.maxVolume
                        value: app.volume.volume
                        dimmed: app.volume.muted
                        onMoved: function(v) { app.volume.setVolume(v, frame.plugin.maxVolume) }
                    }
                    PanelText {
                        width: 38
                        height: 32
                        horizontalAlignment: Text.AlignRight
                        text: app.volume.volume + "%"
                        color: theme.popup_fg
                    }
                }
                PopupButton {
                    text: qsTr("Sound settings…")
                    onClicked: { frame.popup.close(); app.run(frame.plugin.opt("mixer_command", "pavucontrol")) }
                }
            }
        }
    }
}
