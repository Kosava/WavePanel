import QtQuick 2.15
import WavePanel 1.0

PopupFrame {
    id: frame

    property date today: new Date()
    property int month: today.getMonth()
    property int year: today.getFullYear()
    readonly property int firstDay: app.firstDayOfWeek % 7      // 0 = nedelja; navika sistema, ne jezika
    readonly property int offset: (new Date(year, month, 1).getDay() - firstDay + 7) % 7

    function step(delta) {
        var m = month + delta
        year += Math.floor(m / 12)
        month = ((m % 12) + 12) % 12
    }

    Column {
        spacing: 10

        Item {
            width: 252
            height: 30
            PanelText {
                anchors.verticalCenter: parent.verticalCenter
                text: {
                    var name = Qt.locale().standaloneMonthName(frame.month)
                    return name.charAt(0).toUpperCase() + name.slice(1) + " " + frame.year
                }
                color: theme.popup_fg
                font.pixelSize: theme.font_size + 2
                font.weight: Font.DemiBold
            }
            Row {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2
                Repeater {
                    model: [{ t: "‹", d: -1 }, { t: "•", d: 0 }, { t: "›", d: 1 }]
                    Rectangle {
                        required property var modelData
                        width: 28; height: 28; radius: theme.item_radius
                        color: nav.containsMouse ? theme.hover : "transparent"
                        PanelText {
                            anchors.centerIn: parent
                            text: parent.modelData.t
                            color: theme.popup_fg
                            font.pixelSize: theme.font_size + 4
                        }
                        MouseArea {
                            id: nav
                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: {
                                if (parent.modelData.d === 0) {
                                    frame.month = frame.today.getMonth()
                                    frame.year = frame.today.getFullYear()
                                } else frame.step(parent.modelData.d)
                            }
                        }
                    }
                }
            }
        }
        // nazivi dana, od prvog dana nedelje po jeziku sistema
        Row {
            Repeater {
                model: 7
                PanelText {
                    required property int index
                    width: 36
                    text: Qt.locale().dayName((frame.firstDay + index) % 7, Locale.ShortFormat)
                    color: theme.fg_dim
                    font.pixelSize: theme.font_size - 1
                    horizontalAlignment: Text.AlignHCenter
                }
            }
        }
        Grid {
            columns: 7
            Repeater {
                model: 42
                Item {
                    required property int index
                    readonly property date day: new Date(frame.year, frame.month, 1 - frame.offset + index)
                    readonly property bool isToday: day.getDate() === frame.today.getDate()
                        && day.getMonth() === frame.today.getMonth() && day.getFullYear() === frame.today.getFullYear()
                    width: 36; height: 32
                    Rectangle {
                        anchors.centerIn: parent
                        width: 28; height: 28; radius: Math.min(theme.item_radius, 14)
                        color: parent.isToday ? theme.accent : "transparent"
                    }
                    PanelText {
                        anchors.centerIn: parent
                        text: parent.day.getDate()
                        color: parent.isToday ? theme.accent_fg : theme.popup_fg
                        opacity: parent.day.getMonth() === frame.month ? 1 : 0.35
                        font.weight: parent.isToday ? Font.Bold : theme.font_weight
                    }
                }
            }
        }
    }
    WheelHandler { onWheel: function(event) { frame.step(event.angleDelta.y > 0 ? -1 : 1) } }
}
