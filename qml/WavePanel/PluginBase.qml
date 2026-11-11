// Osnova svakog plugina. Plugin je QML fajl čiji je koren PluginBase:
//
//   import QtQuick 2.15
//   import WavePanel 1.0
//   PluginBase {
//       id: root
//       PanelButton {
//           panel: root.panel
//           PanelText { text: root.opt("text", "zdravo"); color: root.fg }
//       }
//   }
//
// Panel postavlja: config (tabela iz [plugins.ime]), instance ("ime#instanca"),
// pluginName ("ime") i panel (položaj, debljina, tooltip, popup).
import QtQuick 2.15

Item {
    id: base

    property var config: ({})
    property string instance: ""
    property string pluginName: ""
    property var panel: null
    default property alias content: holder.data
    // false = plugin se trenutno ne prikazuje (npr. executor bez izlaza, baterija na desktopu)
    property bool shown: true
    // Koliko mesta plugin sme da zauzme duž panela (postavlja sekcija). Plugini koji se
    // šire i skupljaju, kao taskbar, prema ovome računaju širinu stavki.
    property real maxLength: 100000
    visible: shown

    readonly property bool vertical: panel ? panel.vertical : false

    // Podešavanje iz configa, uz podrazumevanu vrednost.
    function opt(key, fallback) {
        var v = config ? config[key] : undefined
        return (v === undefined || v === null) ? fallback : v
    }
    // Izgled iz teme: [plugin."ime#instanca"] pa [plugin.ime], inače fallback.
    function tv(key, fallback) {
        var all = theme.plugins || {}
        var a = all[instance]
        if (a && a[key] !== undefined) return a[key]
        var b = all[pluginName]
        if (b && b[key] !== undefined) return b[key]
        return fallback
    }

    readonly property color fg: tv("fg", theme.fg)
    readonly property color fgDim: tv("fg_dim", theme.fg_dim)
    readonly property bool bold: tv("bold", false)
    readonly property real pad: tv("padding", 0)

    implicitWidth: vertical ? (panel ? panel.thickness : 40) : holder.childrenRect.width + 2 * pad
    implicitHeight: vertical ? holder.childrenRect.height + 2 * pad : (panel ? panel.thickness : 40)

    Rectangle {
        anchors.fill: parent
        color: base.tv("bg", "transparent")
        radius: base.tv("radius", 0)
        border.color: base.tv("border", "transparent")
        border.width: base.tv("border", "") !== "" ? 1 : 0
    }
    Item {
        id: holder
        anchors.fill: parent
        anchors.leftMargin: base.vertical ? 0 : base.pad
        anchors.rightMargin: base.vertical ? 0 : base.pad
        anchors.topMargin: base.vertical ? base.pad : 0
        anchors.bottomMargin: base.vertical ? base.pad : 0
    }
}
