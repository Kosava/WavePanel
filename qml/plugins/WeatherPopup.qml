import QtQuick 2.15
import WavePanel 1.0

PopupFrame {
    id: frame

    property var plugin: null
    readonly property var forecast: plugin ? plugin.forecast : null
    property bool searching: false      // strana za promenu mesta
    property string query: ""
    property var results: []
    property string message: ""
    padding: 16

    // Kucanje na strani za promenu mesta; inače Escape zatvara popup.
    function handleKey(key, text, modifiers) {
        if (!searching) return false
        if (key === Qt.Key_Escape) { searching = false; return true }
        if (key === Qt.Key_Return || key === Qt.Key_Enter) {
            if (results.length > 0) pick(results[0])
            return true
        }
        if (key === Qt.Key_Backspace) { query = query.slice(0, -1); return true }
        if (!(modifiers & (Qt.ControlModifier | Qt.AltModifier)) && text.length === 1 && text.charCodeAt(0) >= 32) {
            query += text
            return true
        }
        return false
    }
    function pick(p) {
        plugin.choosePlace(p)
        searching = false
    }
    onQueryChanged: { message = ""; if (query.trim().length >= 2) delay.restart(); else results = [] }
    Timer {
        id: delay
        interval: 450
        onTriggered: {
            var asked = frame.query
            frame.message = qsTr("Searching…")
            frame.plugin.geocode(asked.trim(), function(list, err) {
                if (asked !== frame.query) return
                frame.results = list
                frame.message = list.length > 0 ? "" : (err || qsTr("No such place"))
            })
        }
    }

    // sati od sada nadalje
    readonly property var hours: {
        var out = []
        if (!forecast || !forecast.hourly) return out
        var now = forecast.current.time, t = forecast.hourly.time, start = 0
        for (var i = 0; i < t.length; i++) if (t[i] >= now) { start = i; break }
        for (var k = start; k < Math.min(t.length, start + 8); k++)
            out.push({ time: t[k].slice(11, 16), temp: forecast.hourly.temperature_2m[k],
                       code: forecast.hourly.weather_code[k],
                       day: forecast.hourly.is_day ? forecast.hourly.is_day[k] !== 0 : true,
                       rain: forecast.hourly.precipitation_probability ? forecast.hourly.precipitation_probability[k] : 0 })
        return out
    }
    readonly property var days: {
        var out = []
        if (!forecast || !forecast.daily) return out
        var d = forecast.daily
        for (var i = 0; i < d.time.length; i++) {
            var date = new Date(d.time[i] + "T12:00:00")
            var name = i === 0 ? qsTr("Today") : Qt.locale().dayName(date.getDay(), Locale.LongFormat)
            out.push({ name: name.charAt(0).toUpperCase() + name.slice(1), code: d.weather_code[i],
                       max: d.temperature_2m_max[i], min: d.temperature_2m_min[i],
                       rain: d.precipitation_probability_max ? d.precipitation_probability_max[i] : 0 })
        }
        return out
    }

    Column {
        width: 340
        spacing: 14

        // ─── zaglavlje: mesto i promena ───
        Item {
            width: parent.width
            height: 30
            PanelText {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - change.width - 8
                elide: Text.ElideRight
                text: frame.searching ? qsTr("Choose a place") : (frame.plugin.place ? frame.plugin.place.name : frame.plugin.city)
                color: theme.popup_fg
                font.pixelSize: theme.font_size + 3
                font.weight: Font.DemiBold
            }
            PopupButton {
                id: change
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: frame.searching ? qsTr("Back") : qsTr("Change place")
                onClicked: { frame.searching = !frame.searching; frame.query = ""; frame.results = [] }
            }
        }

        // ─── strana: promena mesta ───
        Column {
            visible: frame.searching
            width: parent.width
            spacing: 8
            Rectangle {
                width: parent.width
                height: 36
                radius: Math.min(theme.item_radius, 18)
                color: theme.input_bg
                border.color: frame.query !== "" ? theme.accent : theme.input_border
                PanelText {
                    id: typed
                    x: 12
                    anchors.verticalCenter: parent.verticalCenter
                    text: frame.query
                    color: theme.popup_fg
                }
                PanelText {
                    x: 12
                    anchors.verticalCenter: parent.verticalCenter
                    visible: frame.query === ""
                    text: qsTr("Type a place name…")
                    color: theme.fg_dim
                }
                Rectangle {
                    x: typed.x + typed.width + 1
                    anchors.verticalCenter: parent.verticalCenter
                    width: 1.5; height: 17
                    color: theme.accent
                }
            }
            PanelText { visible: text !== ""; text: frame.message; color: theme.fg_dim }
            Repeater {
                model: frame.results
                Rectangle {
                    required property var modelData
                    required property int index
                    width: parent.width
                    height: 42
                    radius: theme.item_radius
                    color: placeArea.containsMouse || index === 0 ? theme.hover : "transparent"
                    Column {
                        x: 10
                        anchors.verticalCenter: parent.verticalCenter
                        PanelText { text: modelData.name; color: theme.popup_fg }
                        PanelText { text: modelData.where; color: theme.fg_dim; font.pixelSize: theme.font_size - 2 }
                    }
                    MouseArea { id: placeArea; anchors.fill: parent; hoverEnabled: true; onClicked: frame.pick(modelData) }
                }
            }
        }

        // ─── strana: prognoza ───
        PanelText {
            visible: !frame.searching && frame.forecast === null
            width: parent.width
            wrapMode: Text.Wrap
            text: frame.plugin.error !== "" ? frame.plugin.error : qsTr("Loading the forecast…")
            color: theme.fg_dim
        }
        Row {
            visible: !frame.searching && frame.forecast !== null
            spacing: 14
            Icon { name: frame.plugin.info[0]; size: 64 }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                PanelText {
                    text: frame.forecast ? frame.plugin.temp(frame.forecast.current.temperature_2m).replace("°", frame.plugin.unit) : ""
                    color: theme.popup_fg
                    font.pixelSize: 30
                    font.weight: Font.DemiBold
                }
                PanelText { text: frame.plugin.info[1]; color: theme.accent; font.weight: Font.DemiBold }
            }
        }
        Row {
            visible: !frame.searching && frame.forecast !== null
            spacing: 18
            Repeater {
                model: !frame.forecast ? [] : [
                    [qsTr("Feels like"), frame.plugin.temp(frame.forecast.current.apparent_temperature)],
                    [qsTr("Humidity"), Math.round(frame.forecast.current.relative_humidity_2m) + "%"],
                    [qsTr("Wind"), Math.round(frame.forecast.current.wind_speed_10m) + " km/h"]]
                Column {
                    required property var modelData
                    PanelText { text: modelData[0]; color: theme.fg_dim; font.pixelSize: theme.font_size - 2 }
                    PanelText { text: modelData[1]; color: theme.popup_fg }
                }
            }
        }
        Rectangle {
            visible: !frame.searching && frame.hours.length > 0
            width: parent.width
            height: 86
            radius: theme.item_radius
            color: theme.input_bg
            Row {
                anchors.fill: parent
                anchors.margins: 6
                Repeater {
                    model: frame.hours
                    Column {
                        required property var modelData
                        width: (parent.width) / Math.max(1, frame.hours.length)
                        spacing: 3
                        PanelText { anchors.horizontalCenter: parent.horizontalCenter; text: modelData.time; color: theme.fg_dim; font.pixelSize: theme.font_size - 2 }
                        Icon { anchors.horizontalCenter: parent.horizontalCenter; name: frame.plugin.mono(frame.plugin.describe(modelData.code, modelData.day)[0]); color: theme.popup_fg; size: 26 }
                        PanelText { anchors.horizontalCenter: parent.horizontalCenter; text: frame.plugin.temp(modelData.temp); color: theme.popup_fg }
                    }
                }
            }
        }
        Column {
            visible: !frame.searching && frame.days.length > 0
            width: parent.width
            Repeater {
                model: frame.days
                Item {
                    required property var modelData
                    required property int index
                    width: parent.width
                    height: 34
                    Rectangle { visible: index > 0; width: parent.width; height: 1; color: theme.popup_border }
                    PanelText { anchors.verticalCenter: parent.verticalCenter; text: modelData.name; color: theme.popup_fg }
                    Icon { x: 150; anchors.verticalCenter: parent.verticalCenter; name: frame.plugin.mono(frame.plugin.describe(modelData.code, true)[0]); color: theme.popup_fg; size: 24 }
                    PanelText {
                        x: 186
                        anchors.verticalCenter: parent.verticalCenter
                        visible: modelData.rain >= 20
                        text: modelData.rain + "%"
                        color: theme.accent
                        font.pixelSize: theme.font_size - 1
                    }
                    PanelText {
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        text: frame.plugin.temp(modelData.max) + "  " + frame.plugin.temp(modelData.min)
                        color: theme.popup_fg
                    }
                }
            }
        }
        PanelText {
            visible: !frame.searching && frame.forecast !== null && frame.plugin.error !== ""
            text: qsTr("The last refresh failed: %1").arg(frame.plugin.error)
            width: parent.width
            wrapMode: Text.Wrap
            color: theme.error
            font.pixelSize: theme.font_size - 2
        }
    }
}
