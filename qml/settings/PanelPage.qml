import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

ScrollView {
    id: page
    contentWidth: availableWidth
    readonly property var panel: backend.config.panel || ({})
    readonly property string themeName: backend.config.theme || "default"
    readonly property var themeGeometry: { backend.themesRevision; return backend.themeData(themeName).panel || ({}) }
    function set(key, value) { backend.setOption(["panel"], key, value) }

    Column {
        width: page.availableWidth - 48
        x: 24
        y: 20
        spacing: 16
        Label { text: qsTr("Panel"); font.pixelSize: 22; font.weight: Font.DemiBold }

        Card {
            title: qsTr("Language")
            Opt { label: qsTr("Language of the panel and settings")
                  hint: qsTr("“System” uses the system language if there is a translation for it, otherwise English")
                Choice {
                    width: 240
                    options: { var o = [{ v: "auto", t: qsTr("System") }], l = backend.languages()
                               for (var i = 0; i < l.length; i++) o.push({ v: l[i].code, t: l[i].name })
                               return o }
                    value: backend.config.language || "en"
                    onPicked: function(v) { backend.setOption([], "language", v) }
                } }
        }
        Card {
            title: qsTr("Position")
            Opt { label: qsTr("Screen edge")
                Choice { options: [{v: "bottom", t: qsTr("Bottom")}, {v: "top", t: qsTr("Top")}, {v: "left", t: qsTr("Left")}, {v: "right", t: qsTr("Right")}]
                         value: page.panel.position || "bottom"; onPicked: function(v) { page.set("position", v) } } }
            Opt { label: qsTr("Width"); hint: qsTr("Automatic: the panel is centered and as wide as its content")
                Choice { options: [{v: "full", t: qsTr("Full width")}, {v: "auto", t: qsTr("Automatic")}]
                         value: page.panel.width || "full"; onPicked: function(v) { page.set("width", v) } } }
            Opt { label: qsTr("Windows don't go under the panel")
                Toggle { checked: page.panel.exclusive !== false; onToggled: page.set("exclusive", checked) } }
            Opt { label: qsTr("Layer"); hint: qsTr("Wayland only: above windows, below windows or above everything")
                Choice { options: [{v: "top", t: qsTr("Above windows")}, {v: "bottom", t: qsTr("Below windows")}, {v: "overlay", t: qsTr("Above everything")}]
                         value: page.panel.layer || "top"; onPicked: function(v) { page.set("layer", v) } } }
        }
        Card {
            title: qsTr("Appearance")
            Opt { label: qsTr("Theme"); hint: qsTr("More on the Themes page")
                Choice {
                    width: 240
                    options: { backend.themesRevision; var t = backend.themes(), o = []
                               for (var i = 0; i < t.length; i++) o.push({ v: t[i].name, t: t[i].title + (t[i].dark ? "" : qsTr("  (light)")) })
                               return o }
                    value: page.themeName
                    onPicked: function(v) { backend.setOption([], "theme", v) }
                } }
            Opt { label: qsTr("Icon theme"); hint: qsTr("Empty = the one set for GTK applications")
                TextField { width: 240; text: page.panel.icon_theme || ""; placeholderText: qsTr("e.g. Papirus-Dark")
                            onEditingFinished: text.trim() === "" ? backend.removeOption(["panel"], "icon_theme") : page.set("icon_theme", text.trim()) } }
        }
        Card {
            title: qsTr("Sizes")
            Label { width: parent.width; wrapMode: Text.Wrap; color: "#8b93a7"; font.pixelSize: 12
                    text: qsTr("These values normally come from the theme. Turn on the switch to override one for all themes.") }
            Repeater {
                model: [ { k: "height", t: qsTr("Panel height"), min: 16, max: 200 }, { k: "margin", t: qsTr("Distance from the screen edge"), min: 0, max: 200 },
                         { k: "margin_side", t: qsTr("Distance from the ends"), min: 0, max: 2000 }, { k: "spacing", t: qsTr("Space between plugins"), min: 0, max: 100 },
                         { k: "padding", t: qsTr("Space at the panel ends"), min: 0, max: 200 }, { k: "icon_size", t: qsTr("Icon size"), min: 8, max: 128 } ]
                Opt {
                    required property var modelData
                    readonly property bool overridden: page.panel[modelData.k] !== undefined
                    label: modelData.t
                    hint: overridden ? "" : qsTr("from the theme: %1").arg(page.themeGeometry[modelData.k] !== undefined ? page.themeGeometry[modelData.k] : "–")
                    Toggle { checked: parent.parent.overridden
                             onToggled: checked ? page.set(modelData.k, spin.value) : backend.removeOption(["panel"], modelData.k) }
                    SpinBox { id: spin; enabled: parent.parent.overridden; from: modelData.min; to: modelData.max; editable: true
                              value: parent.parent.overridden ? page.panel[modelData.k] : (page.themeGeometry[modelData.k] || 0)
                              onValueModified: page.set(modelData.k, value) }
                }
            }
        }
        Card {
            title: qsTr("Keyboard")
            Opt { label: qsTr("Super (Windows) key opens the menu")
                  hint: qsTr("labwc: the binding is written to rc.xml once. X11 (Openbox…): the panel watches the key itself.")
                Toggle { checked: page.panel.super_key !== false; onToggled: page.set("super_key", checked) } }
        }
        Row {
            spacing: 10
            Button { text: qsTr("Open config.toml"); onClicked: backend.openPath(backend.configPath) }
            Label { anchors.verticalCenter: parent.verticalCenter; text: backend.configPath; color: "#8b93a7"; font.pixelSize: 11 }
        }
        Item { width: 1; height: 16 }
    }
}
