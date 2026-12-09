#include "apps.h"

#include "desktopentry.h"
#include "i18n.h"
#include "state.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QLoggingCategory>
#include <QSet>
#include <QStandardPaths>
#include <QTextStream>
#include <algorithm>
#include <utility>
#include <QStringList>

Q_DECLARE_LOGGING_CATEGORY(lcApps)

namespace wp {

namespace {

struct Category { const char *id; const char *name; const char *icon; QList<const char *> keys; };

// Redosled je i redosled u meniju; prvi pogodak određuje kategoriju programa.
const QList<Category> &categoryTable()
{
    static const QList<Category> table = {
        {"internet", QT_TRANSLATE_NOOP("wavepanel", "Internet"), "applications-internet|web-browser", {"Network", "WebBrowser", "Email"}},
        {"multimedia", QT_TRANSLATE_NOOP("wavepanel", "Multimedia"), "applications-multimedia", {"AudioVideo", "Audio", "Video", "Player"}},
        {"graphics", QT_TRANSLATE_NOOP("wavepanel", "Graphics"), "applications-graphics", {"Graphics"}},
        {"office", QT_TRANSLATE_NOOP("wavepanel", "Office"), "applications-office", {"Office"}},
        {"development", QT_TRANSLATE_NOOP("wavepanel", "Development"), "applications-development", {"Development"}},
        {"games", QT_TRANSLATE_NOOP("wavepanel", "Games"), "applications-games", {"Game"}},
        {"education", QT_TRANSLATE_NOOP("wavepanel", "Education"), "applications-science|applications-education", {"Education", "Science"}},
        {"settings", QT_TRANSLATE_NOOP("wavepanel", "Settings"), "preferences-system|preferences-desktop", {"Settings", "DesktopSettings"}},
        {"system", QT_TRANSLATE_NOOP("wavepanel", "System"), "applications-system", {"System"}},
        {"utility", QT_TRANSLATE_NOOP("wavepanel", "Accessories"), "applications-utilities|applications-accessories", {"Utility", "Accessibility"}},
        {"other", QT_TRANSLATE_NOOP("wavepanel", "Other"), "applications-other", {}},
    };
    return table;
}

}  // namespace

QString foldText(const QString &text)
{
    static const QHash<QChar, QString> cyr = {
        {u'а', "a"}, {u'б', "b"}, {u'в', "v"}, {u'г', "g"}, {u'д', "d"}, {u'ђ', "dj"}, {u'е', "e"}, {u'ж', "z"},
        {u'з', "z"}, {u'и', "i"}, {u'ј', "j"}, {u'к', "k"}, {u'л', "l"}, {u'љ', "lj"}, {u'м', "m"}, {u'н', "n"},
        {u'њ', "nj"}, {u'о', "o"}, {u'п', "p"}, {u'р', "r"}, {u'с', "s"}, {u'т', "t"}, {u'ћ', "c"}, {u'у', "u"},
        {u'ф', "f"}, {u'х', "h"}, {u'ц', "c"}, {u'ч', "c"}, {u'џ', "dz"}, {u'ш', "s"}, {u'đ', "dj"},
    };
    QString out;
    const QString lower = text.toLower().normalized(QString::NormalizationForm_D);
    out.reserve(lower.size());
    for (const QChar ch : lower) {
        if (ch.category() == QChar::Mark_NonSpacing)
            continue;       // kvačice i akcenti: č → c, š → s
        const auto it = cyr.constFind(ch);
        if (it != cyr.constEnd())
            out += *it;
        else
            out += ch;
    }
    return out;
}

AppCatalog::AppCatalog(QObject *parent) : QObject(parent)
{
    m_rescan.setSingleShot(true);
    m_rescan.setInterval(800);      // instalacija paketa menja mnogo fajlova odjednom
    connect(&m_rescan, &QTimer::timeout, this, [this] {
        scan();
        emit changed();
    });
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_rescan, qOverload<>(&QTimer::start));
    loadState();
    scan();
}

void AppCatalog::scan()
{
    const QStringList suffixes = i18n::desktopSuffixes();
    const QStringList desktops = qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(QLatin1Char(':'), Qt::SkipEmptyParts);
    const QStringList dirs = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);

    QList<App> apps;
    QSet<QString> seen;     // isti ID u ~/.local/share gazi sistemski
    for (const QString &dir : dirs) {
        if (QFileInfo(dir).isDir() && !m_watcher.directories().contains(dir))
            m_watcher.addPath(dir);
        const QStringList files = QDir(dir).entryList({QStringLiteral("*.desktop")}, QDir::Files);
        for (const QString &file : files) {
            const QString id = file.chopped(8);
            if (seen.contains(id))
                continue;
            seen.insert(id);

            QFile f(dir + QLatin1Char('/') + file);
            if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
                continue;
            QHash<QString, QString> keys;
            bool inMain = false;
            QTextStream in(&f);
            while (!in.atEnd()) {
                const QString line = in.readLine().trimmed();
                if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
                    continue;
                if (line.startsWith(QLatin1Char('['))) {
                    if (inMain)
                        break;
                    inMain = line == QLatin1String("[Desktop Entry]");
                    continue;
                }
                const int eq = line.indexOf(QLatin1Char('='));
                if (inMain && eq > 0)
                    keys.insert(line.left(eq).trimmed(), line.mid(eq + 1).trimmed());
            }
            if (keys.value(QStringLiteral("Type"), QStringLiteral("Application")) != QLatin1String("Application")
                || keys.value(QStringLiteral("Exec")).isEmpty()
                || keys.value(QStringLiteral("NoDisplay")) == QLatin1String("true")
                || keys.value(QStringLiteral("Hidden")) == QLatin1String("true"))
                continue;
            auto listed = [&](const QString &key) {
                const QStringList values = keys.value(key).split(QLatin1Char(';'), Qt::SkipEmptyParts);
                for (const QString &d : desktops)
                    if (values.contains(d))
                        return true;
                return false;
            };
            if ((keys.contains(QStringLiteral("OnlyShowIn")) && !listed(QStringLiteral("OnlyShowIn")))
                || listed(QStringLiteral("NotShowIn")))
                continue;
            auto localized = [&](const QString &key) {
                for (const QString &suffix : suffixes) {
                    const QString v = keys.value(QStringLiteral("%1[%2]").arg(key, suffix));
                    if (!v.isEmpty())
                        return i18n::desktopText(v);
                }
                return keys.value(key);
            };

            App app;
            app.id = id;
            app.path = f.fileName();
            app.name = localized(QStringLiteral("Name"));
            if (app.name.isEmpty())
                app.name = id;
            app.generic = localized(QStringLiteral("GenericName"));
            app.comment = localized(QStringLiteral("Comment"));
            if (app.comment.isEmpty())
                app.comment = app.generic;
            app.icon = keys.value(QStringLiteral("Icon"));
            app.exec = keys.value(QStringLiteral("Exec"));
            app.terminal = keys.value(QStringLiteral("Terminal")) == QLatin1String("true");
            app.category = QStringLiteral("other");
            const QStringList cats = keys.value(QStringLiteral("Categories")).split(QLatin1Char(';'), Qt::SkipEmptyParts);
            for (const Category &c : categoryTable()) {
                bool hit = false;
                for (const char *k : c.keys)
                    hit = hit || cats.contains(QLatin1String(k));
                if (hit) {
                    app.category = QString::fromLatin1(c.id);
                    break;
                }
            }
            app.haystackName = foldText(app.name);
            // i originalno (englesko) ime, da "files" nađe "Fajlovi"
            app.haystackRest = foldText(QStringList{keys.value(QStringLiteral("Name")), app.generic, app.comment,
                                                    localized(QStringLiteral("Keywords")),
                                                    keys.value(QStringLiteral("Keywords")),
                                                    app.exec.section(QLatin1Char(' '), 0, 0).section(QLatin1Char('/'), -1),
                                                    id}.join(QLatin1Char(' ')));
            apps << app;
        }
    }
    std::sort(apps.begin(), apps.end(), [](const App &a, const App &b) {
        return QString::localeAwareCompare(a.haystackName, b.haystackName) < 0;
    });
    m_apps = apps;
    ++m_revision;
    qCDebug(lcApps) << "Menu:" << m_apps.size() << "applications";
}

void AppCatalog::rescan()
{
    scan();
    emit changed();
}

QVariantMap AppCatalog::toMap(const App &app)
{
    return {{QStringLiteral("id"), app.id}, {QStringLiteral("name"), app.name},
            {QStringLiteral("comment"), app.comment}, {QStringLiteral("icon"), app.icon}};
}

QVariantList AppCatalog::categories() const
{
    QHash<QString, int> counts;
    bool anyLaunched = false;
    for (const App &app : m_apps) {
        ++counts[app.category];
        anyLaunched = anyLaunched || m_launches.value(app.id) > 0;
    }
    auto item = [](const QString &id, const QString &name, const QString &icon, int count) {
        return QVariantMap{{QStringLiteral("id"), id}, {QStringLiteral("name"), name},
                           {QStringLiteral("icon"), icon}, {QStringLiteral("count"), count}};
    };
    QVariantList out;
    out << item(QStringLiteral("all"), Tr::tr("All applications"),
                QStringLiteral("applications-all|view-app-grid|applications-other"), count());
    if (anyLaunched)
        out << item(QStringLiteral("frequent"), Tr::tr("Frequently used"),
                    QStringLiteral("starred|emblem-favorite|bookmarks"), 0);
    for (const Category &c : categoryTable()) {
        const QString id = QString::fromLatin1(c.id);
        if (counts.value(id) > 0)
            out << item(id, Tr::tr(c.name), QString::fromLatin1(c.icon), counts.value(id));
    }
    return out;
}

int AppCatalog::score(const App &app, const QStringList &words) const
{
    int total = 0;
    for (const QString &w : words) {
        int s = 0;
        if (app.haystackName.startsWith(w))
            s = 100;
        else if (app.haystackName.contains(QLatin1Char(' ') + w))
            s = 80;         // početak neke reči u imenu
        else if (app.haystackName.contains(w))
            s = 60;
        else if (app.haystackRest.contains(w))
            s = 30;
        if (s == 0)
            return 0;       // svaka reč upita mora da se nađe
        total += s;
    }
    return total + qMin(20, m_launches.value(app.id) * 2);     // češće korišćeni malo napred
}

QVariantList AppCatalog::search(const QString &query, const QString &category, int limit) const
{
    QVariantList out;
    const QStringList words = foldText(query).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (!words.isEmpty()) {
        QList<QPair<int, const App *>> hits;
        for (const App &app : m_apps) {
            const int s = score(app, words);
            if (s > 0)
                hits.append({s, &app});
        }
        std::stable_sort(hits.begin(), hits.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
        for (const auto &hit : hits) {
            if (out.size() >= limit)
                break;
            out << toMap(*hit.second);
        }
        return out;
    }
    if (category == QLatin1String("frequent")) {
        QList<const App *> used;
        for (const App &app : m_apps)
            if (m_launches.value(app.id) > 0)
                used << &app;
        std::stable_sort(used.begin(), used.end(), [this](const App *a, const App *b) {
            return m_launches.value(a->id) > m_launches.value(b->id);
        });
        for (const App *app : used.mid(0, qMin(limit, 24)))
            out << toMap(*app);
        return out;
    }
    for (const App &app : m_apps) {
        if (out.size() >= limit)
            break;
        if (category == QLatin1String("all") || category.isEmpty() || app.category == category)
            out << toMap(app);
    }
    return out;
}

bool AppCatalog::launch(const QString &id)
{
    for (const App &app : std::as_const(m_apps)) {
        if (app.id != id)
            continue;
        DesktopEntry entry;
        entry.id = app.id;
        entry.path = app.path;
        entry.name = app.name;
        entry.exec = app.exec;
        entry.terminal = app.terminal;
        entry.valid = true;
        if (!wp::launch(entry))
            return false;
        ++m_launches[id];
        ++m_revision;
        saveState();
        emit changed();
        return true;
    }
    return false;
}

void AppCatalog::loadState()
{
    const QVariantMap launches = State::instance().get(QStringLiteral("launches")).toMap();
    for (auto it = launches.begin(); it != launches.end(); ++it)
        m_launches.insert(it.key(), it.value().toInt());
}

void AppCatalog::saveState() const
{
    QVariantMap launches;
    for (auto it = m_launches.begin(); it != m_launches.end(); ++it)
        launches.insert(it.key(), it.value());
    State::instance().set(QStringLiteral("launches"), launches);
}

}  // namespace wp
