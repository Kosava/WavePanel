// Dugme "prikaži radnu površinu": spusti sve prozore, drugi klik ih vraća.
//
// [plugins.showdesktop]
// icon = "user-desktop-symbolic"
import QtQuick 2.15
import WavePanel 1.0

PluginBase {
    id: root
    PanelButton {
        panel: root.panel
        tooltip: "Prikaži radnu površinu"
        padding: 6
        onClicked: app.windows.toggleShowDesktop()
        Icon {
            name: root.opt("icon", "user-desktop-symbolic|desktop-symbolic|preferences-desktop-wallpaper-symbolic|user-desktop")
            color: root.fg
            size: root.panel.iconSize - 4
        }
    }
}
