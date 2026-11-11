// Ikonica iz teme ikonica: Icon { name: "firefox"; size: 22 }
// Više imena odvojenih sa | su rezerve: "firefox|web-browser".
// Sa `color` se simbolička ikonica oboji:  Icon { name: "audio-volume-high-symbolic"; color: theme.fg }
import QtQuick 2.15
import QtQuick.Window 2.15

Image {
    property string name: ""
    property int size: 22
    property string color: ""
    width: size
    height: size
    source: name !== "" ? app.iconUrl(name, color) : ""
    sourceSize: Qt.size(Math.round(size * Screen.devicePixelRatio), Math.round(size * Screen.devicePixelRatio))
    fillMode: Image.PreserveAspectFit
    smooth: true
}
