// Padajuća lista: options = [{v: vrednost, t: tekst}] ili ["a", "b"]; picked(v) kad korisnik izabere.
import QtQuick 2.15
import QtQuick.Controls 2.15

ComboBox {
    id: box
    property var options: []
    property var value
    signal picked(var v)
    width: 200
    model: {
        var out = []
        for (var i = 0; i < options.length; i++)
            out.push(typeof options[i] === "object" ? options[i] : { v: options[i], t: String(options[i]) })
        return out
    }
    textRole: "t"
    function sync() {
        for (var i = 0; i < model.length; i++)
            if (model[i].v === value) { currentIndex = i; return }
        currentIndex = -1
    }
    onValueChanged: sync()
    onModelChanged: sync()
    Component.onCompleted: sync()
    onActivated: function(index) { picked(model[index].v) }
}
