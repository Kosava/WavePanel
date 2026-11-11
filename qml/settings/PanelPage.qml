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
        Label { text: "Panel"; font.pixelSize: 22; font.weight: Font.DemiBold }

        Card {
            title: "Položaj"
            Opt { label: "Ivica ekrana"
                Choice { options: [{v: "bottom", t: "Dole"}, {v: "top", t: "Gore"}, {v: "left", t: "Levo"}, {v: "right", t: "Desno"}]
                         value: page.panel.position || "bottom"; onPicked: function(v) { page.set("position", v) } } }
            Opt { label: "Širina"; hint: "Automatska: panel je centriran i širok koliko i sadržaj"
                Choice { options: [{v: "full", t: "Cela širina"}, {v: "auto", t: "Automatska"}]
                         value: page.panel.width || "full"; onPicked: function(v) { page.set("width", v) } } }
            Opt { label: "Prozori ne idu ispod panela"
                Toggle { checked: page.panel.exclusive !== false; onToggled: page.set("exclusive", checked) } }
            Opt { label: "Sloj"; hint: "Samo Wayland: iznad prozora, ispod prozora ili iznad svega"
                Choice { options: [{v: "top", t: "Iznad prozora"}, {v: "bottom", t: "Ispod prozora"}, {v: "overlay", t: "Iznad svega"}]
                         value: page.panel.layer || "top"; onPicked: function(v) { page.set("layer", v) } } }
        }
        Card {
            title: "Izgled"
            Opt { label: "Tema"; hint: "Više na strani Teme"
                Choice {
                    width: 240
                    options: { backend.themesRevision; var t = backend.themes(), o = []
                               for (var i = 0; i < t.length; i++) o.push({ v: t[i].name, t: t[i].title + (t[i].dark ? "" : "  (svetla)") })
                               return o }
                    value: page.themeName
                    onPicked: function(v) { backend.setOption([], "theme", v) }
                } }
            Opt { label: "Tema ikonica"; hint: "Prazno = ona koja je podešena za GTK programe"
                TextField { width: 240; text: page.panel.icon_theme || ""; placeholderText: "npr. Papirus-Dark"
                            onEditingFinished: text.trim() === "" ? backend.removeOption(["panel"], "icon_theme") : page.set("icon_theme", text.trim()) } }
        }
        Card {
            title: "Mere"
            Label { width: parent.width; wrapMode: Text.Wrap; color: "#8b93a7"; font.pixelSize: 12
                    text: "Ove vrednosti inače određuje tema. Uključi prekidač da neku pregaziš za sve teme." }
            Repeater {
                model: [ { k: "height", t: "Visina panela", min: 16, max: 200 }, { k: "margin", t: "Odmak od ivice ekrana", min: 0, max: 200 },
                         { k: "margin_side", t: "Odmak od krajeva", min: 0, max: 2000 }, { k: "spacing", t: "Razmak između plugina", min: 0, max: 100 },
                         { k: "padding", t: "Razmak na krajevima panela", min: 0, max: 200 }, { k: "icon_size", t: "Veličina ikonica", min: 8, max: 128 } ]
                Opt {
                    required property var modelData
                    readonly property bool overridden: page.panel[modelData.k] !== undefined
                    label: modelData.t
                    hint: overridden ? "" : "iz teme: " + (page.themeGeometry[modelData.k] !== undefined ? page.themeGeometry[modelData.k] : "–")
                    Toggle { checked: parent.parent.overridden
                             onToggled: checked ? page.set(modelData.k, spin.value) : backend.removeOption(["panel"], modelData.k) }
                    SpinBox { id: spin; enabled: parent.parent.overridden; from: modelData.min; to: modelData.max; editable: true
                              value: parent.parent.overridden ? page.panel[modelData.k] : (page.themeGeometry[modelData.k] || 0)
                              onValueModified: page.set(modelData.k, value) }
                }
            }
        }
        Card {
            title: "Tastatura"
            Opt { label: "Super (Windows) taster otvara meni"
                  hint: "labwc: prečica se jednom upiše u rc.xml. X11 (Openbox…): panel sam prati taster."
                Toggle { checked: page.panel.super_key !== false; onToggled: page.set("super_key", checked) } }
        }
        Row {
            spacing: 10
            Button { text: "Otvori config.toml"; onClicked: backend.openPath(backend.configPath) }
            Label { anchors.verticalCenter: parent.verticalCenter; text: backend.configPath; color: "#8b93a7"; font.pixelSize: 11 }
        }
        Item { width: 1; height: 16 }
    }
}
