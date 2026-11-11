// Sat. Levi klik otvara kalendar.
//
// [plugins.clock]
// format = "%H:%M"            # strftime format
// format2 = "%a %d.%m."       # drugi deo (datum); "" = bez njega
// tooltip_format = "%A, %d. %B %Y."
// on_middle_click = ""        # komanda
import QtQuick 2.15
import WavePanel 1.0

PluginBase {
    id: root

    readonly property string format: opt("format", "%H:%M")
    readonly property string format2: opt("format2", "%a %d.%m.")
    readonly property bool seconds: /%[STrs]/.test(format + format2)
    property string time: ""
    property string date: ""
    property string tip: ""

    function refresh() {
        time = app.strftime(format)
        date = app.strftime(format2)
        tip = app.strftime(opt("tooltip_format", "%A, %d. %B %Y."))
        // probudi se tačno na početku sledeće sekunde/minuta
        var now = new Date()
        var ms = seconds ? 1000 - now.getMilliseconds()
                         : (60 - now.getSeconds()) * 1000 - now.getMilliseconds()
        tick.interval = Math.max(20, ms + 5)
        tick.restart()
    }
    Component.onCompleted: refresh()
    Timer { id: tick; onTriggered: root.refresh() }

    PanelButton {
        id: button
        panel: root.panel
        tooltip: root.tip
        active: root.panel.popupOwner === button
        onClicked: root.panel.togglePopup(calendar, button)
        onMiddleClicked: if (root.opt("on_middle_click", "") !== "") app.run(root.opt("on_middle_click", ""))

        Grid {
            flow: root.vertical ? Grid.TopToBottom : Grid.LeftToRight
            rows: root.vertical ? -1 : 1
            columns: root.vertical ? 1 : -1
            spacing: root.vertical ? 0 : 8
            verticalItemAlignment: Grid.AlignVCenter
            horizontalItemAlignment: Grid.AlignHCenter
            PanelText {
                text: root.time
                color: root.fg
                // uspravan panel: tekst se smanji da stane u debljinu panela
                width: root.vertical ? root.panel.thickness - 6 : implicitWidth
                horizontalAlignment: Text.AlignHCenter
                fontSizeMode: root.vertical ? Text.HorizontalFit : Text.FixedSize
                minimumPixelSize: 7
                font.weight: root.bold ? Font.Bold : Font.DemiBold
            }
            PanelText {
                visible: text !== ""
                text: root.date
                color: root.tv("fg", theme.fg_dim)
                width: root.vertical ? root.panel.thickness - 6 : implicitWidth
                horizontalAlignment: Text.AlignHCenter
                fontSizeMode: root.vertical ? Text.HorizontalFit : Text.FixedSize
                minimumPixelSize: 7
                font.pixelSize: root.vertical ? theme.font_size - 2 : theme.font_size
                font.weight: root.bold ? Font.Bold : theme.font_weight
            }
        }
    }
    Component { id: calendar; CalendarPopup {} }
}
