// Sistemska traka: StatusNotifierItem (SNI) domaćin + posmatrač, i com.canonical.dbusmenu meniji.
// QML je vidi kao app.tray.
#pragma once

#include <QAbstractListModel>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusObjectPath>
#include <QDBusServiceWatcher>
#include <QHash>
#include <QImage>
#include <QMutex>
#include <QQuickImageProvider>
#include <QVariantList>
#include <QStringList>
#include <QVariantMap>

namespace wp {

struct IconPixmap {
    int width = 0, height = 0;
    QByteArray data;        // ARGB32, mrežni redosled bajtova
};
using IconPixmapList = QList<IconPixmap>;

struct SniToolTip {
    QString icon;
    IconPixmapList pixmaps;
    QString title, text;
};

struct MenuLayout {
    int id = 0;
    QVariantMap properties;
    QList<MenuLayout> children;
};

// org.kde.StatusNotifierWatcher — podižemo ga sami ako ga niko drugi u sesiji nema.
class SniWatcher : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierWatcher")
    Q_PROPERTY(QStringList RegisteredStatusNotifierItems READ items)
    Q_PROPERTY(bool IsStatusNotifierHostRegistered READ hostRegistered)
    Q_PROPERTY(int ProtocolVersion READ protocolVersion)

public:
    explicit SniWatcher(QObject *parent = nullptr);
    QStringList items() const { return m_items; }
    bool hostRegistered() const { return true; }
    int protocolVersion() const { return 0; }

public slots:
    Q_SCRIPTABLE void RegisterStatusNotifierItem(const QString &service);
    Q_SCRIPTABLE void RegisterStatusNotifierHost(const QString &service);

signals:
    Q_SCRIPTABLE void StatusNotifierItemRegistered(const QString &service);
    Q_SCRIPTABLE void StatusNotifierItemUnregistered(const QString &service);
    Q_SCRIPTABLE void StatusNotifierHostRegistered();

private:
    QStringList m_items;
    QDBusServiceWatcher m_vanish;
};

class Tray : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role { KeyRole = Qt::UserRole + 1, IdRole, TitleRole, StatusRole, IconNameRole, IconSourceRole,
                TooltipRole, HasMenuRole, IsMenuRole };

    explicit Tray(QObject *parent = nullptr);

    int count() const { return int(m_order.size()); }
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void activate(const QString &key);              // levi klik
    Q_INVOKABLE void secondaryActivate(const QString &key);     // srednji klik
    Q_INVOKABLE void contextMenu(const QString &key);           // desni klik kad stavka nema dbusmenu
    Q_INVOKABLE void scroll(const QString &key, int delta);
    Q_INVOKABLE void requestMenu(const QString &key);           // → menuReady
    Q_INVOKABLE void menuEvent(const QString &key, int id);

    QImage image(const QString &key) const;

signals:
    void countChanged();
    void menuReady(const QString &key, const QVariantList &items);
    // stavka nema Activate — QML tada otvara njen meni
    void activateUnsupported(const QString &key);

private slots:
    void itemRegistered(const QString &service);
    void itemUnregistered(const QString &service);

private:
    struct Item {
        QString key, service, path;
        QString id, title, status, iconName, iconThemePath, attentionName, tooltipTitle, tooltipText, menuPath;
        QImage pixmap, attentionPixmap;
        bool itemIsMenu = false, ready = false;
        int revision = 0;
    };
    void setupWatcher();
    void watcherOwnerChanged(const QString &newOwner);
    void addItem(const QString &service);
    void removeItem(const QString &key);
    void refresh(const QString &key);
    void call(const Item &item, const QString &method, const QVariantList &args, bool reportUnknown = false);
    QString resolveIcon(const Item &item, const QString &name) const;

    QDBusConnection m_bus;
    SniWatcher *m_ownWatcher = nullptr;
    QHash<QString, Item> m_items;
    QStringList m_order;        // samo spremne stavke, redom kojim su se javile
    QDBusServiceWatcher m_vanish;
    QDBusServiceWatcher m_watcherOwner;     // ko drži org.kde.StatusNotifierWatcher
    bool m_hostConnected = false;           // prijavljeni smo kod tuđeg posmatrača
    mutable QMutex m_imageLock;
};

// image://trayicon/<ključ>?<revizija> — ikonice koje program šalje kao piksele
class TrayIconProvider : public QQuickImageProvider
{
public:
    explicit TrayIconProvider(Tray *tray) : QQuickImageProvider(QQuickImageProvider::Image), m_tray(tray) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    Tray *m_tray;
};

}  // namespace wp

Q_DECLARE_METATYPE(wp::IconPixmap)
Q_DECLARE_METATYPE(wp::SniToolTip)
Q_DECLARE_METATYPE(wp::MenuLayout)
