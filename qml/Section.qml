// Jedna sekcija panela: niz plugina, uz opcionu pozadinu ("pilula") iz teme.
import QtQuick 2.15

Item {
    id: section

    property var panel
    property var model: []
    readonly property bool vertical: panel.vertical
    // broj plugina koji se trenutno prikazuju (prazna sekcija se ne crta)
    readonly property int count: {
        var n = 0
        for (var i = 0; i < repeater.count; i++) {
            var host = repeater.itemAt(i)
            if (host && host.shown) n++
        }
        return n
    }
    readonly property real inner: theme.section_padding
    property real maxLength: 100000      // koliko sekcija sme da se raširi (postavlja panel)

    // prostor koji ostaje jednom pluginu kad se oduzmu svi ostali u sekciji
    function roomFor(host) {
        var used = 0, n = 0
        for (var i = 0; i < repeater.count; i++) {
            var other = repeater.itemAt(i)
            if (!other || !other.shown) continue
            n++
            if (other !== host) used += section.vertical ? other.height : other.width
        }
        return Math.max(0, maxLength - 2 * inner - used - Math.max(0, n - 1) * panel.spacing)
    }

    width: vertical ? panel.thickness : (count > 0 ? grid.width + 2 * inner : 0)
    height: vertical ? (count > 0 ? grid.height + 2 * inner : 0) : panel.thickness
    visible: count > 0

    Rectangle {
        anchors.fill: parent
        color: theme.section_bg
        radius: theme.section_radius
        border.color: theme.section_border
        border.width: theme.section_border === "#00000000" ? 0 : 1
    }
    Grid {
        id: grid
        x: section.vertical ? 0 : section.inner
        y: section.vertical ? section.inner : 0
        flow: section.vertical ? Grid.TopToBottom : Grid.LeftToRight
        rows: section.vertical ? -1 : 1
        columns: section.vertical ? 1 : -1
        spacing: panel.spacing
        verticalItemAlignment: Grid.AlignVCenter
        horizontalItemAlignment: Grid.AlignHCenter

        Repeater {
            id: repeater
            model: section.model
            Loader {
                id: host
                required property var modelData
                height: section.vertical ? undefined : panel.thickness
                width: section.vertical ? panel.thickness : undefined
                readonly property bool shown: status === Loader.Ready && item !== null && item.shown !== false
                visible: shown
                Binding {
                    target: host.item
                    property: "maxLength"
                    value: section.roomFor(host)
                    when: host.status === Loader.Ready
                }
                Component.onCompleted: setSource(modelData.url, {
                    config: modelData.config,
                    instance: modelData.instance,
                    pluginName: modelData.name,
                    panel: section.panel
                })
                onStatusChanged: if (status === Loader.Error)
                    console.warn(qsTr("Plugin '%1' could not be loaded (%2)").arg(modelData.instance).arg(modelData.url))
            }
        }
    }
}
