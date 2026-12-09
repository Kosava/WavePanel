import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    id: page
    readonly property var layoutData: backend.config.layout || ({})
    readonly property var available: { backend.language; return backend.availablePlugins() }
    readonly property var instances: {
        var out = []
        var secs = ["start", "center", "end"]
        for (var s = 0; s < secs.length; s++) {
            var list = layoutData[secs[s]] || []
            for (var i = 0; i < list.length; i++)
                if (out.indexOf(list[i]) < 0 && backend.pluginOptions(list[i].split("#")[0]).length > 0) out.push(list[i])
        }
        return out
    }
    property string current: ""
    readonly property string selected: instances.indexOf(current) >= 0 ? current : (instances[0] || "")
    readonly property var options: { backend.language; return selected !== "" ? backend.pluginOptions(selected.split("#")[0]) : [] }
    readonly property var values: (backend.config.plugins || ({}))[selected] || ({})
    // executor#ram nasleđuje ono što je zadato u [plugins.executor]
    readonly property var baseValues: (backend.config.plugins || ({}))[selected.split("#")[0]] || ({})

    function title(instance) {
        var base = instance.split("#")[0]
        for (var i = 0; i < available.length; i++)
            if (available[i].name === base) return available[i].title + (instance.indexOf("#") > 0 ? "  #" + instance.split("#")[1] : "")
        return instance
    }
    function value(opt) {
        if (values[opt.key] !== undefined) return values[opt.key]
        if (baseValues[opt.key] !== undefined) return baseValues[opt.key]
        return opt["default"]
    }
    function set(key, v) { backend.setOption(["plugins", selected], key, v) }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 18

        ColumnLayout {
            Layout.preferredWidth: 210
            Layout.minimumWidth: 210
            Layout.maximumWidth: 210
            Layout.fillHeight: true
            Label { text: qsTr("Plugins"); font.pixelSize: 22; font.weight: Font.DemiBold; bottomPadding: 6 }
            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 3
                model: page.instances
                delegate: Rectangle {
                    required property string modelData
                    width: ListView.view.width
                    height: 38
                    radius: 8
                    color: page.selected === modelData ? "#283350" : hover.containsMouse ? "#1c212d" : "transparent"
                    Label { x: 12; anchors.verticalCenter: parent.verticalCenter; text: page.title(modelData) }
                    MouseArea { id: hover; anchors.fill: parent; hoverEnabled: true; onClicked: page.current = parent.modelData }
                }
            }
            Label { Layout.fillWidth: true; wrapMode: Text.Wrap; color: "#8b93a7"; font.pixelSize: 11
                    text: qsTr("These are the plugins on the panel. Adding and removing is on the Layout page.") }
        }

        ScrollView {
            id: form
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            Column {
                width: form.availableWidth - 8
                spacing: 14
                Label { text: page.selected !== "" ? page.title(page.selected) : qsTr("No plugins with settings")
                        font.pixelSize: 18; font.weight: Font.DemiBold; topPadding: 6 }
                Card {
                    visible: page.options.length > 0
                    Repeater {
                        model: page.options
                        Opt {
                            id: row
                            required property var modelData
                            readonly property var current: page.value(modelData)
                            readonly property bool isSet: page.values[modelData.key] !== undefined
                            // lista sa ručnim stavkama ({ icon, command }) se uređuje samo u fajlu
                            readonly property bool complexList: {
                                if (modelData.type !== "list") return false
                                var l = current || []
                                for (var i = 0; i < l.length; i++) if (typeof l[i] !== "string") return true
                                return false
                            }
                            label: modelData.label
                            hint: (modelData.hint || "") + (complexList ? "  " + qsTr("Contains hand-written entries — edit in config.toml.") : "")

                            Toggle { visible: row.modelData.type === "bool"; checked: row.current === true
                                     onToggled: page.set(row.modelData.key, checked) }
                            SpinBox { visible: row.modelData.type === "int"; editable: true
                                      from: row.modelData.min !== undefined ? row.modelData.min : 0
                                      to: row.modelData.max !== undefined ? row.modelData.max : 100000
                                      value: row.modelData.type === "int" ? Number(row.current) || 0 : 0
                                      onValueModified: page.set(row.modelData.key, value) }
                            Choice { visible: row.modelData.type === "choice"; width: 190
                                     options: row.modelData.choices || []; value: row.current
                                     onPicked: function(v) { page.set(row.modelData.key, v) } }
                            Choice { visible: row.modelData.type === "theme"; width: 190
                                     options: { backend.themesRevision; var t = backend.themes(), o = [{ v: "", t: qsTr("same as the panel") }]
                                                for (var i = 0; i < t.length; i++) o.push({ v: t[i].name, t: t[i].title }); return o }
                                     value: row.current || ""
                                     onPicked: function(v) { page.set(row.modelData.key, v) } }
                            TextField { visible: row.modelData.type === "string"; width: 300
                                        text: row.modelData.type === "string" ? String(row.current === undefined ? "" : row.current) : ""
                                        onEditingFinished: if (text !== String(row.current)) page.set(row.modelData.key, text) }
                            TextField { visible: row.modelData.type === "list"; width: 300; enabled: !row.complexList
                                        text: row.modelData.type === "list" && !row.complexList ? (row.current || []).join(", ") : "…"
                                        placeholderText: qsTr("comma-separated")
                                        onEditingFinished: {
                                            var parts = text.split(","), out = []
                                            for (var i = 0; i < parts.length; i++) if (parts[i].trim() !== "") out.push(parts[i].trim())
                                            if (out.join(", ") !== (row.current || []).join(", ")) page.set(row.modelData.key, out)
                                        } }
                            ToolButton { text: "↺"; visible: row.isSet; width: 30
                                         ToolTip.visible: hovered; ToolTip.text: qsTr("Reset to default")
                                         onClicked: backend.removeOption(["plugins", page.selected], row.modelData.key) }
                        }
                    }
                }
                Item { width: 1; height: 12 }
            }
        }
    }
}
