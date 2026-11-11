// Prazan prostor.  [plugins.spacer] size = 12
import QtQuick 2.15
import WavePanel 1.0

PluginBase {
    id: root
    Item {
        width: root.vertical ? 1 : Number(root.opt("size", 12))
        height: root.vertical ? Number(root.opt("size", 12)) : 1
    }
}
