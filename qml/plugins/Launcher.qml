// Quick launch — ikonice programa.
//
// [plugins.launcher]
// items = [
//     "firefox",                                   # .desktop ID (ono što nije instalirano se preskače)
//     { icon = "utilities-terminal", command = "alacritty", tooltip = "Terminal" },
// ]
import QtQuick 2.15
import WavePanel 1.0

PluginBase {
    id: root

    readonly property var entries: {
        var out = [], items = opt("items", [])
        for (var i = 0; i < items.length; i++) {
            var it = items[i]
            if (typeof it === "string") {
                var e = app.desktopEntry(it)
                if (e.id !== undefined)
                    out.push({ icon: e.icon, tooltip: e.name, id: it, command: "", index: i })
                else
                    console.info(qsTr("Launcher: '%1' is not installed — skipping it").arg(it))
            } else if (it && it.command) {
                out.push({ icon: it.icon || "application-x-executable", tooltip: it.tooltip || it.command,
                           id: "", command: it.command, index: i })
            }
        }
        return out
    }
    shown: entries.length > 0

    Grid {
        flow: root.vertical ? Grid.TopToBottom : Grid.LeftToRight
        rows: root.vertical ? -1 : 1
        columns: root.vertical ? 1 : -1
        height: root.vertical ? undefined : parent.height
        width: root.vertical ? parent.width : undefined

        Repeater {
            model: root.entries
            PanelButton {
                required property var modelData
                panel: root.panel
                padding: Math.max(4, theme.item_padding - 3)
                id: launchButton
                tooltip: modelData.tooltip
                active: root.panel.popupOwner === launchButton
                onRightClicked: root.panel.togglePopup(itemMenu, launchButton, { entry: modelData, count: root.opt("items", []).length })
                onClicked: {
                    pulse.restart()
                    if (modelData.id !== "") app.launch(modelData.id)
                    else app.run(modelData.command)
                }
                Icon {
                    id: icon
                    name: modelData.icon
                    size: root.panel.iconSize
                    SequentialAnimation {       // kratak "odskok" kao potvrda klika
                        id: pulse
                        NumberAnimation { target: icon; property: "scale"; to: 0.78; duration: 70 }
                        NumberAnimation { target: icon; property: "scale"; to: 1.0; duration: 160; easing.type: Easing.OutBack }
                    }
                }
            }
        }
    }
    Component {
        id: itemMenu
        PopupFrame {
            id: frame
            property var entry: ({})
            property int count: 0
            padding: 6
            MenuList {
                popup: frame.popup
                items: [
                    { text: qsTr("Move left"), enabled: frame.entry.index > 0, run: function() { app.launcherMove(frame.entry.index, -1) } },
                    { text: qsTr("Move right"), enabled: frame.entry.index < frame.count - 1, run: function() { app.launcherMove(frame.entry.index, 1) } },
                    { separator: true },
                    { text: qsTr("Remove from quick launch"), danger: true, run: function() { app.launcherRemove(frame.entry.index) } }
                ]
            }
        }
    }
}
