// Glavni meni: pretraga, kategorije, često korišćeno, korisnik i gašenje.
// Otvara se klikom, Super tasterom (labwc) ili komandom: wavepanel-qt --toggle-menu
//
// [plugins.menu]
// icon = "auto"               # "auto" = logo distribucije, ili ime ikonice / putanja
// label = ""                  # tekst pored ikonice
// theme = ""                  # "" = prati panel, ili ime bilo koje teme (npr. "latte")
// layout = "auto"             # auto (tema predlaže) | classic | grid | list
// align = "button"            # button (uz dugme) | center (sredina ekrana)
// header = "auto"             # auto | top | bottom — korisnik i dugmad za gašenje
// show_user = true
// show_descriptions = true
// default_category = "auto"   # auto | all | frequent
// power = ["lock", "logout", "reboot", "poweroff"]   # može i "suspend"
// confirm = true              # odjava/restart/gašenje traže drugi klik
// lock_command, logout_command, suspend_command, reboot_command, poweroff_command
import QtQuick 2.15
import WavePanel 1.0

PluginBase {
    id: root

    // tema menija: sopstvena (bilo koja tema po imenu) ili ista kao panel
    readonly property var mt: {
        var name = opt("theme", "")
        if (name === "") return theme
        var vars = app.themeVars(name)
        return vars.popup_bg !== undefined ? vars : theme
    }
    readonly property string iconName: {
        var icon = opt("icon", "auto")
        return icon !== "auto" && icon !== "" ? icon
             : "distributor-logo-archlinux|archlinux-logo|start-here-archlinux|distributor-logo|start-here|applications-all|view-app-grid"
    }

    function toggle() { panel.togglePopup(popupComponent, button, { plugin: root, mt: root.mt }) }

    Connections {
        target: app
        function onMenuToggleRequested(screen) {
            if (screen === "" || screen === root.panel.screenName) root.toggle()
        }
    }

    PanelButton {
        id: button
        panel: root.panel
        tooltip: qsTr("Applications")
        active: root.panel.popupOwner === button
        onClicked: root.toggle()

        Row {
            spacing: 7
            Icon {
                name: root.iconName
                size: root.panel.iconSize
                anchors.verticalCenter: parent.verticalCenter
            }
            PanelText {
                visible: text !== "" && !root.vertical
                text: root.opt("label", "")
                color: root.fg
                font.weight: root.bold ? Font.Bold : theme.font_weight
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
    Component { id: popupComponent; MenuPopup {} }
}
