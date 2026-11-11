// Spisak otvorenih prozora (za taskbar), isti za Wayland i X11.
//   Wayland: wlr-foreign-toplevel-management (src/platform/wayland_windows.cpp)
//   X11:     EWMH _NET_CLIENT_LIST          (src/platform/x11_windows.cpp)
#pragma once

#include <QAbstractListModel>
#include <QSortFilterProxyModel>
#include <QStringList>
#include <QHash>

namespace wp {

struct WindowInfo {
    quint64 id = 0;
    QString title, appId;
    bool active = false, minimized = false, maximized = false, fullscreen = false;
    QStringList outputs;        // imena ekrana na kojima je prozor
};

class WindowBackend : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    // Poveži se i objavi postojeće prozore (zove se kad su signali već povezani).
    virtual void start() = 0;
    virtual bool available() const = 0;
    virtual void activate(quint64 id) = 0;
    virtual void setMinimized(quint64 id, bool on) = 0;
    virtual void setMaximized(quint64 id, bool on) = 0;
    virtual void close(quint64 id) = 0;
    // Prikaži radnu površinu preko menadžera prozora; false = nije podržano (model to radi sam).
    virtual bool toggleShowDesktop() { return false; }

    static WindowBackend *create(QObject *parent);      // po platformi; nullptr ako nema podrške

signals:
    void added(const wp::WindowInfo &info);
    void changed(const wp::WindowInfo &info);
    void removed(quint64 id);
};

// Svi prozori, redom kojim su otvoreni. QML ga vidi kao app.windows.
class WindowModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role { IdRole = Qt::UserRole + 1, TitleRole, AppIdRole, IconRole, ActiveRole, MinimizedRole,
                MaximizedRole, OutputsRole, OrderRole };

    explicit WindowModel(QObject *parent = nullptr);

    bool available() const { return m_backend && m_backend->available(); }
    int count() const { return int(m_windows.size()); }
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void activate(quint64 id);
    Q_INVOKABLE void minimize(quint64 id);
    Q_INVOKABLE void close(quint64 id);
    Q_INVOKABLE void toggleMaximize(quint64 id);
    // klik na task: aktivan prozor se minimizuje, ostali se podižu
    Q_INVOKABLE void raiseOrMinimize(quint64 id);
    // Spusti sve prozore; ponovni poziv ih vraća.
    Q_INVOKABLE void toggleShowDesktop();

signals:
    void countChanged();

private:
    int rowOf(quint64 id) const;
    struct Entry { WindowInfo info; QString icon; int order; };
    QList<Entry> m_windows;
    WindowBackend *m_backend = nullptr;
    int m_nextOrder = 0;
    QList<quint64> m_hiddenByShowDesktop;
};

// Pogled na prozore za jedan taskbar: filter po ekranu i redosled.
//   TaskModel { source: app.windows; output: panel.screenName; sort: "app" }
class TaskModel : public QSortFilterProxyModel
{
    Q_OBJECT
    Q_PROPERTY(QObject *source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(QString output READ output WRITE setOutput NOTIFY outputChanged)   // "" = svi ekrani
    Q_PROPERTY(QString sort READ sort WRITE setSort NOTIFY sortChanged)           // open | app | title
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    explicit TaskModel(QObject *parent = nullptr);

    QObject *source() const { return sourceModel(); }
    void setSource(QObject *model);
    QString output() const { return m_output; }
    void setOutput(const QString &output);
    QString sort() const { return m_sort; }
    void setSort(const QString &sort);
    int count() const { return rowCount(); }

    // sledeći/prethodni prozor u odnosu na aktivni (točkić u režimu "cycle")
    Q_INVOKABLE void cycle(int delta);

signals:
    void sourceChanged();
    void outputChanged();
    void sortChanged();
    void countChanged();

protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override;
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override;

private:
    QString m_output, m_sort = QStringLiteral("open");
};

}  // namespace wp

Q_DECLARE_METATYPE(wp::WindowInfo)
