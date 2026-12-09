import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Item {
    id: page
    readonly property var layoutData: backend.config.layout || ({})
    readonly property var sections: [ { id: "start", title: qsTr("Start (left / top)") }, { id: "center", title: qsTr("Center") },
                                      { id: "end", title: qsTr("End (right / bottom)") } ]
    readonly property var available: { backend.language; return backend.availablePlugins() }

    function items(section) { return (layoutData[section] || []).slice() }
    function write(section, list) { backend.setOption(["layout"], section, list) }
    function used(name) {
        for (var s = 0; s < sections.length; s++) {
            var list = items(sections[s].id)
            for (var i = 0; i < list.length; i++) if (list[i] === name) return true
        }
        return false
    }
    function title(instance) {
        var base = instance.split("#")[0]
        for (var i = 0; i < available.length; i++)
            if (available[i].name === base) return available[i].title + (instance.indexOf("#") > 0 ? "  #" + instance.split("#")[1] : "")
        return instance
    }
    function move(section, index, delta) {
        var list = items(section), target = index + delta
        if (target < 0 || target >= list.length) return
        var it = list.splice(index, 1)[0]
        list.splice(target, 0, it)
        write(section, list)
    }
    function shift(section, index, delta) {     // u susednu sekciju
        var s = 0
        for (var i = 0; i < sections.length; i++) if (sections[i].id === section) s = i
        var to = s + delta
        if (to < 0 || to >= sections.length) return
        var from = items(section), dest = items(sections[to].id)
        var it = from.splice(index, 1)[0]
        if (delta > 0) dest.unshift(it); else dest.push(it)
        write(section, from)
        write(sections[to].id, dest)
    }
    function remove(section, index) { var list = items(section); list.splice(index, 1); write(section, list) }
    function add(name, suffix, section) {
        var instance = suffix !== "" ? name + "#" + suffix : name
        if (used(instance)) {       // druga kopija istog plugina dobija svoj broj
            var n = 2
            while (used(name + "#" + n)) n++
            instance = name + "#" + n
        }
        var list = items(section)
        list.push(instance)
        write(section, list)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 14
        Label { text: qsTr("Layout"); font.pixelSize: 22; font.weight: Font.DemiBold }
        Label { Layout.fillWidth: true; wrapMode: Text.Wrap; color: "#8b93a7"
                text: qsTr("The panel has three sections. The up/down arrows change the order, left/right move a plugin to the neighboring section.") }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14
            Repeater {
                model: page.sections
                Rectangle {
                    id: column
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 100
                    radius: 12
                    color: "#181c26"
                    border.color: "#232a38"
                    Label { id: head; x: 14; y: 12; text: column.modelData.title; font.weight: Font.DemiBold; color: "#aeb6c8" }
                    ListView {
                        anchors.fill: parent
                        anchors.topMargin: 40
                        anchors.margins: 8
                        clip: true
                        spacing: 4
                        model: page.items(column.modelData.id)
                        delegate: Rectangle {
                            required property string modelData
                            required property int index
                            width: ListView.view.width
                            height: 38
                            radius: 8
                            color: "#222938"
                            Label { x: 10; anchors.verticalCenter: parent.verticalCenter; width: parent.width - 150; elide: Text.ElideRight
                                    text: page.title(modelData) }
                            Row {
                                anchors.right: parent.right
                                anchors.rightMargin: 4
                                anchors.verticalCenter: parent.verticalCenter
                                Repeater {
                                    model: [ { t: "◀", tip: qsTr("To the previous section") }, { t: "▲", tip: qsTr("Earlier") }, { t: "▼", tip: qsTr("Later") },
                                             { t: "▶", tip: qsTr("To the next section") }, { t: "✕", tip: qsTr("Remove") } ]
                                    ToolButton {
                                        required property var modelData
                                        required property int index
                                        width: 27; height: 30
                                        text: modelData.t
                                        font.pixelSize: 11
                                        ToolTip.visible: hovered
                                        ToolTip.delay: 500
                                        ToolTip.text: modelData.tip
                                        onClicked: {
                                            var sec = column.modelData.id, row = parent.parent.index
                                            if (index === 0) page.shift(sec, row, -1)
                                            else if (index === 1) page.move(sec, row, -1)
                                            else if (index === 2) page.move(sec, row, 1)
                                            else if (index === 3) page.shift(sec, row, 1)
                                            else page.remove(sec, row)
                                        }
                                    }
                                }
                            }
                        }
                        Label { anchors.centerIn: parent; visible: parent.count === 0; text: qsTr("empty"); color: "#5d667a" }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 64
            radius: 12
            color: "#181c26"
            border.color: "#232a38"
            RowLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 10
                Label { text: qsTr("Add plugin:") }
                Choice {
                    id: pick
                    Layout.preferredWidth: 220
                    options: { var o = []; for (var i = 0; i < page.available.length; i++) o.push({ v: page.available[i].name, t: page.available[i].title }); return o }
                    value: "executor"
                    onPicked: function(v) { value = v }
                    readonly property var info: { for (var i = 0; i < page.available.length; i++) if (page.available[i].name === value) return page.available[i]; return ({}) }
                }
                TextField { id: suffix; Layout.preferredWidth: 130; visible: pick.info.multi === true; placeholderText: qsTr("name, e.g. ram")
                            validator: RegularExpressionValidator { regularExpression: /[A-Za-z0-9_-]*/ } }
                Label { text: qsTr("to") }
                Choice { id: where; Layout.preferredWidth: 150; options: [{v: "start", t: qsTr("the start")}, {v: "center", t: qsTr("the center")}, {v: "end", t: qsTr("the end")}]
                         value: "end"; onPicked: function(v) { value = v } }
                Button {
                    text: qsTr("Add")
                    enabled: pick.info.multi === true || !page.used(pick.value)
                    onClicked: { page.add(pick.value, pick.info.multi ? suffix.text : "", where.value); suffix.text = "" }
                }
                Label { Layout.fillWidth: true; elide: Text.ElideRight; color: "#8b93a7"; font.pixelSize: 11
                        text: !(pick.info.multi === true) && page.used(pick.value) ? qsTr("already on the panel") : (pick.info.description || "") }
            }
        }
    }
}
