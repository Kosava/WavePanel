// Vremenska prognoza (Open-Meteo, bez naloga i ključa). Klik otvara detalje i promenu mesta.
//
// [plugins.weather]
// city = "Beograd"            # mesto; može i tačno: latitude = 44.82, longitude = 20.46
// units = "celsius"           # celsius | fahrenheit
// interval = 15               # minuta između osvežavanja
// days = 5
// show_temperature = true
import QtQuick 2.15
import WavePanel 1.0

PluginBase {
    id: root

    readonly property string city: String(opt("city", "Beograd"))
    readonly property bool fahrenheit: opt("units", "celsius") === "fahrenheit"
    readonly property string unit: fahrenheit ? "°F" : "°C"
    readonly property string stateKey: "weather:" + instance

    property var place: null        // {name, lat, lon}
    property var forecast: null         // odgovor servisa
    property string error: ""
    property bool loading: false
    property int serial: 0          // stari odgovori se odbacuju

    readonly property var info: forecast && forecast.current ? describe(forecast.current.weather_code, forecast.current.is_day !== 0)
                                                     : ["weather-severe-alert|dialog-question", qsTr("No data")]

    // WMO kod → [ikonica, opis]
    function describe(code, day) {
        var n = day ? "" : "-night"
        if (code === 0) return ["weather-clear" + n, qsTr("Clear")]
        if (code === 1) return ["weather-few-clouds" + n, qsTr("Mostly clear")]
        if (code === 2) return ["weather-few-clouds" + n + "|weather-clouds" + n, qsTr("Partly cloudy")]
        if (code === 3) return ["weather-overcast", qsTr("Cloudy")]
        if (code === 45 || code === 48) return ["weather-fog", qsTr("Fog")]
        if (code >= 51 && code <= 57) return ["weather-showers-scattered", qsTr("Drizzle")]
        if (code >= 61 && code <= 67) return ["weather-showers", qsTr("Rain")]
        if (code >= 71 && code <= 77) return ["weather-snow", qsTr("Snow")]
        if (code >= 80 && code <= 82) return ["weather-showers", qsTr("Showers")]
        if (code === 85 || code === 86) return ["weather-snow", qsTr("Snow showers")]
        if (code >= 95) return ["weather-storm", qsTr("Thunderstorm")]
        return ["weather-overcast", qsTr("Cloudy")]
    }
    // jednobojna varijanta ikonice (boji se u boju teksta, pa se vidi i na svetlim i na tamnim temama)
    function mono(names) {
        var parts = names.split("|"), out = []
        for (var i = 0; i < parts.length; i++) out.push(parts[i] + "-symbolic")
        return out.concat(parts).join("|")
    }
    function temp(v) { return v === undefined || v === null ? "–" : Math.round(v) + "°" }

    // Zahtevi koji su u toku. Kad se plugin uništi (promena teme pravi panel iznova), prekidaju
    // se, da odgovor koji stigne kasnije ne bi dirao objekte kojih više nema.
    property bool alive: true
    property var pendingRequests: []
    Component { id: guardComponent; Timer { interval: 12000; running: true } }
    Component.onDestruction: {
        alive = false
        var list = pendingRequests
        pendingRequests = []
        for (var i = 0; i < list.length; i++) {
            try { list[i].abort() } catch (e) {}
        }
    }

    // GET sa rokom; fajl umesto adrese služi za testove (WAVEPANEL_WEATHER_FIXTURE)
    function fetch(url, done) {
        var xhr = new XMLHttpRequest()
        var finished = false
        var guard = guardComponent.createObject(root)
        pendingRequests.push(xhr)
        function end(result, message) {
            if (finished) return
            finished = true
            try {
                if (!root || !root.alive) return
                var i = root.pendingRequests.indexOf(xhr)
                if (i >= 0) root.pendingRequests.splice(i, 1)
                if (guard) guard.destroy()
                done(result, message)
            } catch (e) {
                console.warn(qsTr("Weather: %1").arg(e))
            }
        }
        guard.triggered.connect(function() { xhr.abort(); end(null, qsTr("The service is not responding")) })
        xhr.onreadystatechange = function() {
            if (xhr.readyState !== XMLHttpRequest.DONE) return
            if (xhr.status === 200 || (xhr.status === 0 && xhr.responseText !== "")) {
                try { end(JSON.parse(xhr.responseText), "") }
                catch (e) { end(null, qsTr("Unexpected response from the service")) }
            } else {
                end(null, xhr.status === 0 ? qsTr("No internet connection") : qsTr("Service error (%1)").arg(xhr.status))
            }
        }
        xhr.open("GET", url)
        xhr.send()
    }

    function geocode(name, done) {
        var fixture = app.env("WAVEPANEL_GEOCODE_FIXTURE")
        var url = fixture !== "" ? (fixture.indexOf("http") === 0 ? fixture : "file://" + fixture)
                : "https://geocoding-api.open-meteo.com/v1/search?count=8&format=json&language=" + app.language + "&name="
                  + encodeURIComponent(name)
        fetch(url, function(result, message) {
            var list = []
            if (result && result.results) {
                for (var i = 0; i < result.results.length; i++) {
                    var r = result.results[i]
                    var where = []
                    if (r.admin1) where.push(app.latin(r.admin1))
                    if (r.country) where.push(app.latin(r.country))
                    list.push({ name: app.latin(r.name), where: where.join(", "), lat: r.latitude, lon: r.longitude })
                }
            }
            done(list, message)
        })
    }

    // mesto: ručno izabrano u popupu → koordinate iz configa → pretraga po imenu (pamti se)
    function resolvePlace(done) {
        var chosen = app.stateGet(stateKey, null)
        if (chosen && chosen.forCity === city && chosen.lat !== undefined) { done(chosen); return }
        var lat = opt("latitude", null), lon = opt("longitude", null)
        if (typeof lat === "number" && typeof lon === "number") { done({ name: city, lat: lat, lon: lon }); return }
        var cache = app.stateGet("geocode", {})
        if (cache[city]) { done(cache[city]); return }
        geocode(city, function(list, message) {
            if (list.length === 0) { done(null, message || qsTr("Place “%1” was not found").arg(city)); return }
            var found = { name: list[0].name, lat: list[0].lat, lon: list[0].lon }
            cache[city] = found
            app.stateSet("geocode", cache)
            done(found)
        })
    }

    function refresh() {
        var mine = ++serial
        loading = true
        resolvePlace(function(found, message) {
            if (mine !== serial) return
            if (!found) { loading = false; error = message; retry.restart(); return }
            place = found
            var fixture = app.env("WAVEPANEL_WEATHER_FIXTURE")
            var url = fixture !== "" ? (fixture.indexOf("http") === 0 ? fixture : "file://" + fixture)
                : "https://api.open-meteo.com/v1/forecast?latitude=" + found.lat + "&longitude=" + found.lon
                  + "&current=temperature_2m,relative_humidity_2m,apparent_temperature,is_day,weather_code,wind_speed_10m"
                  + "&hourly=temperature_2m,weather_code,precipitation_probability,is_day"
                  + "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max"
                  + "&timezone=auto&forecast_days=" + Math.max(1, Math.min(10, Number(opt("days", 5)) || 5))
                  + (fahrenheit ? "&temperature_unit=fahrenheit" : "")
            fetch(url, function(result, msg) {
                if (mine !== serial) return
                loading = false
                if (result && result.current) { forecast = result; error = "" }
                else { error = msg || qsTr("No data"); retry.restart() }
            })
        })
    }
    function choosePlace(p) {
        app.stateSet(stateKey, { name: p.name, lat: p.lat, lon: p.lon, forCity: city })
        refresh()
    }

    Component.onCompleted: refresh()
    onCityChanged: refresh()
    Timer {
        interval: Math.max(5, Number(root.opt("interval", 15)) || 15) * 60000
        running: true
        repeat: true
        onTriggered: root.refresh()
    }
    Timer { id: retry; interval: 120000; onTriggered: root.refresh() }   // posle greške probaj ranije

    PanelButton {
        id: button
        panel: root.panel
        tooltip: root.forecast ? (root.place ? root.place.name + ": " : "") + root.info[1] + ", "
                             + root.temp(root.forecast.current.temperature_2m).replace("°", root.unit)
               : root.error !== "" ? qsTr("Weather: %1").arg(root.error) : qsTr("Loading the forecast…")
        active: root.panel.popupOwner === button
        onClicked: root.panel.togglePopup(popup, button, { plugin: root })
        onMiddleClicked: root.refresh()

        Row {
            spacing: 6
            Icon {
                name: root.mono(root.info[0])
                color: root.fg
                size: root.panel.iconSize
                opacity: root.forecast ? 1 : 0.5
                anchors.verticalCenter: parent.verticalCenter
            }
            PanelText {
                visible: root.opt("show_temperature", true) && !root.vertical && root.forecast !== null
                text: root.forecast ? root.temp(root.forecast.current.temperature_2m) : ""
                color: root.fg
                font.weight: root.bold ? Font.Bold : theme.font_weight
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
    Component { id: popup; WeatherPopup {} }
}
