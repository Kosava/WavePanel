// Taskbar — otvoreni prozori. Radi na Waylandu (wlr-foreign-toplevel) i na X11 (EWMH).
//
// [plugins.taskbar]
// show_icons = true
// show_titles = true
// fixed_width = true           # svi taskovi iste širine (tint2 stil)
// only_current_output = false  # samo prozori sa monitora ovog panela
// sort = "open"                # open | app | title
// left_click = "toggle"        # toggle | activate | minimize | maximize | close | menu | none
// middle_click = "close"
// right_click = "menu"
// scroll = "minimize"          # minimize: točkić dole = minimizuj, gore = podigni | cycle | none
import QtQuick 2.15
import WavePanel 1.0
import WavePanel.Native 1.0

PluginBase {
    id: root

    readonly property bool showIcons: opt("show_icons", true) || vertical
    readonly property bool showTitles: opt("show_titles", true) && !vertical
    readonly property bool fixedWidth: opt("fixed_width", true)
    readonly property int iconSize: panel.iconSize
    readonly property real itemPad: theme.item_padding
    readonly property real gap: theme.task_spacing
    readonly property real iconOnly: iconSize + 2 * Math.max(6, itemPad - 2)
    // kad ponestane mesta, taskovi se ravnomerno sužavaju (do same ikonice)
    readonly property real taskWidth: {
        if (!showTitles) return iconOnly
        var n = Math.max(1, tasks.count)
        var fit = Math.floor((maxLength - (n - 1) * gap) / n)
        return Math.max(iconOnly, Math.min(theme.task_width, fit))
    }
    shown: tasks.count > 0

    TaskModel {
        id: tasks
        source: app.windows
        output: root.opt("only_current_output", false) ? root.panel.screenName : ""
        sort: root.opt("sort", "open")
    }

    function act(action, id, button, win) {
        var w = app.windows
        if (action === "toggle") w.raiseOrMinimize(id)
        else if (action === "activate") w.activate(id)
        else if (action === "minimize") w.minimize(id)
        else if (action === "maximize") w.toggleMaximize(id)
        else if (action === "close") w.close(id)
        else if (action === "menu") root.panel.togglePopup(menu, button, { win: win })
    }

    Grid {
        flow: root.vertical ? Grid.TopToBottom : Grid.LeftToRight
        rows: root.vertical ? -1 : 1
        columns: root.vertical ? 1 : -1
        spacing: root.gap
        height: root.vertical ? undefined : parent.height
        width: root.vertical ? parent.width : undefined

        Repeater {
            model: tasks
            PanelButton {
                id: task
                required property var model
                readonly property var win: ({ id: model.windowId, minimized: model.minimized,
                                              maximized: model.maximized, title: model.title })
                panel: root.panel
                padding: root.showTitles ? root.itemPad : Math.max(6, root.itemPad - 2)
                width: root.vertical ? parent.width
                     : (root.fixedWidth || !root.showTitles) ? root.taskWidth
                     : Math.min(root.taskWidth, content.implicitWidth + 2 * padding)
                active: model.active || root.panel.popupOwner === task
                tooltip: model.title
                indicator: model.active      // crta na aktivnom prozoru, uz ivicu ekrana

                onClicked: root.act(root.opt("left_click", "toggle"), model.windowId, task, win)
                onMiddleClicked: root.act(root.opt("middle_click", "close"), model.windowId, task, win)
                onRightClicked: root.act(root.opt("right_click", "menu"), model.windowId, task, win)
                onScrolled: function(direction) {
                    var mode = root.opt("scroll", "minimize")
                    if (mode === "minimize") {
                        if (direction > 0) app.windows.minimize(model.windowId)     // dole = spusti
                        else app.windows.activate(model.windowId)                   // gore = podigni
                    } else if (mode === "cycle") {
                        tasks.cycle(direction)
                    }
                }

                Row {
                    id: content
                    spacing: 7
                    opacity: task.model.minimized ? theme.task_minimized_opacity : 1
                    Behavior on opacity { NumberAnimation { duration: 120 } }
                    Icon {
                        visible: root.showIcons
                        name: task.model.icon
                        size: root.iconSize
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    PanelText {
                        visible: root.showTitles && width > 12
                        // u režimu iste širine naslov popunjava ostatak dugmeta
                        width: root.fixedWidth
                             ? Math.max(0, task.width - 2 * task.padding - (root.showIcons ? root.iconSize + 7 : 0))
                             : Math.min(implicitWidth, Math.max(0, root.taskWidth - 2 * task.padding
                                                                    - (root.showIcons ? root.iconSize + 7 : 0)))
                        height: root.iconSize
                        text: task.model.title
                        elide: Text.ElideRight
                        color: task.model.active ? root.tv("fg_active", theme.task_fg_active) : root.fgDim
                        font.weight: task.model.active && root.bold ? Font.Bold : theme.font_weight
                    }
                }
            }
        }
    }

    Component {
        id: menu
        PopupFrame {
            id: frame
            property var win: ({})
            padding: 6
            MenuList {
                popup: frame.popup
                items: [
                    { text: frame.win.minimized ? qsTr("Restore") : qsTr("Minimize"),
                      run: function() { frame.win.minimized ? app.windows.activate(frame.win.id)
                                                            : app.windows.minimize(frame.win.id) } },
                    { text: frame.win.maximized ? qsTr("Unmaximize") : qsTr("Maximize"),
                      run: function() { app.windows.toggleMaximize(frame.win.id) } },
                    { separator: true },
                    { text: qsTr("Close"), danger: true, run: function() { app.windows.close(frame.win.id) } }
                ]
            }
        }
    }
}
