// Executor — prikazuje izlaz komande, kao executor u tint2-u.
// Više instanci: "executor#ime" u layout-u i [plugins."executor#ime"] u configu.
//
// command = "free -m | awk '/^Mem/ {printf \"%.1fG\", $3/1024}'"
// interval = 5            # sekunde; 0 = samo jednom
// timeout = 10            # posle toliko sekundi komanda se prekida
// icon = ""               # ime ikonice ili putanja
// prefix = ""             # tekst ispred izlaza
// markup = false          # true = izlaz je HTML-oliki markup (<b>, <font color=…>)
// max_length = 40
// on_click / on_middle_click / on_right_click / on_scroll_up / on_scroll_down = komande
// tooltip_command = ""    # komanda čiji izlaz ide u tooltip
import QtQuick 2.15
import WavePanel 1.0
import WavePanel.Native 1.0

PluginBase {
    id: root

    readonly property bool clickable: opt("on_click", "") !== "" || opt("on_middle_click", "") !== ""
                                      || opt("on_right_click", "") !== ""
    property string text: ""
    property bool failed: false
    shown: text !== "" || opt("icon", "") !== ""

    function firstLine(s) { var t = s.trim(); var i = t.indexOf("\n"); return i < 0 ? t : t.slice(0, i) }
    function act(key) { var c = opt(key, ""); if (c !== "") { app.run(c); again.restart() } }

    Process {
        id: main
        command: root.opt("command", "echo executor")
        interval: Number(root.opt("interval", 5)) || 0
        timeout: Number(root.opt("timeout", 10)) || 0
        onFinished: {
            var out = root.firstLine(output)
            root.failed = out === "" && errorText !== ""
            if (root.failed) {
                var lines = errorText.split("\n")
                root.text = "⚠ " + lines[lines.length - 1]
            } else {
                var max = Number(root.opt("max_length", 40)) || 40
                root.text = root.opt("prefix", "") + (out.length > max ? out.slice(0, max - 1) + "…" : out)
            }
        }
    }
    Process {
        id: tip
        command: root.opt("tooltip_command", "")
        interval: main.interval
        timeout: main.timeout
        onFinished: button.tooltip = output.trim()
    }
    Timer { id: again; interval: 150; onTriggered: main.run() }   // posle klika/točkića odmah osveži

    PanelButton {
        id: button
        panel: root.panel
        hoverable: root.clickable
        onClicked: root.act("on_click")
        onMiddleClicked: root.act("on_middle_click")
        onRightClicked: root.act("on_right_click")
        onScrolled: function(direction) { root.act(direction < 0 ? "on_scroll_up" : "on_scroll_down") }

        Grid {
            flow: root.vertical ? Grid.TopToBottom : Grid.LeftToRight
            rows: root.vertical ? -1 : 1
            columns: root.vertical ? 1 : -1
            spacing: root.vertical ? 2 : 6
            verticalItemAlignment: Grid.AlignVCenter
            horizontalItemAlignment: Grid.AlignHCenter
            Icon {
                visible: name !== ""
                name: root.opt("icon", "")
                size: Math.max(12, root.panel.iconSize - 6)
            }
            PanelText {
                visible: text !== ""
                text: root.text
                width: root.vertical ? root.panel.thickness - 6 : implicitWidth
                horizontalAlignment: Text.AlignHCenter
                fontSizeMode: root.vertical ? Text.HorizontalFit : Text.FixedSize
                minimumPixelSize: 7
                color: root.failed ? theme.error : root.fg
                font.weight: root.bold ? Font.Bold : theme.font_weight
                textFormat: root.opt("markup", false) && !root.failed ? Text.StyledText : Text.PlainText
            }
        }
    }
}
