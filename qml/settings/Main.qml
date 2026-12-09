// Podešavanja WavePanela i editor tema. Sve izmene idu pravo u config.toml / theme.toml,
// a pokrenuti panel ih primeni čim se fajl snimi.
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

ApplicationWindow {
    id: win
    visible: true
    width: 1040
    height: 720
    minimumWidth: 860
    minimumHeight: 540
    title: qsTr("WavePanel — settings")
    color: "#12151c"

    // tamna paleta za sve kontrole
    palette.window: "#12151c"
    palette.windowText: "#e4e8f1"
    palette.base: "#1b202b"
    palette.alternateBase: "#202634"
    palette.text: "#e4e8f1"
    palette.button: "#262d3b"
    palette.buttonText: "#e4e8f1"
    palette.highlight: "#5b8cff"
    palette.highlightedText: "#ffffff"
    palette.placeholderText: "#6f7890"
    palette.mid: "#343c4d"
    palette.dark: "#0c0e13"
    palette.light: "#3a4356"
    palette.midlight: "#2c3444"
    palette.toolTipBase: "#1b202b"
    palette.toolTipText: "#e4e8f1"
    font.pixelSize: 13

    readonly property color dim: "#8b93a7"
    readonly property color accent: "#5b8cff"
    readonly property color card: "#181c26"
    readonly property color line: "#262c3a"
    readonly property var pages: [
        { id: "panel", title: qsTr("Panel"), note: qsTr("Position, size, theme") },
        { id: "layout", title: qsTr("Layout"), note: qsTr("Which plugins and where") },
        { id: "plugins", title: qsTr("Plugins"), note: qsTr("Settings for each plugin") },
        { id: "themes", title: qsTr("Themes"), note: qsTr("Theme picker and editor") }
    ]
    property string page: "panel"

    function go(id) {
        for (var i = 0; i < pages.length; i++)
            if (pages[i].id === id) page = id
    }
    Component.onCompleted: if (backend.startPage !== "") go(backend.startPage)
    Connections {
        target: backend
        function onPageRequested() { win.go(backend.startPage); win.raise(); win.requestActivate() }
        function onFailed(message) { toast.text = message; toastTimer.restart() }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 210
            color: "#0e1117"
            Column {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 4
                Label { text: "WavePanel"; font.pixelSize: 19; font.weight: Font.DemiBold; leftPadding: 8; topPadding: 6 }
                Label { text: qsTr("version %1").arg(backend.version); color: win.dim; leftPadding: 8; bottomPadding: 14; font.pixelSize: 11 }
                Repeater {
                    model: win.pages
                    Rectangle {
                        required property var modelData
                        width: parent.width
                        height: 50
                        radius: 9
                        color: win.page === modelData.id ? "#222a3a" : nav.containsMouse ? "#171c27" : "transparent"
                        Rectangle {
                            visible: win.page === parent.modelData.id
                            width: 3; height: 22; radius: 2
                            anchors.verticalCenter: parent.verticalCenter
                            color: win.accent
                        }
                        Column {
                            x: 14
                            anchors.verticalCenter: parent.verticalCenter
                            Label { text: modelData.title; font.weight: Font.DemiBold }
                            Label { text: modelData.note; color: win.dim; font.pixelSize: 11 }
                        }
                        MouseArea { id: nav; anchors.fill: parent; hoverEnabled: true; onClicked: win.page = parent.modelData.id }
                    }
                }
            }
            Label {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.margins: 16
                wrapMode: Text.Wrap
                color: backend.panelRunning() ? win.dim : "#f0a35e"
                font.pixelSize: 11
                text: backend.panelRunning() ? qsTr("Changes apply right away.") : qsTr("The panel is not running — changes apply from the next start.")
            }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: { for (var i = 0; i < win.pages.length; i++) if (win.pages[i].id === win.page) return i; return 0 }
            PanelPage {}
            LayoutPage {}
            PluginsPage {}
            ThemesPage {}
        }
    }

    Rectangle {     // poruka o grešci
        id: toastBox
        visible: toastTimer.running
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 18
        width: Math.min(parent.width - 60, toast.implicitWidth + 32)
        height: toast.implicitHeight + 18
        radius: 9
        color: "#3a1f24"
        border.color: "#ff6b6b"
        Label { id: toast; anchors.centerIn: parent; width: parent.width - 32; wrapMode: Text.Wrap; color: "#ffb3b3" }
        Timer { id: toastTimer; interval: 6000 }
    }
}
