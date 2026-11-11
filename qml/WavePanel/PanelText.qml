// Tekst u fontu i boji teme.
import QtQuick 2.15

Text {
    color: theme.fg
    font.family: theme.font_family
    font.pixelSize: theme.font_size
    font.weight: theme.font_weight
    verticalAlignment: Text.AlignVCenter
    textFormat: Text.PlainText
}
