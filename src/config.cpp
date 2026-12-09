#include "config.h"

#include "i18n.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QStandardPaths>

#include <sstream>
#include <toml++/toml.hpp>
#include <string_view>

Q_LOGGING_CATEGORY(lcConfig, "wavepanel.config")

namespace wp {

namespace paths {

QString configDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/wavepanel-qt");
}
QString configFile() { return configDir() + QStringLiteral("/config.toml"); }
QString userThemesDir() { return configDir() + QStringLiteral("/themes"); }
QString userPluginsDir() { return configDir() + QStringLiteral("/plugins"); }

QStringList themeDirs()
{
    QStringList dirs{userThemesDir()};
    const QStringList data = QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation);
    for (const QString &d : data)
        dirs << d + QStringLiteral("/wavepanel-qt/themes");
    const QString installed = QStringLiteral(WAVEPANEL_DATADIR "/themes");
    if (!dirs.contains(installed))
        dirs << installed;
    dirs << QStringLiteral(":/data/themes");
    return dirs;
}

}  // namespace paths

static QVariant toVariant(const toml::node &node)
{
    if (const auto *t = node.as_table()) {
        QVariantMap map;
        for (auto &&[key, value] : *t) {
            const std::string_view k = key.str();
            map.insert(QString::fromUtf8(k.data(), qsizetype(k.size())), toVariant(value));
        }
        return map;
    }
    if (const auto *a = node.as_array()) {
        QVariantList list;
        for (auto &&value : *a)
            list << toVariant(value);
        return list;
    }
    if (const auto *s = node.as_string())
        return QString::fromStdString(s->get());
    if (const auto *i = node.as_integer())
        return QVariant::fromValue<qlonglong>(i->get());
    if (const auto *f = node.as_floating_point())
        return f->get();
    if (const auto *b = node.as_boolean())
        return b->get();
    std::ostringstream ss;      // datumi i vremena → tekst
    if (const auto *d = node.as_date())
        ss << d->get();
    else if (const auto *t = node.as_time())
        ss << t->get();
    else if (const auto *dt = node.as_date_time())
        ss << dt->get();
    return QString::fromStdString(ss.str());
}

QVariantMap parseToml(const QByteArray &text, QString *error)
{
    try {
        const toml::table table = toml::parse(std::string_view(text.constData(), size_t(text.size())));
        return toVariant(table).toMap();
    } catch (const toml::parse_error &e) {
        if (error)
            *error = Tr::tr("line %1: %2")
                         .arg(e.source().begin.line)
                         .arg(QString::fromUtf8(e.description().data(), qsizetype(e.description().size())));
        return {};
    }
}

QVariantMap parseTomlFile(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = file.errorString();
        return {};
    }
    QString err;
    QVariantMap map = parseToml(file.readAll(), &err);
    if (!err.isEmpty() && error)
        *error = err;
    return map;
}

QVariantMap deepMerge(QVariantMap base, const QVariantMap &over)
{
    for (auto it = over.begin(); it != over.end(); ++it) {
        const QVariant current = base.value(it.key());
        if (current.typeId() == QMetaType::QVariantMap && it.value().typeId() == QMetaType::QVariantMap)
            base[it.key()] = deepMerge(current.toMap(), it.value().toMap());
        else
            base[it.key()] = it.value();
    }
    return base;
}

// ─── validacija ─────────────────────────────────────────────────────────────
// Pogrešna vrednost nikad ne sme da obori panel: vraćamo podrazumevanu i beležimo upozorenje.

static bool isNumber(const QVariant &v)
{
    return v.typeId() == QMetaType::LongLong || v.typeId() == QMetaType::Double
        || v.typeId() == QMetaType::Int;
}

static QString choice(const QVariantMap &map, const QString &key, const QStringList &allowed,
                      const QString &fallback, QStringList *warnings)
{
    if (!map.contains(key))
        return fallback;
    const QVariant v = map.value(key);
    if (v.typeId() == QMetaType::QString && allowed.contains(v.toString()))
        return v.toString();
    *warnings << Tr::tr("panel.%1: unknown value — using \"%2\" (allowed: %3)")
                     .arg(key, fallback, allowed.join(QStringLiteral(" | ")));
    return fallback;
}

static QStringList stringList(const QVariant &v, const QString &name, const QStringList &fallback,
                              QStringList *warnings)
{
    if (!v.isValid())
        return fallback;
    if (v.typeId() == QMetaType::QString) {
        *warnings << Tr::tr("%1 should be a list, e.g. [\"%2\"]").arg(name, v.toString());
        return {v.toString()};
    }
    if (v.typeId() != QMetaType::QVariantList) {
        *warnings << Tr::tr("%1 should be a list — using the default").arg(name);
        return fallback;
    }
    QStringList out;
    for (const QVariant &item : v.toList()) {
        if (item.typeId() == QMetaType::QString && !item.toString().isEmpty())
            out << item.toString();
        else
            *warnings << Tr::tr("%1: an item that is not text was skipped").arg(name);
    }
    return out;
}

bool Config::load(const QString &path, Config *out, QString *error)
{
    QString err;
    const QVariantMap data = parseTomlFile(path, &err);
    if (!err.isEmpty()) {
        if (error)
            *error = err;
        return false;
    }

    Config cfg;
    cfg.path = path;

    const QVariant theme = data.value(QStringLiteral("theme"));
    if (theme.typeId() == QMetaType::QString && !theme.toString().isEmpty())
        cfg.theme = theme.toString();
    else if (theme.isValid())
        cfg.warnings << Tr::tr("theme should be a theme name in quotes");

    const QVariant language = data.value(QStringLiteral("language"));
    if (language.typeId() == QMetaType::QString
        && (language.toString() == QLatin1String("auto") || i18n::codes().contains(language.toString())))
        cfg.language = language.toString();
    else if (language.isValid())
        cfg.warnings << Tr::tr("language: unknown language — using English (available: %1)")
                            .arg((QStringList{QStringLiteral("auto")} + i18n::codes()).join(QStringLiteral(" | ")));

    QVariantMap panel;
    const QVariant rawPanel = data.value(QStringLiteral("panel"));
    if (rawPanel.typeId() == QMetaType::QVariantMap)
        panel = rawPanel.toMap();
    else if (rawPanel.isValid())
        cfg.warnings << Tr::tr("[panel] should be a section — ignoring it");

    cfg.panel[QStringLiteral("position")] = choice(panel, QStringLiteral("position"),
        {QStringLiteral("bottom"), QStringLiteral("top"), QStringLiteral("left"), QStringLiteral("right")},
        QStringLiteral("bottom"), &cfg.warnings);
    cfg.panel[QStringLiteral("layer")] = choice(panel, QStringLiteral("layer"),
        {QStringLiteral("top"), QStringLiteral("bottom"), QStringLiteral("overlay")},
        QStringLiteral("top"), &cfg.warnings);
    cfg.panel[QStringLiteral("width")] = choice(panel, QStringLiteral("width"),
        {QStringLiteral("full"), QStringLiteral("auto")}, QStringLiteral("full"), &cfg.warnings);

    const QVariant exclusive = panel.value(QStringLiteral("exclusive"), true);
    if (exclusive.typeId() == QMetaType::Bool) {
        cfg.panel[QStringLiteral("exclusive")] = exclusive.toBool();
    } else {
        cfg.panel[QStringLiteral("exclusive")] = true;
        cfg.warnings << Tr::tr("panel.exclusive should be true or false");
    }

    const QVariant superKey = panel.value(QStringLiteral("super_key"), true);
    if (superKey.typeId() == QMetaType::Bool) {
        cfg.panel[QStringLiteral("super_key")] = superKey.toBool();
    } else {
        cfg.panel[QStringLiteral("super_key")] = true;
        cfg.warnings << Tr::tr("panel.super_key should be true or false");
    }

    const QVariant monitors = panel.value(QStringLiteral("monitors"), QStringLiteral("all"));
    if (monitors.typeId() == QMetaType::QString && monitors.toString() == QLatin1String("all"))
        cfg.panel[QStringLiteral("monitors")] = QStringList();      // prazno = svi
    else
        cfg.panel[QStringLiteral("monitors")] =
            stringList(monitors, QStringLiteral("panel.monitors"), {}, &cfg.warnings);

    if (panel.contains(QStringLiteral("icon_theme"))
        && panel.value(QStringLiteral("icon_theme")).typeId() == QMetaType::QString)
        cfg.panel[QStringLiteral("icon_theme")] = panel.value(QStringLiteral("icon_theme"));

    // geometrija koju inače određuje tema; ovde samo ako je korisnik pregazio
    struct Range { const char *key; int min; int max; };
    for (const Range &r : {Range{"height", 16, 200}, Range{"margin", 0, 200}, Range{"margin_side", 0, 2000},
                           Range{"spacing", 0, 100}, Range{"padding", 0, 200}, Range{"icon_size", 8, 128}}) {
        const QString key = QString::fromLatin1(r.key);
        if (!panel.contains(key))
            continue;
        const QVariant v = panel.value(key);
        if (!isNumber(v)) {
            cfg.warnings << Tr::tr("panel.%1 should be a number (without quotes and \"px\") — "
                                   "using the theme's value").arg(key);
            continue;
        }
        const int value = v.toInt();
        const int clamped = qBound(r.min, value, r.max);
        if (clamped != value)
            cfg.warnings << Tr::tr("panel.%1 = %2 is outside the range %3–%4 — using %5")
                                .arg(key).arg(value).arg(r.min).arg(r.max).arg(clamped);
        cfg.panel[key] = clamped;
    }

    QVariantMap layout;
    const QVariant rawLayout = data.value(QStringLiteral("layout"));
    if (rawLayout.typeId() == QMetaType::QVariantMap)
        layout = rawLayout.toMap();
    else if (rawLayout.isValid())
        cfg.warnings << Tr::tr("[layout] should be a section — using the default layout");
    const bool hasLayout = !layout.isEmpty();
    cfg.start = stringList(layout.value(QStringLiteral("start")), QStringLiteral("layout.start"),
                           hasLayout ? QStringList() : QStringList{QStringLiteral("launcher")}, &cfg.warnings);
    cfg.center = stringList(layout.value(QStringLiteral("center")), QStringLiteral("layout.center"), {},
                            &cfg.warnings);
    cfg.end = stringList(layout.value(QStringLiteral("end")), QStringLiteral("layout.end"),
                         hasLayout ? QStringList() : QStringList{QStringLiteral("clock")}, &cfg.warnings);

    const QVariant rawPlugins = data.value(QStringLiteral("plugins"));
    if (rawPlugins.typeId() == QMetaType::QVariantMap) {
        const QVariantMap plugins = rawPlugins.toMap();
        for (auto it = plugins.begin(); it != plugins.end(); ++it) {
            if (it.value().typeId() == QMetaType::QVariantMap)
                cfg.plugins.insert(it.key(), it.value());
            else
                cfg.warnings << Tr::tr("plugins.%1 should be a section — ignoring it").arg(it.key());
        }
    } else if (rawPlugins.isValid()) {
        cfg.warnings << Tr::tr("[plugins] should be a section — ignoring it");
    }

    *out = cfg;
    return true;
}

QVariantMap Config::pluginConfig(const QString &instance) const
{
    const QString base = instance.section(QLatin1Char('#'), 0, 0);
    QVariantMap result = plugins.value(base).toMap();
    if (instance != base)
        result = deepMerge(result, plugins.value(instance).toMap());
    return result;
}

void Config::ensureDefault(const QString &path)
{
    if (QFileInfo::exists(path))
        return;
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile source(QStringLiteral(":/data/config.toml"));
    QFile target(path);
    if (source.open(QIODevice::ReadOnly) && target.open(QIODevice::WriteOnly)) {
        target.write(source.readAll());
        qCInfo(lcConfig).noquote() << Tr::tr("Created the default config: %1").arg(path);
    }
}

bool Config::sameLayoutAs(const Config &o) const
{
    return panel == o.panel && start == o.start && center == o.center && end == o.end
        && plugins == o.plugins;
}

}  // namespace wp
