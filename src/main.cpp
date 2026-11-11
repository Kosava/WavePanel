// WavePanel (Qt) — modularni, temabilni panel za labwc/Openbox i ostale (Wayland i X11).
#include "app.h"
#include "platform/platform.h"
#include "wmsetup.h"
#include "settings.h"

#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QGuiApplication>
#include <QLoggingCategory>
#include <QTextStream>

#include <clocale>
#include <QCoreApplication>

using namespace wp;

static int remote(const char *method, const QVariantList &args = {})
{
    QTextStream err(stderr);
    QDBusInterface iface(QString::fromLatin1(kDBusService), QString::fromLatin1(kDBusPath),
                         QString::fromLatin1(kDBusInterface), QDBusConnection::sessionBus());
    if (!iface.isValid()) {
        err << "WavePanel nije pokrenut.\n";
        return 1;
    }
    const QDBusMessage reply = iface.callWithArgumentList(QDBus::Block, QString::fromLatin1(method), args);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        err << "Greška: " << reply.errorMessage() << "\n";
        return 1;
    }
    return 0;
}

int main(int argc, char *argv[])
{
    std::setlocale(LC_ALL, "");     // nazivi dana i meseci na jeziku sistema

    QStringList arguments;
    for (int i = 0; i < argc; ++i)
        arguments << QString::fromLocal8Bit(argv[i]);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("WavePanel — modularni panel za Wayland i X11"));
    const QCommandLineOption optConfig({QStringLiteral("c"), QStringLiteral("config")},
                                       QStringLiteral("Putanja do config.toml"), QStringLiteral("fajl"));
    const QCommandLineOption optTheme({QStringLiteral("t"), QStringLiteral("theme")},
        QStringLiteral("Tema (pregazi onu iz configa; ako panel već radi, promeni mu temu)"), QStringLiteral("ime"));
    const QCommandLineOption optWindowed(QStringLiteral("windowed"), QStringLiteral("Običan prozor, za probu tema i plugina"));
    const QCommandLineOption optReload(QStringLiteral("reload"), QStringLiteral("Reci pokrenutom panelu da ponovo učita config i temu"));
    const QCommandLineOption optQuit(QStringLiteral("quit"), QStringLiteral("Ugasi pokrenuti panel"));
    const QCommandLineOption optToggle(QStringLiteral("toggle-menu"), QStringLiteral("Otvori/zatvori meni (za prečicu na tastaturi)"));
    const QCommandLineOption optSetup(QStringLiteral("setup-labwc"), QStringLiteral("Upiši u rc.xml labwc-a da Super taster otvara meni"));
    const QCommandLineOption optSettings(QStringLiteral("settings"),
        QStringLiteral("Podešavanja i editor tema; opciono strana: panel | layout | plugins | themes"));
    const QCommandLineOption optList(QStringLiteral("list-themes"), QStringLiteral("Spisak dostupnih tema"));
    const QCommandLineOption optDebug({QStringLiteral("d"), QStringLiteral("debug")}, QStringLiteral("Detaljan ispis"));
    const QCommandLineOption optVersion({QStringLiteral("v"), QStringLiteral("version")}, QStringLiteral("Verzija"));
    const QCommandLineOption optHelp({QStringLiteral("h"), QStringLiteral("help")}, QStringLiteral("Ova pomoć"));
    parser.addOptions({optConfig, optTheme, optWindowed, optReload, optQuit, optToggle, optSetup, optSettings, optList, optDebug, optVersion, optHelp});

    QTextStream out(stdout), err(stderr);
    if (!parser.parse(arguments)) {
        err << parser.errorText() << "\n";
        return 2;
    }
    if (parser.isSet(optVersion)) {
        out << "WavePanel (Qt) " << WAVEPANEL_VERSION << "\n";
        return 0;
    }

    qSetMessagePattern(QStringLiteral("%{time HH:mm:ss} %{if-debug}DEBUG  %{endif}%{if-info}INFO   %{endif}"
                                      "%{if-warning}WARNING%{endif}%{if-critical}ERROR  %{endif}"
                                      "%{if-fatal}FATAL  %{endif} %{category}: %{message}"));
    QLoggingCategory::setFilterRules(parser.isSet(optDebug) ? QStringLiteral("wavepanel*.debug=true")
                                                            : QStringLiteral("wavepanel*.debug=false"));

    if (parser.isSet(optSettings))
        return runSettings(argc, argv, parser.value(optConfig), parser.positionalArguments().value(0));

    // Komande koje ne traže grafiku
    if (parser.isSet(optHelp) || parser.isSet(optList) || parser.isSet(optReload) || parser.isSet(optQuit)
        || parser.isSet(optToggle) || parser.isSet(optSetup)) {
        QCoreApplication core(argc, argv);
        if (parser.isSet(optHelp)) {
            out << parser.helpText();
            return 0;
        }
        if (parser.isSet(optReload))
            return remote("Reload");
        if (parser.isSet(optQuit))
            return remote("Quit");
        if (parser.isSet(optToggle))
            return remote("ToggleMenu");
        if (parser.isSet(optSetup)) {
            out << setupLabwcSuperKey(true) << "\n";
            return 0;
        }
        for (const ThemeInfo &t : Theme::list())
            out << QStringLiteral("%1  %2  %3%4\n")
                       .arg(t.name, -14).arg(t.title, -16)
                       .arg(t.dark ? QStringLiteral("tamna ") : QStringLiteral("svetla"),
                            t.user ? QStringLiteral("  (tvoja)") : QString());
        return 0;
    }

    platform::preInit(parser.isSet(optWindowed));
    QGuiApplication gui(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("wavepanel-qt"));
    QGuiApplication::setDesktopFileName(QStringLiteral("wavepanel-qt"));
    QGuiApplication::setQuitOnLastWindowClosed(false);

    // Jedan primerak po sesiji. Bez D-Bus-a panel i dalje radi, samo bez --reload/--quit.
    QDBusConnection bus = QDBusConnection::sessionBus();
    // --windowed je proba: sme da radi uz pravi panel i ne javlja se na D-Bus.
    const bool haveBus = bus.isConnected() && !parser.isSet(optWindowed);
    if (haveBus && bus.interface()->isServiceRegistered(QString::fromLatin1(kDBusService))) {
        if (parser.isSet(optTheme))
            return remote("SetTheme", {parser.value(optTheme)});
        err << "WavePanel već radi. Koristi --reload, --quit ili --theme IME.\n";
        return 1;
    }

    Options options;
    options.configPath = parser.value(optConfig);
    options.themeOverride = parser.value(optTheme);
    App app(options);
    if (haveBus) {
        new Adaptor(&app);
        bus.registerObject(QString::fromLatin1(kDBusPath), &app);
        bus.registerService(QString::fromLatin1(kDBusService));
    } else if (!parser.isSet(optWindowed)) {
        qWarning("Nema D-Bus sesije — --reload i --quit neće raditi");
    }
    if (!app.start()) {
        err << "Panel nije mogao da se napravi (vidi poruke iznad).\n";
        return 1;
    }
    return gui.exec();
}
