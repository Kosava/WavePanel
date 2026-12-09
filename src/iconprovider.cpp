#include "iconprovider.h"

#include "i18n.h"

#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QLoggingCategory>
#include <QPainter>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <utility>
#include <QColor>
#include <QStringList>

Q_LOGGING_CATEGORY(lcIcons, "wavepanel.icons")

namespace wp {

static bool themeInstalled(const QString &name)
{
    for (const QString &base : QIcon::themeSearchPaths())
        if (QFileInfo::exists(base + QLatin1Char('/') + name + QStringLiteral("/index.theme")))
            return true;
    return false;
}

void setupIconTheme(const QString &fromConfig)
{
    QStringList candidates;
    if (!fromConfig.isEmpty())
        candidates << fromConfig;
    // labwc/Openbox nemaju svoj "platform theme", pa čitamo ono što je podešeno za GTK
    const QString config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    for (const char *ver : {"gtk-4.0", "gtk-3.0"}) {
        QSettings ini(config + QLatin1Char('/') + QString::fromLatin1(ver) + QStringLiteral("/settings.ini"),
                      QSettings::IniFormat);
        const QString name = ini.value(QStringLiteral("Settings/gtk-icon-theme-name")).toString();
        if (!name.isEmpty())
            candidates << name;
    }
    const QString current = QIcon::themeName();
    if (!current.isEmpty() && current != QLatin1String("hicolor"))
        candidates << current;
    candidates << QStringLiteral("Papirus-Dark") << QStringLiteral("Papirus") << QStringLiteral("breeze-dark")
               << QStringLiteral("breeze") << QStringLiteral("Adwaita");
    for (const QString &name : std::as_const(candidates)) {
        if (themeInstalled(name)) {
            QIcon::setThemeName(name);
            qCInfo(lcIcons).noquote() << Tr::tr("Icon theme: %1").arg(name);
            break;
        }
    }
    QIcon::setFallbackThemeName(QStringLiteral("hicolor"));
}

static QIcon lookup(const QString &name)
{
    if (name.isEmpty())
        return {};
    if (name.startsWith(QLatin1Char('/')))
        return QFileInfo::exists(name) ? QIcon(name) : QIcon();
    QIcon icon = QIcon::fromTheme(name);
    if (!icon.isNull())
        return icon;
    // ikonice van teme: /usr/share/pixmaps i sl.
    for (const QString &dir : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation)) {
        for (const char *ext : {".svg", ".png", ".xpm"}) {
            const QString path = dir + QStringLiteral("/pixmaps/") + name + QString::fromLatin1(ext);
            if (QFileInfo::exists(path))
                return QIcon(path);
        }
    }
    return {};
}

QPixmap IconProvider::requestPixmap(const QString &rawId, QSize *size, const QSize &requestedSize)
{
    // id: "firefox|web-browser" (rezervna imena), opciono "?color=#rrggbb" za simboličke ikonice
    QString id = QUrl::fromPercentEncoding(rawId.toUtf8());
    QColor tint;
    const int q = id.indexOf(QLatin1String("?color="));
    if (q >= 0) {
        tint = QColor(id.mid(q + 7));
        id.truncate(q);
    }
    const QStringList names = id.split(QLatin1Char('|'), Qt::SkipEmptyParts);
    const int side = requestedSize.width() > 0 ? requestedSize.width() : 48;
    const QSize wanted(side, requestedSize.height() > 0 ? requestedSize.height() : side);
    QPixmap pixmap;
    for (const QString &name : names) {
        const QIcon icon = lookup(name.trimmed());
        if (!icon.isNull()) {
            pixmap = icon.pixmap(wanted);
            if (!pixmap.isNull())
                break;
        }
    }
    if (pixmap.isNull() && !tint.isValid()) {
        const QIcon fallback = QIcon::fromTheme(QStringLiteral("application-x-executable"));
        pixmap = fallback.isNull() ? QPixmap() : fallback.pixmap(wanted);
    }
    if (pixmap.isNull()) {      // bez ijedne teme: prazan, providan kvadrat umesto greške
        pixmap = QPixmap(wanted);
        pixmap.fill(Qt::transparent);
    } else if (tint.isValid()) {
        // Simbolička ikonica je jednobojan oblik: zadržimo oblik (alfa), zamenimo boju.
        QPainter painter(&pixmap);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(pixmap.rect(), tint);
    }
    if (size)
        *size = pixmap.size();
    return pixmap;
}

}  // namespace wp
