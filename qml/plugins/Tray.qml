// Sistemska traka (StatusNotifierItem): nm-applet, Telegram, Steam, TrayWave…
//
// [plugins.tray]
// show_passive = false   # i "pasivne" ikonice
// hide = []              # Id-jevi ikonica koje ne želiš (vide se u ispisu: wavepanel-qt -d)
// icon_size = 0          # 0 = prema panelu
import QtQuick 2.15
import WavePanel 1.0

PluginBase {
    id: root

    readonly property var hidden: opt("hide", [])
    readonly property int iconSize: Number(opt("icon_size", 0)) > 0 ? Number(opt("icon_size", 0))
                                                                    : Math.max(14, panel.iconSize - 4)
    property var buttons: ({})          // ključ → dugme, da meni znamo gde da otvorimo
    property string waiting: ""         // stavka čiji smo meni zatražili sa ovog panela
    shown: app.tray.count > 0

    function openMenu(key) {
        waiting = key
        app.tray.requestMenu(key)
    }

    Connections {
        target: app.tray
        function onMenuReady(key, items) {
            if (key !== root.waiting) return
            root.waiting = ""
            var button = root.buttons[key]
            if (button && items.length > 0)
                root.panel.togglePopup(menu, button, { items: items, trayKey: key })
        }
        function onActivateUnsupported(key) {
            // program nema radnju na levi klik: otvori mu meni
            if (root.buttons[key] && root.buttons[key].hasMenu) root.openMenu(key)
        }
    }

    Grid {
        flow: root.vertical ? Grid.TopToBottom : Grid.LeftToRight
        rows: root.vertical ? -1 : 1
        columns: root.vertical ? 1 : -1
        height: root.vertical ? undefined : parent.height
        width: root.vertical ? parent.width : undefined

        Repeater {
            model: app.tray
            PanelButton {
                id: item
                required property var model
                readonly property bool hasMenu: model.hasMenu
                panel: root.panel
                padding: 5
                visible: (model.status !== "Passive" || root.opt("show_passive", false))
                         && root.hidden.indexOf(model.itemId) < 0
                tooltip: model.tooltip
                active: root.panel.popupOwner === item

                Component.onCompleted: { var b = root.buttons; b[model.key] = item; root.buttons = b }
                Component.onDestruction: { var b = root.buttons; delete b[model.key]; root.buttons = b }

                onClicked: {
                    if (model.isMenu && model.hasMenu) root.openMenu(model.key)
                    else app.tray.activate(model.key)
                }
                onMiddleClicked: app.tray.secondaryActivate(model.key)
                onRightClicked: {
                    if (model.hasMenu) root.openMenu(model.key)
                    else app.tray.contextMenu(model.key)
                }
                onScrolled: function(direction) { app.tray.scroll(model.key, -direction * 120) }

                Item {
                    width: root.iconSize
                    height: root.iconSize
                    Rectangle {     // traži pažnju
                        visible: item.model.status === "NeedsAttention"
                        anchors.centerIn: parent
                        width: parent.width + 8; height: parent.height + 8
                        radius: theme.item_radius
                        color: Qt.rgba(0.96, 0.65, 0.14, 0.28)
                    }
                    Image {
                        anchors.fill: parent
                        sourceSize: Qt.size(root.iconSize * 2, root.iconSize * 2)
                        fillMode: Image.PreserveAspectFit
                        source: item.model.iconName !== "" ? app.iconUrl(item.model.iconName) : item.model.iconSource
                    }
                }
            }
        }
    }

    Component {
        id: menu
        PopupFrame {
            id: frame
            property var items: []
            property string trayKey: ""
            padding: 6
            MenuList {
                popup: frame.popup
                items: frame.items
                onTriggered: function(entry) { app.tray.menuEvent(frame.trayKey, entry.id) }
            }
        }
    }
}
