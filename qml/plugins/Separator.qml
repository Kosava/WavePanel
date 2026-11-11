// Tanka linija između plugina.
import QtQuick 2.15
import WavePanel 1.0

PluginBase {
    id: root
    shown: theme.separator_width > 0     // teme bez linija (pill, blocks) ga sakriju
    Item {
        width: root.vertical ? parent.width : Math.max(1, theme.separator_width) + 6
        height: root.vertical ? Math.max(1, theme.separator_width) + 6 : parent.height
        Rectangle {
            anchors.centerIn: parent
            visible: theme.separator_width > 0
            color: theme.separator
            width: root.vertical ? parent.width * 0.5 : theme.separator_width
            height: root.vertical ? theme.separator_width : parent.height * 0.45
        }
    }
}
