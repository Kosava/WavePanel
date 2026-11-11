// Raspored tastature: koji su rasporedi podešeni, koji je trenutno aktivan i prebacivanje.
//
// X11: XKB (radi u Openboxu i svakom drugom menadžeru prozora).
// Wayland: labwc ne javlja panelu koji je raspored aktivan niti dozvoljava da ga promeni,
// pa je tamo `available` false i plugin se sam sakrije.
#pragma once

#include <QObject>
#include <QStringList>

namespace wp {

namespace platform {
class KeyboardBackend;
}

class Keyboard : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(QStringList layouts READ layouts NOTIFY changed)     // "us", "rs"…
    Q_PROPERTY(QStringList variants READ variants NOTIFY changed)   // "", "latin"… (isti redosled)
    Q_PROPERTY(QStringList labels READ labels NOTIFY changed)       // kratke oznake: "US", "RS"
    Q_PROPERTY(QStringList names READ names NOTIFY changed)         // "rs (latin)"
    Q_PROPERTY(int current READ current WRITE setCurrent NOTIFY changed)

public:
    explicit Keyboard(QObject *parent = nullptr);

    bool available() const { return m_backend != nullptr; }
    QStringList layouts() const { return m_layouts; }
    QStringList variants() const { return m_variants; }
    QStringList labels() const;
    QStringList names() const;
    int current() const { return m_current; }
    void setCurrent(int index);

    // Sledeći (+1) ili prethodni (-1) raspored, ukrug.
    Q_INVOKABLE void step(int direction);
    // Postavlja rasporede iz podešavanja plugina, npr. ["us", "rs(latin)", "rs"]. Prazna
    // lista ne dira ništa. Vraća poruku o grešci ili prazan tekst.
    Q_INVOKABLE QString configure(const QStringList &layouts);

    // "rs(latin)" → {"rs", "latin"}
    static QPair<QString, QString> splitLayout(const QString &text);
    static QStringList makeLabels(const QStringList &layouts, const QStringList &variants);

signals:
    void changed();

private:
    platform::KeyboardBackend *m_backend = nullptr;
    QStringList m_layouts, m_variants;
    int m_current = 0;
};

}  // namespace wp
