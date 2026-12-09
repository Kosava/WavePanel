// Sistemski servisi za statusne plugine: zvuk, mreža, baterija.
// QML ih vidi kao app.volume, app.network i app.battery (prave se tek kad zatrebaju).
#pragma once

#include <QDBusConnection>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVariantMap>
#include <functional>
#include <QStringList>

namespace wp {

// ─── Zvuk: pactl (PulseAudio / pipewire-pulse), rezerva wpctl ───
class Volume : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(int volume READ volume NOTIFY changed)           // procenti
    Q_PROPERTY(bool muted READ muted NOTIFY changed)
    Q_PROPERTY(QString device READ device NOTIFY changed)       // opis izlaza

public:
    explicit Volume(QObject *parent = nullptr);
    ~Volume() override;

    bool available() const { return m_available; }
    int volume() const { return m_volume; }
    bool muted() const { return m_muted; }
    QString device() const { return m_device; }

    Q_INVOKABLE void setVolume(int percent, int max = 100);
    Q_INVOKABLE void changeBy(int delta, int max = 100);
    Q_INVOKABLE void toggleMute();

signals:
    void changed();

private:
    void refresh();
    void runQuery(const QStringList &args, std::function<void(const QString &)> done);
    void apply(int volume, bool muted, const QString &device);

    bool m_pactl = false, m_wpctl = false, m_available = false;
    int m_volume = 0;
    bool m_muted = false;
    QString m_device;
    QProcess *m_subscribe = nullptr;
    QTimer m_debounce, m_poll;
    int m_pending = 0;
    int m_newVolume = 0;
    bool m_newMuted = false;
    QString m_newDevice;
};

// ─── Mreža: NetworkManager preko D-Bus-a (asinhrono), rezerva /sys ───
class Network : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool connected READ connected NOTIFY changed)
    Q_PROPERTY(QString type READ type NOTIFY changed)           // wifi | ethernet | other | none
    Q_PROPERTY(QString name READ name NOTIFY changed)           // ime veze / SSID
    Q_PROPERTY(QString interfaceName READ interfaceName NOTIFY changed)
    Q_PROPERTY(QString address READ address NOTIFY changed)
    Q_PROPERTY(int strength READ strength NOTIFY changed)       // Wi-Fi signal, %; -1 ako nije Wi-Fi
    Q_PROPERTY(bool managed READ managed NOTIFY changed)        // NetworkManager postoji
    Q_PROPERTY(bool wifiEnabled READ wifiEnabled NOTIFY changed)
    Q_PROPERTY(double downSpeed READ downSpeed NOTIFY speedChanged)   // bajtova u sekundi
    Q_PROPERTY(double upSpeed READ upSpeed NOTIFY speedChanged)
    Q_PROPERTY(bool measureSpeed READ measureSpeed WRITE setMeasureSpeed NOTIFY measureSpeedChanged)

public:
    explicit Network(QObject *parent = nullptr);

    bool connected() const { return m_connected; }
    QString type() const { return m_type; }
    QString name() const { return m_name; }
    QString interfaceName() const { return m_iface; }
    QString address() const { return m_address; }
    int strength() const { return m_strength; }
    bool managed() const { return m_managed; }
    bool wifiEnabled() const { return m_wifiEnabled; }
    double downSpeed() const { return m_down; }
    double upSpeed() const { return m_up; }
    bool measureSpeed() const { return m_measure > 0; }
    void setMeasureSpeed(bool on);      // brojač: uključuje se dok bar neko traži brzinu

    Q_INVOKABLE void setWifiEnabled(bool on);
    Q_INVOKABLE QString formatSpeed(double bytesPerSecond) const;

signals:
    void changed();
    void speedChanged();
    void measureSpeedChanged();

private slots:
    void onPropertiesChanged();

private:
    void refresh();
    void setManaged(bool managed);
    void refreshNm();
    void refreshFallback();
    void finish();
    void getAll(const QString &path, const QString &iface, std::function<void(const QVariantMap &)> done);
    void sampleSpeed();

    QDBusConnection m_bus;
    bool m_managed = false, m_connected = false, m_wifiEnabled = true;
    QString m_type = QStringLiteral("none"), m_name, m_iface, m_address;
    int m_strength = -1;
    // rezultat koji se sklapa iz više asinhronih odgovora
    struct Snapshot { bool connected = false, wifiEnabled = true; QString type = QStringLiteral("none"), name, iface, address; int strength = -1; };
    Snapshot m_next;
    int m_pending = 0, m_generation = 0;
    QString m_watchedAp;
    QTimer m_debounce, m_speedTimer, m_poll;
    QDBusServiceWatcher m_nmWatcher;
    int m_measure = 0;
    double m_down = 0, m_up = 0;
    qint64 m_lastRx = -1, m_lastTx = -1, m_lastSample = 0;
};

// ─── Baterija: /sys/class/power_supply ───
class Battery : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool present READ present NOTIFY changed)        // false na desktopu
    Q_PROPERTY(int percent READ percent NOTIFY changed)
    Q_PROPERTY(bool charging READ charging NOTIFY changed)
    Q_PROPERTY(bool plugged READ plugged NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)       // "Charging", "Discharging", "Full"… na jeziku programa
    Q_PROPERTY(int minutesLeft READ minutesLeft NOTIFY changed) // do pune/prazne; -1 ako se ne zna

public:
    explicit Battery(QObject *parent = nullptr);

    bool present() const { return m_present; }
    int percent() const { return m_percent; }
    bool charging() const { return m_charging; }
    bool plugged() const { return m_plugged; }
    QString status() const;
    int minutesLeft() const { return m_minutes; }

    Q_INVOKABLE void notify(const QString &title, const QString &body, bool urgent) const;

signals:
    void changed();

private:
    void refresh();
    bool m_present = false, m_charging = false, m_plugged = false;
    int m_percent = 0, m_minutes = -1;
    QString m_status;
    QTimer m_timer;
};

}  // namespace wp
