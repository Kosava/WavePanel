import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    id: page
    readonly property string active: backend.config.theme || "default"
    property string picked: ""
    readonly property var list: { backend.themesRevision; return backend.themes() }
    readonly property string selected: { for (var i = 0; i < list.length; i++) if (list[i].name === picked) return picked; return active }
    readonly property var info: { for (var i = 0; i < list.length; i++) if (list[i].name === selected) return list[i]; return ({}) }
    readonly property var themeData: { backend.themesRevision; return backend.themeData(selected) }
    readonly property var own: { backend.themesRevision; return backend.themeOverrides(selected) }

    readonly property var groups: [
        { title: qsTr("Colors"), section: "vars", items: [
            ["bg", qsTr("Panel background"), "color"], ["fg", qsTr("Text"), "color"], ["fg_dim", qsTr("Secondary text"), "color"],
            ["accent", qsTr("Accent"), "color"], ["accent_fg", qsTr("Text on accent"), "color"],
            ["hover", qsTr("Button under the mouse"), "color"], ["active", qsTr("Active button"), "color"],
            ["border", qsTr("Panel border"), "color"], ["edge", qsTr("Line toward the desktop"), "color"],
            ["separator", qsTr("Separator"), "color"], ["section_bg", qsTr("Section background (pills)"), "color"],
            ["section_border", qsTr("Section border"), "color"], ["task_indicator", qsTr("Active window line"), "color"],
            ["popup_bg", qsTr("Popup and menu background"), "color"], ["popup_fg", qsTr("Popup text"), "color"],
            ["popup_border", qsTr("Popup border"), "color"], ["selected", qsTr("Selected menu item"), "color"],
            ["input_bg", qsTr("Search field"), "color"], ["error", qsTr("Error / warning"), "color"] ] },
        { title: qsTr("Shape"), section: "vars", items: [
            ["radius", qsTr("Panel corner radius"), "int", 0, 40], ["border_width", qsTr("Panel border width"), "int", 0, 6],
            ["item_radius", qsTr("Button corner radius"), "int", 0, 30], ["item_padding", qsTr("Button width (inner padding)"), "int", 0, 30],
            ["item_inset", qsTr("Hover background inset"), "int", 0, 16], ["section_radius", qsTr("Section corner radius"), "int", 0, 40],
            ["section_padding", qsTr("Section inner padding"), "int", 0, 30], ["separator_width", qsTr("Separator width (0 = none)"), "int", 0, 6],
            ["popup_radius", qsTr("Popup corner radius"), "int", 0, 30], ["task_width", qsTr("Maximum task width"), "int", 60, 400],
            ["task_indicator_height", qsTr("Active window line width (0 = none)"), "int", 0, 8] ] },
        { title: qsTr("Panel sizes"), section: "panel", items: [
            ["height", qsTr("Height"), "int", 16, 200], ["margin", qsTr("Distance from the screen edge (> 0 = floating)"), "int", 0, 200],
            ["margin_side", qsTr("Distance from the ends"), "int", 0, 2000], ["spacing", qsTr("Space between plugins"), "int", 0, 100],
            ["padding", qsTr("Space at the ends"), "int", 0, 200], ["icon_size", qsTr("Icon size"), "int", 8, 128] ] },
        { title: qsTr("Font"), section: "vars", items: [
            ["font_family", qsTr("Font"), "string"], ["font_size", qsTr("Size (px)"), "int", 8, 30],
            ["font_weight", qsTr("Weight (400 regular, 700 bold)"), "int", 100, 900] ] },
        { title: qsTr("Menu"), section: "vars", items: [
            ["menu_layout", qsTr("Style"), "choice", ["classic", "grid", "list"]], ["menu_header", qsTr("User and power options"), "choice", ["top", "bottom"]],
            ["menu_width", qsTr("Width (classic)"), "int", 360, 1200], ["menu_height", qsTr("Height"), "int", 300, 1200],
            ["menu_icon_size", qsTr("Icon size"), "int", 16, 64] ] }
    ]

    function value(section, key) { return (themeData[section] || ({}))[key] }
    function isOwn(section, key) { return (own[section] || ({}))[key] !== undefined }
    function set(section, key, v) { backend.setThemeValue(selected, [section], key, v) }

    ColorPicker {
        id: colorPicker
        property string section: "vars"
        property string key: ""
        anchors.centerIn: parent
        onPicked: function(value) { page.set(section, key, value) }
    }
    Popup {     // ime nove teme
        id: copyDialog
        anchors.centerIn: parent
        modal: true
        padding: 18
        background: Rectangle { color: "#1b202b"; radius: 12; border.color: "#343c4d" }
        onAboutToShow: { nameField.text = qsTr("%1 (mine)").arg(page.info.title || ""); nameField.forceActiveFocus(); nameField.selectAll() }
        function accept() {
            var name = backend.copyTheme(page.selected, nameField.text)
            if (name !== "") { page.picked = name; backend.setOption([], "theme", name) }
            close()
        }
        contentItem: Column {
            spacing: 12
            Label { text: qsTr("Name of the new theme"); font.weight: Font.DemiBold }
            TextField { id: nameField; width: 280; onAccepted: copyDialog.accept() }
            Label { width: 280; wrapMode: Text.Wrap; color: "#8b93a7"; font.pixelSize: 11
                    text: qsTr("The copy goes to your themes folder and becomes the panel theme right away, so you see every change live.") }
            Row { spacing: 8
                Button { text: qsTr("Create"); highlighted: true; onClicked: copyDialog.accept() }
                Button { text: qsTr("Cancel"); onClicked: copyDialog.close() } }
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 18

        ColumnLayout {
            Layout.preferredWidth: 300
            Layout.maximumWidth: 300
            Layout.fillHeight: true
            Label { text: qsTr("Themes"); font.pixelSize: 22; font.weight: Font.DemiBold; bottomPadding: 6 }
            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 6
                model: page.list
                delegate: Rectangle {
                    id: cardItem
                    required property var modelData
                    width: ListView.view.width
                    height: 58
                    radius: 10
                    color: page.selected === modelData.name ? "#283350" : hover.containsMouse ? "#1c212d" : "#181c26"
                    border.color: page.selected === modelData.name ? "#5b8cff" : "#232a38"
                    Rectangle {     // mali pregled: boja panela, tekst, akcenat
                        x: 8; y: 8; width: 96; height: 42; radius: 7
                        color: cardItem.modelData.bg
                        border.color: "#30ffffff"
                        Rectangle { x: 8; y: 12; width: 18; height: 18; radius: 5; color: cardItem.modelData.accent }
                        Rectangle { x: 34; y: 14; width: 50; height: 5; radius: 2; color: cardItem.modelData.fg }
                        Rectangle { x: 34; y: 24; width: 32; height: 5; radius: 2; color: cardItem.modelData.dim }
                    }
                    Column {
                        x: 114
                        width: parent.width - 124
                        anchors.verticalCenter: parent.verticalCenter
                        Label { text: cardItem.modelData.title; font.weight: Font.DemiBold; width: parent.width; elide: Text.ElideRight }
                        Label { color: page.active === cardItem.modelData.name ? "#7fd18b" : "#8b93a7"; font.pixelSize: 11
                                text: (page.active === cardItem.modelData.name ? qsTr("in use") : cardItem.modelData.dark ? qsTr("dark") : qsTr("light"))
                                      + (cardItem.modelData.user ? qsTr(" · yours") : "") }
                    }
                    MouseArea { id: hover; anchors.fill: parent; hoverEnabled: true
                                onClicked: page.picked = cardItem.modelData.name
                                onDoubleClicked: backend.setOption([], "theme", cardItem.modelData.name) }
                }
            }
        }

        ScrollView {
            id: editor
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            Column {
                width: editor.availableWidth - 8
                spacing: 14
                Label { text: page.info.title || ""; font.pixelSize: 18; font.weight: Font.DemiBold; topPadding: 6 }
                Label { width: parent.width; wrapMode: Text.Wrap; color: "#8b93a7"; visible: text !== ""; text: page.info.description || "" }
                Flow {
                    width: parent.width
                    spacing: 8
                    Button { text: page.active === page.selected ? qsTr("In use") : qsTr("Use this theme"); highlighted: true
                             enabled: page.active !== page.selected
                             onClicked: backend.setOption([], "theme", page.selected) }
                    Button { text: page.info.user ? qsTr("Make a copy") : qsTr("Copy and edit"); onClicked: copyDialog.open() }
                    Button { text: qsTr("Open folder"); visible: page.info.user === true; onClicked: backend.openPath(backend.themePath(page.selected)) }
                    Button { text: qsTr("Delete"); visible: page.info.user === true
                             onClicked: { var name = page.selected
                                          if (page.active === name) backend.setOption([], "theme", "default")
                                          page.picked = ""; backend.deleteTheme(name) } }
                }
                Rectangle {
                    visible: page.info.user !== true
                    width: parent.width; height: note.implicitHeight + 24; radius: 10
                    color: "#181c26"; border.color: "#232a38"
                    Label { id: note; x: 14; y: 12; width: parent.width - 28; wrapMode: Text.Wrap; color: "#aeb6c8"
                            text: qsTr("This is a built-in theme and cannot be changed. “Copy and edit” makes your own copy that you can adjust: colors, shape, sizes, font and menu style.") }
                }
                Repeater {
                    model: page.info.user === true ? page.groups : []
                    Card {
                        id: group
                        required property var modelData
                        title: modelData.title
                        Repeater {
                            model: group.modelData.items
                            Opt {
                                id: row
                                required property var modelData
                                readonly property string key: modelData[0]
                                readonly property string kind: modelData[2]
                                readonly property var current: page.value(group.modelData.section, key)
                                readonly property bool own: page.isOwn(group.modelData.section, key)
                                label: modelData[1]
                                hint: kind === "color" && String(current).charAt(0) === "$" ? qsTr("same as: %1").arg(String(current).slice(1)) : ""

                                Rectangle {     // boja: klik otvara birač
                                    visible: row.kind === "color"
                                    width: 46; height: 30; radius: 6
                                    border.color: "#4a5368"
                                    color: "#2a3040"
                                    Grid {      // šah-polja ispod providnih boja
                                        anchors.fill: parent; anchors.margins: 1; columns: 6; clip: true
                                        Repeater { model: 24; Rectangle { required property int index; width: 8; height: 8
                                                                         color: (index + Math.floor(index / 6)) % 2 ? "#555c6c" : "#3a4050" } }
                                    }
                                    Rectangle { anchors.fill: parent; anchors.margins: 1; radius: 5
                                                color: row.kind === "color" ? backend.resolveColor(page.selected, String(row.current)) : "transparent" }
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                                onClicked: { colorPicker.section = group.modelData.section; colorPicker.key = row.key
                                                             colorPicker.initial = backend.resolveColor(page.selected, String(row.current)); colorPicker.open() } }
                                }
                                TextField { visible: row.kind === "color" || row.kind === "string"; width: 170
                                            text: row.current === undefined ? "" : String(row.current)
                                            onEditingFinished: if (text.trim() !== "" && text !== String(row.current)) page.set(group.modelData.section, row.key, text.trim()) }
                                SpinBox { visible: row.kind === "int"; editable: true
                                          from: row.kind === "int" ? row.modelData[3] : 0; to: row.kind === "int" ? row.modelData[4] : 100
                                          value: row.kind === "int" ? Number(row.current) || 0 : 0
                                          onValueModified: page.set(group.modelData.section, row.key, value) }
                                Choice { visible: row.kind === "choice"; width: 170
                                         options: row.kind === "choice" ? row.modelData[3] : []; value: row.current
                                         onPicked: function(v) { page.set(group.modelData.section, row.key, v) } }
                                ToolButton { text: "↺"; width: 30; visible: row.own
                                             ToolTip.visible: hovered; ToolTip.text: qsTr("Reset to default")
                                             onClicked: backend.resetThemeValue(page.selected, [group.modelData.section], row.key) }
                            }
                        }
                    }
                }
                Item { width: 1; height: 12 }
            }
        }
    }
}
