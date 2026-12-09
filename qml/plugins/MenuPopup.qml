// Sadržaj menija. Tastaturu obrađuje sam (handleKey), pa kucanje radi isto na Waylandu i X11.
import QtQuick 2.15
import WavePanel 1.0

Rectangle {
    id: menu

    property var popup: null
    property var plugin: null
    property var mt: theme

    function opt(key, fallback) { return plugin ? plugin.opt(key, fallback) : fallback }

    readonly property string layoutMode: {
        var l = opt("layout", "auto")
        return l === "classic" || l === "grid" || l === "list" ? l : mt.menu_layout
    }
    readonly property bool grid: layoutMode === "grid"
    readonly property bool headerOnTop: {
        var h = opt("header", "auto")
        return (h === "top" || h === "bottom" ? h : mt.menu_header) === "top"
    }
    readonly property bool popupCentered: opt("align", "button") === "center"
    readonly property int pad: 12

    property string query: ""
    property string category: "all"
    property int selected: 0
    property string confirming: ""          // dugme za gašenje koje čeka drugi klik

    readonly property var categories: { app.apps.revision; return app.apps.categories() }
    readonly property var results: { app.apps.revision; return app.apps.search(query, category) }
    readonly property int columns: grid ? Math.max(1, Math.floor(view.width / view.cellWidth)) : 1

    implicitWidth: grid ? mt.menu_grid_width : layoutMode === "list" ? mt.menu_list_width : mt.menu_width
    implicitHeight: mt.menu_height
    color: mt.popup_bg
    radius: app.composited ? mt.popup_radius : 0
    border.color: mt.popup_border
    border.width: 1

    Component.onCompleted: {
        var start = opt("default_category", "auto")
        var hasFrequent = false
        for (var i = 0; i < categories.length; i++)
            if (categories[i].id === "frequent") hasFrequent = true
        category = (start === "frequent" || (start === "auto" && layoutMode !== "classic")) && hasFrequent
                 ? "frequent" : "all"
    }
    onQueryChanged: selected = 0
    onCategoryChanged: selected = 0
    onSelectedChanged: view.positionViewAtIndex(selected, grid ? GridView.Contain : ListView.Contain)

    function launch(index) {
        if (index < 0 || index >= results.length) return
        var id = results[index].id
        if (popup) popup.close()
        app.apps.launch(id)
    }
    function move(delta) {
        if (results.length === 0) return
        selected = Math.max(0, Math.min(results.length - 1, selected + delta))
    }
    function stepCategory(delta) {
        var i = 0
        for (var k = 0; k < categories.length; k++)
            if (categories[k].id === category) i = k
        category = categories[(i + delta + categories.length) % categories.length].id
    }
    function power(action) {
        var needsConfirm = opt("confirm", true) && action !== "lock" && action !== "suspend"
        if (needsConfirm && confirming !== action) {
            confirming = action
            confirmTimer.restart()
            return
        }
        var command = opt(action + "_command", "")
        if (command === "") command = app.defaultCommand(action)
        if (popup) popup.close()
        app.run(command)
    }

    // Vraća true ako je taster obrađen (inače Escape zatvara meni).
    function handleKey(key, text, modifiers) {
        var ctrl = (modifiers & Qt.ControlModifier) !== 0
        var alt = (modifiers & Qt.AltModifier) !== 0
        if (contextApp !== null) { contextApp = null; return true }
        if (key === Qt.Key_Escape) {
            if (query === "") return false
            query = ""
            return true
        }
        if (key === Qt.Key_Return || key === Qt.Key_Enter) { launch(selected); return true }
        if (key === Qt.Key_Down) { move(columns); return true }
        if (key === Qt.Key_Up) { move(-columns); return true }
        if (key === Qt.Key_PageDown) { move(columns * 6); return true }
        if (key === Qt.Key_PageUp) { move(-columns * 6); return true }
        if (key === Qt.Key_Home) { selected = 0; return true }
        if (key === Qt.Key_End) { selected = Math.max(0, results.length - 1); return true }
        if (key === Qt.Key_Tab || key === Qt.Key_Backtab) {
            if (query === "") stepCategory(key === Qt.Key_Tab ? 1 : -1)
            return true
        }
        if (key === Qt.Key_Left || key === Qt.Key_Right) {
            if (grid) move(key === Qt.Key_Right ? 1 : -1)
            else if (query === "") stepCategory(key === Qt.Key_Right ? 1 : -1)
            return true
        }
        if (key === Qt.Key_Backspace) {
            query = ctrl ? "" : query.slice(0, -1)
            return true
        }
        if (ctrl && key === Qt.Key_U) { query = ""; return true }
        if (!ctrl && !alt && text.length === 1 && text.charCodeAt(0) >= 32 && text.charCodeAt(0) !== 127) {
            query += text
            return true
        }
        return false
    }

    Timer { id: confirmTimer; interval: 3500; onTriggered: menu.confirming = "" }

    // desni klik na program: dodaj u / ukloni iz quick launch-a
    property var contextApp: null
    function openContext(appInfo, x, y) {
        contextApp = appInfo
        context.x = Math.min(x, width - context.width - 8)
        context.y = Math.min(y, height - context.height - 8)
    }

    component MText: Text {
        color: menu.mt.popup_fg
        font.family: menu.mt.font_family
        font.pixelSize: menu.mt.font_size
        font.weight: menu.mt.font_weight
        elide: Text.ElideRight
        textFormat: Text.PlainText
    }

    // ─── zaglavlje: korisnik i dugmad za gašenje ───
    Item {
        id: header
        readonly property var user: app.userInfo()
        x: menu.pad
        width: parent.width - 2 * menu.pad
        height: 48
        y: menu.headerOnTop ? menu.pad : parent.height - height - menu.pad

        Row {
            visible: menu.opt("show_user", true)
            anchors.verticalCenter: parent.verticalCenter
            spacing: 10
            Item {
                width: 36; height: 36
                Rectangle {
                    anchors.fill: parent
                    radius: width / 2
                    color: menu.mt.accent
                    MText {
                        anchors.centerIn: parent
                        text: header.user.name.charAt(0).toUpperCase()
                        color: menu.mt.accent_fg
                        font.pixelSize: 17
                        font.weight: Font.Bold
                    }
                }
                Image {
                    id: face
                    anchors.fill: parent
                    visible: status === Image.Ready
                    source: header.user.face !== "" ? "file://" + header.user.face : ""
                    sourceSize: Qt.size(96, 96)
                    fillMode: Image.PreserveAspectCrop
                }
                Rectangle {     // prsten u boji pozadine pretvara kvadratnu sliku u krug
                    visible: face.visible
                    anchors.centerIn: parent
                    width: 54; height: 54; radius: 27
                    color: "transparent"
                    border.color: menu.mt.popup_bg
                    border.width: 9
                }
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                MText {
                    text: menu.confirming !== "" ? qsTr("Click again to confirm") : header.user.name
                    color: menu.confirming !== "" ? menu.mt.error : menu.mt.popup_fg
                    font.weight: Font.DemiBold
                }
                MText {
                    text: header.user.login + "@" + header.user.host
                    color: menu.mt.fg_dim
                    font.pixelSize: menu.mt.font_size - 2
                }
            }
        }
        Row {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2
            Rectangle {     // podešavanja panela
                width: 38; height: 38
                radius: menu.mt.item_radius
                color: gearArea.containsMouse ? menu.mt.hover : "transparent"
                Icon { anchors.centerIn: parent; name: "preferences-system|configure|applications-system"; size: 22 }
                MouseArea { id: gearArea; anchors.fill: parent; hoverEnabled: true
                            onClicked: { if (menu.popup) menu.popup.close(); app.openSettings("panel") } }
            }
            Repeater {
                model: menu.opt("power", ["lock", "logout", "reboot", "poweroff"])
                Rectangle {
                    id: powerButton
                    required property string modelData
                    readonly property var info: ({
                        lock: ["system-lock-screen", qsTr("Lock")], logout: ["system-log-out", qsTr("Log out")],
                        suspend: ["system-suspend", qsTr("Suspend")], reboot: ["system-reboot", qsTr("Reboot")],
                        poweroff: ["system-shutdown", qsTr("Power off")] })[modelData] || ["application-exit", modelData]
                    readonly property bool armed: menu.confirming === modelData
                    width: 38; height: 38
                    radius: menu.mt.item_radius
                    color: armed ? Qt.rgba(1, 0.36, 0.36, 0.28) : powerArea.containsMouse ? menu.mt.hover : "transparent"
                    Icon { anchors.centerIn: parent; name: powerButton.info[0]; size: 22 }
                    MouseArea {
                        id: powerArea
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: menu.power(powerButton.modelData)
                    }
                    Rectangle {     // natpis iznad/ispod dugmeta dok je miš na njemu
                        visible: powerArea.containsMouse
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: menu.headerOnTop ? parent.height + 4 : -height - 4
                        z: 10
                        width: tipText.implicitWidth + 14; height: tipText.implicitHeight + 8
                        radius: 6
                        color: menu.mt.popup_bg
                        border.color: menu.mt.popup_border
                        MText { id: tipText; anchors.centerIn: parent; text: powerButton.info[1]; font.pixelSize: menu.mt.font_size - 1 }
                    }
                }
            }
        }
    }
    Rectangle {     // linija između zaglavlja i ostatka
        x: menu.pad
        width: parent.width - 2 * menu.pad
        height: 1
        color: menu.mt.popup_border
        y: menu.headerOnTop ? header.y + header.height + 6 : header.y - 7
    }

    // ─── telo: pretraga, kategorije, programi ───
    Item {
        id: body
        x: menu.pad
        width: parent.width - 2 * menu.pad
        y: menu.headerOnTop ? header.y + header.height + 14 : menu.pad
        height: parent.height - header.height - 2 * menu.pad - 14

        Rectangle {
            id: search
            width: parent.width
            height: 38
            radius: Math.min(menu.mt.item_radius, 19)
            color: menu.mt.input_bg
            border.color: menu.query !== "" ? menu.mt.accent : menu.mt.input_border
            border.width: 1

            Item {      // lupa
                id: glass
                x: 12
                anchors.verticalCenter: parent.verticalCenter
                width: 16; height: 16
                Rectangle {
                    width: 11; height: 11; radius: 5.5
                    color: "transparent"
                    border.color: menu.mt.fg_dim
                    border.width: 1.6
                }
                Rectangle {
                    x: 9; y: 10
                    width: 6.5; height: 1.6
                    color: menu.mt.fg_dim
                    rotation: 45
                    transformOrigin: Item.Left
                }
            }
            MText {
                id: queryText
                x: 38
                width: Math.min(implicitWidth, parent.width - 52)
                anchors.verticalCenter: parent.verticalCenter
                text: menu.query
                elide: Text.ElideLeft
            }
            MText {
                x: 38
                anchors.verticalCenter: parent.verticalCenter
                visible: menu.query === ""
                text: qsTr("Search applications…")
                color: menu.mt.fg_dim
            }
            Rectangle {     // kursor
                x: queryText.x + queryText.width + 1
                anchors.verticalCenter: parent.verticalCenter
                width: 1.5; height: 18
                color: menu.mt.accent
                SequentialAnimation on opacity {
                    loops: Animation.Infinite
                    NumberAnimation { to: 0; duration: 0 }
                    PauseAnimation { duration: 500 }
                    NumberAnimation { to: 1; duration: 0 }
                    PauseAnimation { duration: 500 }
                }
            }
        }

        // kategorije: kolona levo (classic) ili red "čipova" (grid); u "list" ih nema
        Flickable {
            id: catArea
            readonly property bool column: menu.layoutMode === "classic"
            visible: menu.layoutMode !== "list"
            y: search.height + 10
            width: column ? 168 : parent.width
            height: column ? parent.height - y : 32
            contentWidth: column ? width : catRow.width
            contentHeight: column ? catRow.height : height
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: column ? Flickable.VerticalFlick : Flickable.HorizontalFlick

            Grid {
                id: catRow
                flow: catArea.column ? Grid.TopToBottom : Grid.LeftToRight
                rows: catArea.column ? -1 : 1
                columns: catArea.column ? 1 : -1
                spacing: catArea.column ? 2 : 6
                Repeater {
                    model: menu.categories
                    Rectangle {
                        id: cat
                        required property var modelData
                        readonly property bool current: menu.query === "" && menu.category === modelData.id
                        width: catArea.column ? catArea.width : catLabel.implicitWidth + 24
                        height: catArea.column ? 34 : 30
                        radius: catArea.column ? menu.mt.item_radius : 15
                        color: current ? menu.mt.selected : catMouse.containsMouse ? menu.mt.hover
                             : catArea.column ? "transparent" : menu.mt.input_bg
                        Icon {
                            visible: catArea.column
                            x: 8
                            anchors.verticalCenter: parent.verticalCenter
                            name: cat.modelData.icon
                            size: 20
                        }
                        MText {
                            id: catLabel
                            x: catArea.column ? 36 : 12
                            width: catArea.column ? parent.width - 44 : implicitWidth
                            anchors.verticalCenter: parent.verticalCenter
                            text: cat.modelData.name
                            color: cat.current ? menu.mt.selected_fg : menu.mt.fg_dim
                        }
                        MouseArea {
                            id: catMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: { menu.query = ""; menu.category = cat.modelData.id }
                        }
                    }
                }
            }
        }

        GridView {
            id: view
            readonly property bool column: menu.layoutMode === "classic"
            x: column ? catArea.width + 10 : 0
            y: search.height + 10 + (menu.grid ? catArea.height + 10 : 0)
            width: parent.width - x
            height: parent.height - y
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            cellWidth: menu.grid ? Math.floor(width / Math.max(1, Math.floor(width / 104))) : width
            cellHeight: menu.grid ? 100 : (menu.opt("show_descriptions", true) ? 50 : 40)
            model: menu.results
            currentIndex: menu.selected
            highlightFollowsCurrentItem: false

            delegate: Item {
                id: row
                required property var modelData
                required property int index
                readonly property bool current: index === menu.selected
                width: view.cellWidth
                height: view.cellHeight

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: menu.grid ? 3 : 1
                    radius: menu.mt.item_radius
                    color: row.current ? menu.mt.selected : rowMouse.containsMouse ? menu.mt.hover : "transparent"
                }
                // red (classic, list)
                Icon {
                    visible: !menu.grid
                    x: 10
                    anchors.verticalCenter: parent.verticalCenter
                    name: row.modelData.icon
                    size: menu.mt.menu_icon_size
                    asynchronous: true
                }
                Column {
                    visible: !menu.grid
                    x: 10 + menu.mt.menu_icon_size + 12
                    width: parent.width - x - 10
                    anchors.verticalCenter: parent.verticalCenter
                    MText {
                        width: parent.width
                        text: row.modelData.name
                        color: row.current ? menu.mt.selected_fg : menu.mt.popup_fg
                    }
                    MText {
                        width: parent.width
                        visible: menu.opt("show_descriptions", true) && text !== ""
                        text: row.modelData.comment
                        color: menu.mt.fg_dim
                        font.pixelSize: menu.mt.font_size - 2
                    }
                }
                // pločica (grid)
                Icon {
                    visible: menu.grid
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 12
                    name: row.modelData.icon
                    size: 44
                    asynchronous: true
                }
                MText {
                    visible: menu.grid
                    x: 6
                    y: 62
                    width: parent.width - 12
                    horizontalAlignment: Text.AlignHCenter
                    text: row.modelData.name
                    color: row.current ? menu.mt.selected_fg : menu.mt.popup_fg
                    font.pixelSize: menu.mt.font_size - 1
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                }
                MouseArea {
                    id: rowMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onClicked: function(mouse) {
                        if (mouse.button === Qt.RightButton) {
                            var p = mapToItem(menu, mouse.x, mouse.y)
                            menu.openContext(row.modelData, p.x, p.y)
                        } else menu.launch(row.index)
                    }
                }
            }

            MText {
                anchors.centerIn: parent
                visible: menu.results.length === 0
                text: menu.query !== "" ? qsTr("No applications for “%1”").arg(menu.query) : qsTr("No applications")
                color: menu.mt.fg_dim
            }
        }
    }
    MouseArea {     // klik sa strane zatvara mali meni
        anchors.fill: parent
        visible: menu.contextApp !== null
        acceptedButtons: Qt.AllButtons
        onPressed: menu.contextApp = null
    }
    Rectangle {
        id: context
        visible: menu.contextApp !== null
        readonly property bool pinned: menu.contextApp !== null && app.launcherHas(menu.contextApp.id)
        width: contextLabel.implicitWidth + 28
        height: 38
        radius: menu.mt.item_radius
        color: menu.mt.popup_bg
        border.color: menu.mt.accent
        Rectangle { anchors.fill: parent; anchors.margins: 3; radius: Math.max(0, menu.mt.item_radius - 2)
                    color: contextMouse.containsMouse ? menu.mt.hover : "transparent" }
        MText { id: contextLabel; anchors.centerIn: parent
                text: context.pinned ? qsTr("Remove from quick launch") : qsTr("Add to quick launch") }
        MouseArea {
            id: contextMouse
            anchors.fill: parent
            hoverEnabled: true
            onClicked: {
                var id = menu.contextApp.id
                menu.contextApp = null
                if (app.launcherHas(id)) app.launcherRemoveId(id); else app.launcherAdd(id)
            }
        }
    }
}
