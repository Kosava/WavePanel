// Katalog instaliranih programa (.desktop) za meni: kategorije, pretraga, učestalost pokretanja.
#pragma once

#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QStringList>
#include <QVariantMap>

namespace wp {

class AppCatalog : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(int revision READ revision NOTIFY changed)   // raste kad se spisak ili učestalost promene

public:
    explicit AppCatalog(QObject *parent = nullptr);

    int count() const { return int(m_apps.size()); }
    int revision() const { return m_revision; }

    // [{id, name, icon, count}] — "all", "frequent" (ako ima pokretanih), pa kategorije koje nisu prazne
    Q_INVOKABLE QVariantList categories() const;
    // Programi u kategoriji; ako je query neprazan, pretraga kroz sve, najbolji pogodak prvi.
    // [{id, name, comment, icon}]
    Q_INVOKABLE QVariantList search(const QString &query, const QString &category = QStringLiteral("all"),
                                    int limit = 500) const;
    // Pokreni i zabeleži (za "Često korišćeno").
    Q_INVOKABLE bool launch(const QString &id);
    // Ponovo pročitaj programe (npr. posle promene jezika) i javi promenu.
    void rescan();

signals:
    void changed();

private:
    struct App {
        QString id, path, name, generic, comment, icon, exec, category;
        QString haystackName, haystackRest;     // za pretragu: mala slova, latinica, bez kvačica
        bool terminal = false;
    };
    void scan();
    void loadState();
    void saveState() const;
    int score(const App &app, const QStringList &words) const;
    static QVariantMap toMap(const App &app);

    QList<App> m_apps;
    QHash<QString, int> m_launches;
    QFileSystemWatcher m_watcher;
    QTimer m_rescan;
    int m_revision = 0;
};

// Za pretragu: "Подешавања", "Podešavanja" i "podesavanja" daju isto.
QString foldText(const QString &text);

}  // namespace wp
