#include "tray.h"

#include <QCursor>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QTimer>
#include <QUrl>
#include <QtEndian>
#include <tuple>
#include <QDBusVariant>
#include <QStringList>
#include <QVariantMap>

Q_LOGGING_CATEGORY(lcTray, "wavepanel.tray")

namespace wp {

static const QString kWatcher = QStringLiteral("org.kde.StatusNotifierWatcher");
static const QString kWatcherPath = QStringLiteral("/StatusNotifierWatcher");
static const QString kItemIface = QStringLiteral("org.kde.StatusNotifierItem");
static const QString kMenuIface = QStringLiteral("com.canonical.dbusmenu");
static const QString kProps = QStringLiteral("org.freedesktop.DBus.Properties");

// ─── D-Bus tipovi ───────────────────────────────────────────────────────────

QDBusArgument &operator<<(QDBusArgument &a, const IconPixmap &p)
{
    a.beginStructure();
    a << p.width << p.height << p.data;
    a.endStructure();
    return a;
}
const QDBusArgument &operator>>(const QDBusArgument &a, IconPixmap &p)
{
    a.beginStructure();
    a >> p.width >> p.height >> p.data;
    a.endStructure();
    return a;
}
QDBusArgument &operator<<(QDBusArgument &a, const SniToolTip &t)
{
    a.beginStructure();
    a << t.icon << t.pixmaps << t.title << t.text;
    a.endStructure();
    return a;
}
const QDBusArgument &operator>>(const QDBusArgument &a, SniToolTip &t)
{
    a.beginStructure();
    a >> t.icon >> t.pixmaps >> t.title >> t.text;
    a.endStructure();
    return a;
}
QDBusArgument &operator<<(QDBusArgument &a, const MenuLayout &m)
{
    a.beginStructure();
    a << m.id << m.properties;
    a.beginArray(qMetaTypeId<QDBusVariant>());
    for (const MenuLayout &child : m.children)
        a << QDBusVariant(QVariant::fromValue(child));
    a.endArray();
    a.endStructure();
    return a;
}
const QDBusArgument &operator>>(const QDBusArgument &a, MenuLayout &m)
{
    m.children.clear();
    a.beginStructure();
    a >> m.id >> m.properties;
    a.beginArray();
    while (!a.atEnd()) {
        QDBusVariant v;
        a >> v;
        MenuLayout child;
        v.variant().value<QDBusArgument>() >> child;
        m.children << child;
    }
    a.endArray();
    a.endStructure();
    return a;
}

static void registerTypes()
{
    static bool done = false;
    if (done)
        return;
    done = true;
    qDBusRegisterMetaType<IconPixmap>();
    qDBusRegisterMetaType<IconPixmapList>();
    qDBusRegisterMetaType<SniToolTip>();
    qDBusRegisterMetaType<MenuLayout>();
}

// ARGB32 u mrežnom redosledu → QImage; biramo najveću ponuđenu sliku
static QImage toImage(const IconPixmapList &list)
{
    const IconPixmap *best = nullptr;
    for (const IconPixmap &p : list) {
        // program ne sme da nas natera da zauzmemo ogromnu memoriju
        if (p.width <= 0 || p.height <= 0 || p.width > 1024 || p.height > 1024
            || p.data.size() < qsizetype(p.width) * p.height * 4)
            continue;
        if (!best || p.width > best->width)
            best = &p;
    }
    if (!best)
        return {};
    QImage image(best->width, best->height, QImage::Format_ARGB32);
    const auto *src = reinterpret_cast<const quint32 *>(best->data.constData());
    for (int y = 0; y < best->height; ++y) {
        auto *line = reinterpret_cast<quint32 *>(image.scanLine(y));
        for (int x = 0; x < best->width; ++x)
            line[x] = qFromBigEndian(src[y * best->width + x]);
    }
    return image;
}

// "ime.servisa/putanja" ili ":1.42/StatusNotifierItem" → (servis, putanja)
static QPair<QString, QString> splitKey(const QString &key)
{
    const int slash = key.indexOf(QLatin1Char('/'));
    if (slash < 0)
        return {key, QStringLiteral("/StatusNotifierItem")};
    return {key.left(slash), key.mid(slash)};
}

// ─── Watcher ────────────────────────────────────────────────────────────────

SniWatcher::SniWatcher(QObject *parent) : QObject(parent)
{
    m_vanish.setConnection(QDBusConnection::sessionBus());
    m_vanish.setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(&m_vanish, &QDBusServiceWatcher::serviceUnregistered, this, [this](const QString &service) {
        const QStringList before = m_items;
        for (const QString &item : before) {
            if (splitKey(item).first == service) {
                m_items.removeAll(item);
                emit StatusNotifierItemUnregistered(item);
            }
        }
        m_vanish.removeWatchedService(service);
    });
}

void SniWatcher::RegisterStatusNotifierItem(const QString &service)
{
    // Program šalje ime servisa ili samo putanju objekta (Ayatana/libappindicator).
    const QString sender = calledFromDBus() ? message().service() : QString();
    QString key;
    if (service.startsWith(QLatin1Char('/')))
        key = sender + service;
    else
        key = service + QStringLiteral("/StatusNotifierItem");
    if (key.startsWith(QLatin1Char('/')) || m_items.contains(key))
        return;
    m_items << key;
    m_vanish.addWatchedService(splitKey(key).first);
    emit StatusNotifierItemRegistered(key);
}

void SniWatcher::RegisterStatusNotifierHost(const QString &)
{
    emit StatusNotifierHostRegistered();
}

// ─── Tray ───────────────────────────────────────────────────────────────────

Tray::Tray(QObject *parent) : QAbstractListModel(parent), m_bus(QDBusConnection::sessionBus())
{
    registerTypes();
    if (!m_bus.isConnected()) {
        qCWarning(lcTray).noquote() << tr("No D-Bus session — the system tray stays empty");
        return;
    }
    m_vanish.setConnection(m_bus);
    m_vanish.setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(&m_vanish, &QDBusServiceWatcher::serviceUnregistered, this, [this](const QString &service) {
        const QStringList keys = m_items.keys();
        for (const QString &key : keys)
            if (m_items.value(key).service == service)
                removeItem(key);
    });

    // Posmatrač može da nestane (ugašen waybar…) ili da ga neko drugi preuzme: tada se
    // traka prazni i ponovo povezuje, a programi se sami ponovo prijave novom posmatraču.
    m_watcherOwner.setConnection(m_bus);
    m_watcherOwner.addWatchedService(kWatcher);
    m_watcherOwner.setWatchMode(QDBusServiceWatcher::WatchForOwnerChange);
    connect(&m_watcherOwner, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &, const QString &newOwner) { watcherOwnerChanged(newOwner); });
    setupWatcher();
}

void Tray::watcherOwnerChanged(const QString &newOwner)
{
    if (m_ownWatcher || newOwner == m_bus.baseService())
        return;     // posmatrač smo mi — ništa se ne menja
    qCInfo(lcTray).noquote() << (newOwner.isEmpty() ? tr("System tray watcher went away — taking over")
                                                    : tr("System tray watcher changed — reconnecting"));
    const QStringList keys = m_items.keys();
    for (const QString &key : keys)
        removeItem(key);
    if (m_hostConnected) {
        m_bus.disconnect(kWatcher, kWatcherPath, kWatcher, QStringLiteral("StatusNotifierItemRegistered"), this,
                         SLOT(itemRegistered(QString)));
        m_bus.disconnect(kWatcher, kWatcherPath, kWatcher, QStringLiteral("StatusNotifierItemUnregistered"), this,
                         SLOT(itemUnregistered(QString)));
        m_hostConnected = false;
    }
    // mali predah: stari vlasnik je možda još na pola gašenja; bez posmatrača postajemo to mi
    QTimer::singleShot(200, this, &Tray::setupWatcher);
}

void Tray::setupWatcher()
{
    if (m_ownWatcher || m_hostConnected)
        return;
    // Ako u sesiji nema posmatrača (waybar, KDE…), postajemo to mi.
    if (!m_bus.interface()->isServiceRegistered(kWatcher)) {
        m_ownWatcher = new SniWatcher(this);
        m_bus.registerObject(kWatcherPath, m_ownWatcher,
                             QDBusConnection::ExportScriptableContents | QDBusConnection::ExportAllProperties);
        if (m_bus.registerService(kWatcher)) {
            connect(m_ownWatcher, &SniWatcher::StatusNotifierItemRegistered, this, &Tray::itemRegistered);
            connect(m_ownWatcher, &SniWatcher::StatusNotifierItemUnregistered, this, &Tray::itemUnregistered);
            qCInfo(lcTray).noquote() << tr("System tray: the watcher (StatusNotifierWatcher) is ours");
            return;
        }
        m_bus.unregisterObject(kWatcherPath);
        delete m_ownWatcher;
        m_ownWatcher = nullptr;
    }

    // Tuđi posmatrač: prijavimo se kao domaćin i preuzmemo spisak.
    qCInfo(lcTray).noquote() << tr("System tray: using the existing StatusNotifierWatcher");
    m_bus.connect(kWatcher, kWatcherPath, kWatcher, QStringLiteral("StatusNotifierItemRegistered"), this,
                  SLOT(itemRegistered(QString)));
    m_bus.connect(kWatcher, kWatcherPath, kWatcher, QStringLiteral("StatusNotifierItemUnregistered"), this,
                  SLOT(itemUnregistered(QString)));
    m_hostConnected = true;
    QDBusMessage reg = QDBusMessage::createMethodCall(kWatcher, kWatcherPath, kWatcher,
                                                      QStringLiteral("RegisterStatusNotifierHost"));
    reg << m_bus.baseService();
    m_bus.asyncCall(reg);
    QDBusMessage get = QDBusMessage::createMethodCall(kWatcher, kWatcherPath, kProps, QStringLiteral("Get"));
    get << kWatcher << QStringLiteral("RegisteredStatusNotifierItems");
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(get, 3000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<QDBusVariant> reply = *watcher;
        if (reply.isError())
            return;
        for (const QString &service : reply.value().variant().toStringList())
            addItem(service);
    });
}

void Tray::itemRegistered(const QString &service) { addItem(service); }
void Tray::itemUnregistered(const QString &service) { removeItem(service); }

void Tray::addItem(const QString &key)
{
    if (m_items.contains(key))
        return;
    Item item;
    item.key = key;
    std::tie(item.service, item.path) = splitKey(key);
    m_items.insert(key, item);
    m_vanish.addWatchedService(item.service);

    // Svaki signal "nešto se promenilo" → ponovo pročitaj svojstva (uz malo čekanje da se slegnu).
    auto *timer = new QTimer(this);
    timer->setObjectName(key);
    timer->setSingleShot(true);
    timer->setInterval(80);
    connect(timer, &QTimer::timeout, this, [this, key] { refresh(key); });
    for (const char *signal : {"NewIcon", "NewAttentionIcon", "NewOverlayIcon", "NewStatus", "NewTitle", "NewToolTip"})
        m_bus.connect(item.service, item.path, kItemIface, QString::fromLatin1(signal), timer, SLOT(start()));
    refresh(key);
}

void Tray::removeItem(const QString &key)
{
    if (!m_items.contains(key))
        return;
    if (auto *timer = findChild<QTimer *>(key, Qt::FindDirectChildrenOnly))
        timer->deleteLater();
    const int row = int(m_order.indexOf(key));
    if (row >= 0) {
        beginRemoveRows({}, row, row);
        m_order.removeAt(row);
        m_items.remove(key);
        endRemoveRows();
        emit countChanged();
    } else {
        m_items.remove(key);
    }
    qCDebug(lcTray).noquote() << "−" << key;
}

void Tray::refresh(const QString &key)
{
    if (!m_items.contains(key))
        return;
    const Item &item = m_items[key];
    QDBusMessage msg = QDBusMessage::createMethodCall(item.service, item.path, kProps, QStringLiteral("GetAll"));
    msg << kItemIface;
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(msg, 5000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, key] {
        watcher->deleteLater();
        if (!m_items.contains(key))
            return;
        const QDBusPendingReply<QVariantMap> reply = *watcher;
        if (reply.isError()) {
            qCDebug(lcTray).noquote() << "SNI" << key << "not responding:" << reply.error().message();
            return;
        }
        const QVariantMap p = reply.value();
        Item &item = m_items[key];
        auto pixmaps = [&p](const char *name) {
            // qdbus_cast radi i kad je QtDBus već sam raspakovao vrednost u naš tip
            return qdbus_cast<IconPixmapList>(p.value(QString::fromLatin1(name)));
        };
        item.id = p.value(QStringLiteral("Id")).toString();
        item.title = p.value(QStringLiteral("Title")).toString();
        item.status = p.value(QStringLiteral("Status"), QStringLiteral("Active")).toString();
        item.iconName = p.value(QStringLiteral("IconName")).toString();
        item.iconThemePath = p.value(QStringLiteral("IconThemePath")).toString();
        item.attentionName = p.value(QStringLiteral("AttentionIconName")).toString();
        item.menuPath = p.value(QStringLiteral("Menu")).value<QDBusObjectPath>().path();
        item.itemIsMenu = p.value(QStringLiteral("ItemIsMenu")).toBool();
        const SniToolTip tip = qdbus_cast<SniToolTip>(p.value(QStringLiteral("ToolTip")));
        item.tooltipTitle = tip.title;
        item.tooltipText = tip.text;
        {
            QMutexLocker lock(&m_imageLock);
            item.pixmap = toImage(pixmaps("IconPixmap"));
            item.attentionPixmap = toImage(pixmaps("AttentionIconPixmap"));
        }
        ++item.revision;

        if (!item.ready) {
            item.ready = true;
            beginInsertRows({}, count(), count());
            m_order << key;
            endInsertRows();
            emit countChanged();
            qCDebug(lcTray).noquote() << "+" << key << "Id:" << item.id << "meni:" << item.menuPath
                                      << "ikonica:" << (item.iconName.isEmpty() ? QStringLiteral("-") : item.iconName)
                                      << "pikseli:" << item.pixmap.size();
        } else {
            const int row = int(m_order.indexOf(key));
            emit dataChanged(index(row), index(row));
        }
    });
}

QString Tray::resolveIcon(const Item &item, const QString &name) const
{
    if (name.isEmpty())
        return {};
    if (name.startsWith(QLatin1Char('/')))
        return QFileInfo::exists(name) ? name : QString();
    // program može da nosi svoje ikonice u posebnom folderu
    if (!item.iconThemePath.isEmpty()) {
        for (const char *ext : {".png", ".svg"}) {
            const QString direct = item.iconThemePath + QLatin1Char('/') + name + QString::fromLatin1(ext);
            if (QFileInfo::exists(direct))
                return direct;
        }
        const QDir hicolor(item.iconThemePath + QStringLiteral("/hicolor"));
        for (const QString &size : hicolor.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed)) {
            for (const char *ext : {".png", ".svg"}) {
                const QString path = hicolor.filePath(size) + QStringLiteral("/apps/") + name + QString::fromLatin1(ext);
                if (QFileInfo::exists(path))
                    return path;
            }
        }
    }
    return QIcon::hasThemeIcon(name) ? name : QString();
}

int Tray::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant Tray::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_order.size())
        return {};
    const Item &item = m_items[m_order[index.row()]];
    const bool attention = item.status == QLatin1String("NeedsAttention");
    switch (role) {
    case KeyRole: return item.key;
    case IdRole: return item.id;
    case TitleRole: return item.title.isEmpty() ? item.id : item.title;
    case StatusRole: return item.status;
    case IconNameRole: {
        QString name;
        if (attention)
            name = resolveIcon(item, item.attentionName);
        if (name.isEmpty())
            name = resolveIcon(item, item.iconName);
        if (!name.isEmpty())
            return name;
        // ni ime ni pikseli: probaj ime programa, pa opštu ikonicu
        if (item.pixmap.isNull())
            return QString(item.id.toLower() + QStringLiteral("|application-x-executable"));
        return QString();
    }
    case IconSourceRole: {
        const bool usePixmap = attention && !item.attentionPixmap.isNull() ? true : !item.pixmap.isNull();
        if (!usePixmap)
            return QString();
        // bez .arg(): kodiran ključ sadrži "%2F", što bi .arg() shvatio kao svoje mesto za zamenu
        return QString(QStringLiteral("image://trayicon/") + QString::fromUtf8(QUrl::toPercentEncoding(item.key))
                       + QLatin1Char('?') + QString::number(item.revision));
    }
    case TooltipRole: {
        QString tip = item.tooltipTitle.isEmpty() ? (item.title.isEmpty() ? item.id : item.title) : item.tooltipTitle;
        if (!item.tooltipText.isEmpty()) {
            QString body = item.tooltipText;
            body.remove(QRegularExpression(QStringLiteral("<[^>]*>")));    // telo sme da nosi markup; prikazujemo čist tekst
            tip += QLatin1Char('\n') + body;
        }
        return tip;
    }
    case HasMenuRole: return item.menuPath.size() > 1 && item.menuPath != QLatin1String("/NO_DBUSMENU");
    case IsMenuRole: return item.itemIsMenu;
    }
    return {};
}

QHash<int, QByteArray> Tray::roleNames() const
{
    return {{KeyRole, "key"}, {IdRole, "itemId"}, {TitleRole, "title"}, {StatusRole, "status"},
            {IconNameRole, "iconName"}, {IconSourceRole, "iconSource"}, {TooltipRole, "tooltip"},
            {HasMenuRole, "hasMenu"}, {IsMenuRole, "isMenu"}};
}

QImage Tray::image(const QString &key) const
{
    QMutexLocker lock(&m_imageLock);
    const auto it = m_items.constFind(key);
    if (it == m_items.constEnd())
        return {};
    return it->status == QLatin1String("NeedsAttention") && !it->attentionPixmap.isNull() ? it->attentionPixmap
                                                                                          : it->pixmap;
}

void Tray::call(const Item &item, const QString &method, const QVariantList &args, bool reportUnknown)
{
    QDBusMessage msg = QDBusMessage::createMethodCall(item.service, item.path, kItemIface, method);
    msg.setArguments(args);
    qCDebug(lcTray).noquote() << "SNI" << item.id << "→" << method;
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(msg, 10000), this);
    const QString key = item.key;
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, key, method, reportUnknown] {
        watcher->deleteLater();
        const QDBusPendingReply<> reply = *watcher;
        if (!reply.isError())
            return;
        qCDebug(lcTray).noquote() << "SNI" << key << method << "error:" << reply.error().name();
        // Samo kad program zaista nema tu metodu; spor odgovor ili druga greška ne otvaraju meni.
        if (reportUnknown && (reply.error().type() == QDBusError::UnknownMethod
                              || reply.error().type() == QDBusError::UnknownInterface))
            emit activateUnsupported(key);
    });
}

static QVariantList clickArgs()
{
    // X11 zna gde je kursor (program tu otvara svoj prozorčić); Wayland klijentu to ne otkriva.
    QPoint pos;
    if (QGuiApplication::platformName() == QLatin1String("xcb"))
        pos = QCursor::pos();
    return {pos.x(), pos.y()};
}

void Tray::activate(const QString &key)
{
    if (m_items.contains(key))
        call(m_items[key], QStringLiteral("Activate"), clickArgs(), true);
}

void Tray::secondaryActivate(const QString &key)
{
    if (m_items.contains(key))
        call(m_items[key], QStringLiteral("SecondaryActivate"), clickArgs());
}

void Tray::contextMenu(const QString &key)
{
    if (m_items.contains(key))
        call(m_items[key], QStringLiteral("ContextMenu"), clickArgs());
}

void Tray::scroll(const QString &key, int delta)
{
    if (m_items.contains(key))
        call(m_items[key], QStringLiteral("Scroll"), {delta, QStringLiteral("vertical")});
}

// dbusmenu oznaka: "_Otvori" → "Otvori", "__" → "_"
static QString cleanLabel(const QString &label)
{
    QString out;
    for (int i = 0; i < label.size(); ++i) {
        if (label[i] == QLatin1Char('_')) {
            if (i + 1 < label.size() && label[i + 1] == QLatin1Char('_'))
                out += label[++i];
            continue;
        }
        out += label[i];
    }
    return out;
}

static QVariantList menuItems(const MenuLayout &node, int depth = 0)
{
    QVariantList out;
    if (depth > 6)
        return out;
    for (const MenuLayout &child : node.children) {
        const QVariantMap &p = child.properties;
        if (!p.value(QStringLiteral("visible"), true).toBool())
            continue;
        QVariantMap item{{QStringLiteral("id"), child.id}};
        if (p.value(QStringLiteral("type")).toString() == QLatin1String("separator")) {
            item.insert(QStringLiteral("separator"), true);
        } else {
            item.insert(QStringLiteral("text"), cleanLabel(p.value(QStringLiteral("label")).toString()));
            item.insert(QStringLiteral("enabled"), p.value(QStringLiteral("enabled"), true).toBool());
            item.insert(QStringLiteral("icon"), p.value(QStringLiteral("icon-name")).toString());
            const QByteArray png = p.value(QStringLiteral("icon-data")).toByteArray();
            if (!png.isEmpty() && png.size() < 512 * 1024)
                item.insert(QStringLiteral("iconData"),
                            QString(QStringLiteral("data:image/png;base64,") + QString::fromLatin1(png.toBase64())));
            const QString toggle = p.value(QStringLiteral("toggle-type")).toString();
            if (!toggle.isEmpty()) {
                item.insert(QStringLiteral("toggle"), toggle);      // checkmark | radio
                item.insert(QStringLiteral("checked"), p.value(QStringLiteral("toggle-state")).toInt() == 1);
            }
            if (p.value(QStringLiteral("children-display")).toString() == QLatin1String("submenu")
                || !child.children.isEmpty())
                item.insert(QStringLiteral("children"), menuItems(child, depth + 1));
        }
        out << item;
    }
    return out;
}

void Tray::requestMenu(const QString &key)
{
    if (!m_items.contains(key))
        return;
    const Item &item = m_items[key];
    // program može da osveži meni pre prikaza
    QDBusMessage about = QDBusMessage::createMethodCall(item.service, item.menuPath, kMenuIface,
                                                        QStringLiteral("AboutToShow"));
    about << 0;
    m_bus.asyncCall(about, 2000);

    QDBusMessage msg = QDBusMessage::createMethodCall(item.service, item.menuPath, kMenuIface,
                                                      QStringLiteral("GetLayout"));
    msg << 0 << -1 << QStringList();
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(msg, 5000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, key] {
        watcher->deleteLater();
        const QDBusPendingReply<uint, MenuLayout> reply = *watcher;
        if (reply.isError()) {
            qCWarning(lcTray).noquote() << tr("Menu for %1 was not received: %2").arg(key, reply.error().message());
            return;
        }
        emit menuReady(key, menuItems(reply.argumentAt<1>()));
    });
}

void Tray::menuEvent(const QString &key, int id)
{
    if (!m_items.contains(key))
        return;
    const Item &item = m_items[key];
    QDBusMessage msg = QDBusMessage::createMethodCall(item.service, item.menuPath, kMenuIface, QStringLiteral("Event"));
    msg << id << QStringLiteral("clicked") << QVariant::fromValue(QDBusVariant(0)) << uint(0);
    m_bus.asyncCall(msg, 5000);
}

QImage TrayIconProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QString key = QUrl::fromPercentEncoding(id.section(QLatin1Char('?'), 0, 0).toUtf8());
    QImage image = m_tray->image(key);
    if (image.isNull()) {
        image = QImage(1, 1, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
    } else if (requestedSize.width() > 0 && requestedSize.width() != image.width()) {
        image = image.scaled(requestedSize.width(), requestedSize.width(), Qt::KeepAspectRatio,
                             Qt::SmoothTransformation);
    }
    if (size)
        *size = image.size();
    return image;
}

}  // namespace wp
