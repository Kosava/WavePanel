#include "services.h"

#include <QDBusArgument>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QLoggingCategory>
#include <QNetworkInterface>
#include <QRegularExpression>
#include <QStandardPaths>
#include <functional>
#include <tuple>

Q_LOGGING_CATEGORY(lcServices, "wavepanel.services")

namespace wp {

// ═══ Zvuk ═══════════════════════════════════════════════════════════════════

Volume::Volume(QObject *parent) : QObject(parent)
{
    m_pactl = !QStandardPaths::findExecutable(QStringLiteral("pactl")).isEmpty();
    m_wpctl = !m_pactl && !QStandardPaths::findExecutable(QStringLiteral("wpctl")).isEmpty();
    if (!m_pactl && !m_wpctl) {
        qCWarning(lcServices).noquote() << tr("Sound: neither pactl nor wpctl found (install libpulse or wireplumber)");
        return;
    }
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(60);
    connect(&m_debounce, &QTimer::timeout, this, &Volume::refresh);

    if (m_pactl) {
        // pactl subscribe javlja svaku promenu, pa nema stalnog ispitivanja
        m_subscribe = new QProcess(this);
        m_subscribe->setProgram(QStringLiteral("pactl"));
        m_subscribe->setArguments({QStringLiteral("subscribe")});
        connect(m_subscribe, &QProcess::readyReadStandardOutput, this, [this] {
            // "Event 'change' on sink #56" ili "... on server #-1"; "sink-input" (program
            // koji pušta zvuk) ne menja jačinu izlaza, pa ga preskačemo
            static const QRegularExpression re(QStringLiteral("on (sink|server) #"));
            if (re.match(QString::fromUtf8(m_subscribe->readAllStandardOutput())).hasMatch())
                m_debounce.start();
        });
        connect(m_subscribe, &QProcess::finished, this, [this] {
            QTimer::singleShot(5000, this, [this] {     // zvučni server se restartovao
                if (m_subscribe && m_subscribe->state() == QProcess::NotRunning)
                    m_subscribe->start();
                refresh();
            });
        });
        m_subscribe->start();
    } else {
        m_poll.setInterval(2000);
        connect(&m_poll, &QTimer::timeout, this, &Volume::refresh);
        m_poll.start();
    }
    refresh();
}

Volume::~Volume()
{
    if (m_subscribe) {
        m_subscribe->disconnect(this);
        m_subscribe->kill();
        m_subscribe->waitForFinished(300);
    }
}

void Volume::runQuery(const QStringList &args, std::function<void(const QString &)> done)
{
    auto *proc = new QProcess(this);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));     // izlaz na engleskom, da se lako čita
    proc->setProcessEnvironment(env);
    ++m_pending;
    auto finish = [this, proc, done](const QString &out) {
        done(out);
        proc->deleteLater();
        if (--m_pending == 0)
            apply(m_newVolume, m_newMuted, m_newDevice);
    };
    connect(proc, &QProcess::finished, this, [proc, finish](int code) {
        finish(code == 0 ? QString::fromUtf8(proc->readAllStandardOutput()) : QString());
    });
    connect(proc, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            finish(QString());
    });
    proc->start(args.first(), args.mid(1));
    QTimer::singleShot(3000, proc, [proc] { proc->kill(); });   // server koji ne odgovara ne sme da nas zaglavi
}

void Volume::refresh()
{
    if (m_pending > 0) {
        m_debounce.start();
        return;
    }
    m_newVolume = -1;
    m_newMuted = false;
    m_newDevice.clear();
    if (m_pactl) {
        runQuery({QStringLiteral("pactl"), QStringLiteral("get-sink-volume"), QStringLiteral("@DEFAULT_SINK@")},
                 [this](const QString &out) {
                     static const QRegularExpression re(QStringLiteral("(\\d+)%"));
                     const auto m = re.match(out);
                     if (m.hasMatch())
                         m_newVolume = m.captured(1).toInt();
                 });
        runQuery({QStringLiteral("pactl"), QStringLiteral("get-sink-mute"), QStringLiteral("@DEFAULT_SINK@")},
                 [this](const QString &out) { m_newMuted = out.contains(QLatin1String("yes")); });
        runQuery({QStringLiteral("sh"), QStringLiteral("-c"),
                  QStringLiteral("d=$(pactl get-default-sink) && pactl list sinks | "
                                 "awk -v d=\"$d\" '/^\\tName: /{on=($2==d)} on && /^\\tDescription: /"
                                 "{sub(/^\\tDescription: /,\"\"); print; exit}'")},
                 [this](const QString &out) { m_newDevice = out.trimmed(); });
    } else {
        runQuery({QStringLiteral("wpctl"), QStringLiteral("get-volume"), QStringLiteral("@DEFAULT_AUDIO_SINK@")},
                 [this](const QString &out) {
                     static const QRegularExpression re(QStringLiteral("([0-9.]+)"));
                     const auto m = re.match(out);
                     if (m.hasMatch())
                         m_newVolume = qRound(m.captured(1).toDouble() * 100);
                     m_newMuted = out.contains(QLatin1String("MUTED"));
                 });
    }
}

void Volume::apply(int volume, bool muted, const QString &device)
{
    const bool available = volume >= 0;
    if (available == m_available && (!available || (volume == m_volume && muted == m_muted && device == m_device)))
        return;
    m_available = available;
    if (available) {
        m_volume = volume;
        m_muted = muted;
        m_device = device;
    }
    emit changed();
}

void Volume::setVolume(int percent, int max)
{
    percent = qBound(0, percent, qMax(100, max));
    if (m_pactl)
        QProcess::startDetached(QStringLiteral("pactl"), {QStringLiteral("set-sink-volume"),
                                                          QStringLiteral("@DEFAULT_SINK@"),
                                                          QString::number(percent) + QLatin1Char('%')});
    else if (m_wpctl)
        QProcess::startDetached(QStringLiteral("wpctl"), {QStringLiteral("set-volume"),
                                                          QStringLiteral("@DEFAULT_AUDIO_SINK@"),
                                                          QString::number(percent / 100.0, 'f', 2)});
    if (m_available && percent != m_volume) {   // odmah pokaži; pravo stanje stiže za trenutak
        m_volume = percent;
        emit changed();
    }
    m_debounce.start();
}

void Volume::changeBy(int delta, int max)
{
    if (m_available)
        setVolume(m_volume + delta, max);
}

void Volume::toggleMute()
{
    if (m_pactl)
        QProcess::startDetached(QStringLiteral("pactl"), {QStringLiteral("set-sink-mute"),
                                                          QStringLiteral("@DEFAULT_SINK@"), QStringLiteral("toggle")});
    else if (m_wpctl)
        QProcess::startDetached(QStringLiteral("wpctl"), {QStringLiteral("set-mute"),
                                                          QStringLiteral("@DEFAULT_AUDIO_SINK@"), QStringLiteral("toggle")});
    m_debounce.start();
}

// ═══ Mreža ══════════════════════════════════════════════════════════════════

static const QString kNm = QStringLiteral("org.freedesktop.NetworkManager");
static const QString kNmPath = QStringLiteral("/org/freedesktop/NetworkManager");
static const QString kProps = QStringLiteral("org.freedesktop.DBus.Properties");

Network::Network(QObject *parent) : QObject(parent), m_bus(QDBusConnection::systemBus())
{
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(250);
    connect(&m_debounce, &QTimer::timeout, this, &Network::refresh);
    m_speedTimer.setInterval(2000);
    connect(&m_speedTimer, &QTimer::timeout, this, &Network::sampleSpeed);

    // Bez NetworkManagera: na svakih 5 s pogledaj podrazumevanu rutu.
    m_poll.setInterval(5000);
    connect(&m_poll, &QTimer::timeout, this, &Network::refresh);
    if (m_bus.isConnected()) {
        // NetworkManager može da se pokrene posle panela ili da se restartuje
        m_nmWatcher.setConnection(m_bus);
        m_nmWatcher.addWatchedService(kNm);
        m_nmWatcher.setWatchMode(QDBusServiceWatcher::WatchForRegistration | QDBusServiceWatcher::WatchForUnregistration);
        connect(&m_nmWatcher, &QDBusServiceWatcher::serviceRegistered, this, [this] { setManaged(true); });
        connect(&m_nmWatcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] { setManaged(false); });
    }
    setManaged(m_bus.isConnected() && m_bus.interface() && m_bus.interface()->isServiceRegistered(kNm).value());
}

void Network::setManaged(bool managed)
{
    if (managed) {
        // svaka promena na NetworkManageru (veza, Wi-Fi prekidač) → ponovo pročitaj
        if (!m_managed)
            m_bus.connect(kNm, kNmPath, kProps, QStringLiteral("PropertiesChanged"), this, SLOT(onPropertiesChanged()));
        m_poll.stop();
    } else {
        if (m_managed)
            m_bus.disconnect(kNm, kNmPath, kProps, QStringLiteral("PropertiesChanged"), this, SLOT(onPropertiesChanged()));
        if (!m_watchedAp.isEmpty())
            m_bus.disconnect(kNm, m_watchedAp, kProps, QStringLiteral("PropertiesChanged"), this, SLOT(onPropertiesChanged()));
        m_watchedAp.clear();
        m_poll.start();
    }
    const bool changedMode = managed != m_managed;
    m_managed = managed;
    refresh();
    if (changedMode)
        emit changed();     // svojstvo managed (npr. Wi-Fi prekidač u popupu)
}

void Network::onPropertiesChanged()
{
    m_debounce.start();
}

void Network::getAll(const QString &path, const QString &iface, std::function<void(const QVariantMap &)> done)
{
    QDBusMessage msg = QDBusMessage::createMethodCall(kNm, path, kProps, QStringLiteral("GetAll"));
    msg << iface;
    ++m_pending;
    const int generation = m_generation;
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(msg, 3000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, done, generation] {
        watcher->deleteLater();
        if (generation != m_generation)
            return;     // u međuvremenu je krenulo novo čitanje
        const QDBusPendingReply<QVariantMap> reply = *watcher;
        done(reply.isError() ? QVariantMap() : reply.value());
        if (--m_pending == 0)
            finish();
    });
}

void Network::refresh()
{
    ++m_generation;
    m_pending = 0;
    m_next = Snapshot();
    if (m_managed)
        refreshNm();
    else
        refreshFallback();
}

static QString pathOf(const QVariant &v)
{
    return v.value<QDBusObjectPath>().path();
}

void Network::refreshNm()
{
    getAll(kNmPath, kNm, [this](const QVariantMap &nm) {
        m_next.wifiEnabled = nm.value(QStringLiteral("WirelessEnabled"), true).toBool();
        const QString active = pathOf(nm.value(QStringLiteral("PrimaryConnection")));
        if (active.size() <= 1)
            return;     // "/" = nema veze
        getAll(active, kNm + QStringLiteral(".Connection.Active"), [this](const QVariantMap &conn) {
            if (conn.isEmpty())
                return;
            m_next.connected = true;
            m_next.name = conn.value(QStringLiteral("Id")).toString();
            const QString type = conn.value(QStringLiteral("Type")).toString();
            m_next.type = type.contains(QLatin1String("wireless")) ? QStringLiteral("wifi")
                        : type.contains(QLatin1String("ethernet")) ? QStringLiteral("ethernet")
                                                                   : QStringLiteral("other");
            // uređaj → ime interfejsa i (za Wi-Fi) pristupna tačka
            QList<QDBusObjectPath> devices;
            const QVariant raw = conn.value(QStringLiteral("Devices"));
            if (raw.canConvert<QDBusArgument>())
                raw.value<QDBusArgument>() >> devices;
            else
                devices = raw.value<QList<QDBusObjectPath>>();
            if (!devices.isEmpty()) {
                const QString device = devices.first().path();
                getAll(device, kNm + QStringLiteral(".Device"), [this](const QVariantMap &dev) {
                    m_next.iface = dev.value(QStringLiteral("Interface")).toString();
                });
                if (m_next.type == QLatin1String("wifi")) {
                    getAll(device, kNm + QStringLiteral(".Device.Wireless"), [this](const QVariantMap &wl) {
                        const QString ap = pathOf(wl.value(QStringLiteral("ActiveAccessPoint")));
                        if (ap.size() <= 1)
                            return;
                        if (ap != m_watchedAp) {    // jačina signala se menja: pratimo tu pristupnu tačku
                            if (!m_watchedAp.isEmpty())
                                m_bus.disconnect(kNm, m_watchedAp, kProps, QStringLiteral("PropertiesChanged"),
                                                 this, SLOT(onPropertiesChanged()));
                            m_watchedAp = ap;
                            m_bus.connect(kNm, ap, kProps, QStringLiteral("PropertiesChanged"), this,
                                          SLOT(onPropertiesChanged()));
                        }
                        getAll(ap, kNm + QStringLiteral(".AccessPoint"), [this](const QVariantMap &point) {
                            m_next.strength = point.value(QStringLiteral("Strength"), -1).toInt();
                            const QString ssid = QString::fromUtf8(point.value(QStringLiteral("Ssid")).toByteArray());
                            if (!ssid.isEmpty())
                                m_next.name = ssid;
                        });
                    });
                }
            }
            const QString ip4 = pathOf(conn.value(QStringLiteral("Ip4Config")));
            if (ip4.size() > 1) {
                getAll(ip4, kNm + QStringLiteral(".IP4Config"), [this](const QVariantMap &cfg) {
                    const QVariant raw = cfg.value(QStringLiteral("AddressData"));
                    QList<QVariantMap> list;
                    if (raw.canConvert<QDBusArgument>())
                        raw.value<QDBusArgument>() >> list;
                    if (!list.isEmpty())
                        m_next.address = list.first().value(QStringLiteral("address")).toString();
                });
            }
        });
    });
}

void Network::refreshFallback()
{
    // Bez NetworkManagera: interfejs podrazumevane rute iz /proc/net/route
    QFile routes(QStringLiteral("/proc/net/route"));
    if (routes.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QList<QByteArray> lines = routes.readAll().split('\n');
        for (const QByteArray &line : lines.mid(1)) {
            const QList<QByteArray> f = line.simplified().split(' ');
            if (f.size() > 3 && f[1] == "00000000") {
                m_next.iface = QString::fromLatin1(f[0]);
                break;
            }
        }
    }
    if (!m_next.iface.isEmpty()) {
        m_next.connected = true;
        const bool wifi = QDir(QStringLiteral("/sys/class/net/%1/wireless").arg(m_next.iface)).exists();
        m_next.type = wifi ? QStringLiteral("wifi") : QStringLiteral("ethernet");
        m_next.name = m_next.iface;
    }
    finish();
}

void Network::finish()
{
    if (m_next.connected && m_next.address.isEmpty() && !m_next.iface.isEmpty()) {
        const auto entries = QNetworkInterface::interfaceFromName(m_next.iface).addressEntries();
        for (const QNetworkAddressEntry &e : entries) {
            if (e.ip().protocol() == QAbstractSocket::IPv4Protocol) {
                m_next.address = e.ip().toString();
                break;
            }
        }
    }
    const bool same = m_next.connected == m_connected && m_next.type == m_type && m_next.name == m_name
        && m_next.iface == m_iface && m_next.address == m_address && m_next.strength == m_strength
        && m_next.wifiEnabled == m_wifiEnabled;
    if (m_next.iface != m_iface)
        m_lastRx = m_lastTx = -1;
    m_connected = m_next.connected;
    m_type = m_next.type;
    m_name = m_next.name;
    m_iface = m_next.iface;
    m_address = m_next.address;
    m_strength = m_next.strength;
    m_wifiEnabled = m_next.wifiEnabled;
    if (!same)
        emit changed();
}

void Network::setWifiEnabled(bool on)
{
    if (!m_managed)
        return;
    QDBusMessage msg = QDBusMessage::createMethodCall(kNm, kNmPath, kProps, QStringLiteral("Set"));
    msg << kNm << QStringLiteral("WirelessEnabled") << QVariant::fromValue(QDBusVariant(on));
    m_bus.asyncCall(msg, 3000);
    m_debounce.start();
}

void Network::setMeasureSpeed(bool on)
{
    const bool before = m_measure > 0;
    m_measure = qMax(0, m_measure + (on ? 1 : -1));
    if (before == (m_measure > 0))
        return;
    if (m_measure > 0) {
        m_lastRx = m_lastTx = -1;
        sampleSpeed();
        m_speedTimer.start();
    } else {
        m_speedTimer.stop();
    }
    emit measureSpeedChanged();
}

void Network::sampleSpeed()
{
    auto read = [this](const char *what) -> qint64 {
        QFile f(QStringLiteral("/sys/class/net/%1/statistics/%2").arg(m_iface, QString::fromLatin1(what)));
        return f.open(QIODevice::ReadOnly) ? f.readAll().trimmed().toLongLong() : -1;
    };
    const qint64 rx = m_iface.isEmpty() ? -1 : read("rx_bytes"), tx = m_iface.isEmpty() ? -1 : read("tx_bytes");
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (rx >= 0 && m_lastRx >= 0 && now > m_lastSample) {
        const double seconds = (now - m_lastSample) / 1000.0;
        m_down = qMax(0.0, (rx - m_lastRx) / seconds);
        m_up = qMax(0.0, (tx - m_lastTx) / seconds);
    } else {
        m_down = m_up = 0;
    }
    m_lastRx = rx;
    m_lastTx = tx;
    m_lastSample = now;
    emit speedChanged();
}

QString Network::formatSpeed(double b) const
{
    if (b >= 1024 * 1024)
        return QString::number(b / (1024 * 1024), 'f', 1) + QStringLiteral(" MB/s");
    if (b >= 1024)
        return QString::number(b / 1024, 'f', 0) + QStringLiteral(" kB/s");
    return QString::number(b, 'f', 0) + QStringLiteral(" B/s");
}

// ═══ Baterija ═══════════════════════════════════════════════════════════════

static QString powerDir()
{
    const QString test = qEnvironmentVariable("WAVEPANEL_POWER_DIR");     // za testove
    return test.isEmpty() ? QStringLiteral("/sys/class/power_supply") : test;
}

static QString readLine(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).trimmed() : QString();
}

Battery::Battery(QObject *parent) : QObject(parent)
{
    m_timer.setInterval(30000);
    m_timer.setTimerType(Qt::VeryCoarseTimer);
    connect(&m_timer, &QTimer::timeout, this, &Battery::refresh);
    m_timer.start();
    refresh();
}

void Battery::refresh()
{
    bool present = false, charging = false, plugged = false;
    int percent = 0, minutes = -1;
    QString status;
    const QDir dir(powerDir());
    for (const QString &name : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString base = dir.filePath(name) + QLatin1Char('/');
        const QString type = readLine(base + QStringLiteral("type"));
        if (type == QLatin1String("Mains") || type == QLatin1String("USB")) {
            plugged = plugged || readLine(base + QStringLiteral("online")) == QLatin1String("1");
        } else if (type == QLatin1String("Battery") && !present
                   && readLine(base + QStringLiteral("scope")) != QLatin1String("Device")) {   // ne miš/tastatura
            present = true;
            percent = qBound(0, readLine(base + QStringLiteral("capacity")).toInt(), 100);
            const QString raw = readLine(base + QStringLiteral("status"));
            charging = raw == QLatin1String("Charging");
            status = raw;       // prevodi se u status(), da prati jezik programa
            // preostalo vreme: energija (ili naelektrisanje) podeljena trenutnom potrošnjom
            for (const auto &[now, full, rate] : {std::tuple{"energy_now", "energy_full", "power_now"},
                                                  std::tuple{"charge_now", "charge_full", "current_now"}}) {
                const double n = readLine(base + QString::fromLatin1(now)).toDouble();
                const double f = readLine(base + QString::fromLatin1(full)).toDouble();
                const double r = qAbs(readLine(base + QString::fromLatin1(rate)).toDouble());
                if (r > 0 && f > 0) {
                    if (raw == QLatin1String("Discharging"))
                        minutes = qRound(n / r * 60);
                    else if (charging)
                        minutes = qRound((f - n) / r * 60);
                    break;
                }
            }
        }
    }
    if (present == m_present && percent == m_percent && charging == m_charging && plugged == m_plugged
        && status == m_status && minutes == m_minutes)
        return;
    m_present = present;
    m_percent = percent;
    m_charging = charging;
    m_plugged = plugged;
    m_status = status;
    m_minutes = minutes;
    emit changed();
}

QString Battery::status() const
{
    if (m_status == QLatin1String("Charging"))
        return tr("Charging");
    if (m_status == QLatin1String("Discharging"))
        return tr("Discharging");
    if (m_status == QLatin1String("Full"))
        return tr("Full");
    if (m_status == QLatin1String("Not charging"))
        return tr("Not charging");
    return m_status;
}

void Battery::notify(const QString &title, const QString &body, bool urgent) const
{
    QProcess::startDetached(QStringLiteral("notify-send"),
                            {QStringLiteral("-a"), QStringLiteral("WavePanel"), QStringLiteral("-u"),
                             urgent ? QStringLiteral("critical") : QStringLiteral("normal"),
                             QStringLiteral("-i"), QStringLiteral("battery-caution"), title, body});
}

}  // namespace wp
