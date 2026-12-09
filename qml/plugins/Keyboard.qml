// Raspored tastature: prikazuje aktivan raspored; klik ili točkić prebacuje na sledeći,
// desni klik otvara spisak. Radi na X11; tamo gde raspored nije dostupan sam se sakrije.
//
// [plugins.keyboard]
// layouts = ["us", "rs(latin)", "rs"]   # prazno = rasporedi koji su već podešeni u sistemu
// labels = ["EN", "SR", "ЋИР"]          # oznake na panelu; prazno = automatski
// show_icon = false
// hide_single = false                   # sakrij kad postoji samo jedan raspored
import QtQuick 2.15
import WavePanel 1.0

PluginBase {
    id: root

    readonly property var kb: app.keyboard
    readonly property var customLabels: opt("labels", [])
    property string problem: ""     // npr. nepoznat raspored u podešavanjima
    shown: kb.available && kb.layouts.length > (opt("hide_single", false) ? 1 : 0)

    function wanted() {
        var list = opt("layouts", []), out = []
        for (var i = 0; i < list.length; i++) out.push(String(list[i]))
        return out
    }
    function label(index) {
        var custom = customLabels && customLabels[index] !== undefined ? String(customLabels[index]) : ""
        return custom !== "" ? custom : (kb.labels[index] || "?")
    }
    Component.onCompleted: {
        if (!kb.available) return
        problem = kb.configure(wanted())
        if (problem !== "") console.warn("keyboard: " + problem)
    }

    PanelButton {
        id: button
        panel: root.panel
        active: root.panel.popupOwner === button
        tooltip: root.problem !== "" ? root.problem
               : qsTr("Keyboard layout: %1").arg(kb.names[kb.current] || "")
                 + (kb.layouts.length > 1 ? "\n" + qsTr("Click or scroll: next layout") : "")
        onClicked: kb.step(1)
        onScrolled: function(direction) { kb.step(direction) }
        onRightClicked: root.panel.togglePopup(menu, button, {})

        Row {
            spacing: 5
            Icon {
                visible: root.opt("show_icon", false)
                name: "input-keyboard-symbolic|input-keyboard"
                size: Math.max(14, root.panel.iconSize - 4)
                color: root.problem !== "" ? theme.error : root.fg
                anchors.verticalCenter: parent.verticalCenter
            }
            PanelText {
                text: root.label(kb.current)
                color: root.problem !== "" ? theme.error : root.fg
                font.weight: root.bold ? Font.Bold : theme.font_weight
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    Component {
        id: menu
        PopupFrame {
            id: frame
            padding: 6
            MenuList {
                popup: frame.popup
                items: {
                    var out = []
                    for (var i = 0; i < kb.layouts.length; i++)
                        out.push({ text: root.label(i) + "  —  " + kb.names[i], toggle: "radio",
                                   checked: i === kb.current, index: i })
                    out.push({ separator: true })
                    out.push({ text: qsTr("Settings…"), index: -1 })
                    return out
                }
                onTriggered: function(item) {
                    if (item.index >= 0) kb.current = item.index
                    else app.openSettings("plugins")
                }
            }
        }
    }
}
