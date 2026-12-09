// Baterija. Na računaru bez baterije se sam sakrije.
//
// [plugins.battery]
// show_percent = true
// low = 20                    # ispod ovoga ikonica menja boju i stiže obaveštenje
// critical = 8
// notify = true               # obaveštenje preko notify-send
import QtQuick 2.15
import WavePanel 1.0

PluginBase {
    id: root

    readonly property var bat: app.battery
    readonly property int low: Number(opt("low", 20)) || 20
    readonly property int critical: Number(opt("critical", 8)) || 8
    readonly property bool isLow: !bat.charging && bat.percent <= low
    readonly property bool isCritical: !bat.charging && bat.percent <= critical
    readonly property string iconName: {
        var level = Math.round(bat.percent / 10) * 10
        var old = bat.percent >= 90 ? "full" : bat.percent >= 55 ? "good" : bat.percent >= 25 ? "low"
                : bat.percent >= 10 ? "caution" : "empty"
        var c = bat.charging ? "-charging" : ""
        return "battery-level-" + level + c + "-symbolic|battery-" + old + c + "-symbolic|battery-symbolic"
    }
    readonly property string timeText: {
        if (bat.minutesLeft <= 0) return ""
        var h = Math.floor(bat.minutesLeft / 60), m = bat.minutesLeft % 60
        var t = h > 0 ? qsTr("%1 h %2 min").arg(h).arg(m) : qsTr("%1 min").arg(m)
        return bat.charging ? qsTr("%1 until full").arg(t) : qsTr("%1 remaining").arg(t)
    }
    property string warned: ""      // da obaveštenje ne stiže više puta za isti nivo
    shown: bat.present

    function check() {
        if (!opt("notify", true) || !bat.present) return
        var level = isCritical ? "critical" : isLow ? "low" : ""
        if (level !== "" && level !== warned)
            bat.notify(isCritical ? qsTr("Battery almost empty") : qsTr("Battery low"),
                       qsTr("%1% — plug in the charger").arg(bat.percent), isCritical)
        warned = level
    }
    Connections { target: root.bat; function onChanged() { root.check() } }
    Component.onCompleted: check()

    PanelButton {
        panel: root.panel
        hoverable: false
        tooltip: bat.status + " — " + bat.percent + "%" + (root.timeText !== "" ? "\n" + root.timeText : "")

        Row {
            spacing: 5
            Icon {
                name: root.iconName
                size: Math.max(14, root.panel.iconSize - 4)
                color: root.isCritical ? theme.error : root.isLow ? "#f5a524" : root.fg
                anchors.verticalCenter: parent.verticalCenter
            }
            PanelText {
                visible: root.opt("show_percent", true) && !root.vertical
                text: bat.percent + "%"
                color: root.isCritical ? theme.error : root.fg
                font.weight: root.bold ? Font.Bold : theme.font_weight
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
}
