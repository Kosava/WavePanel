// WavePanel (Qt) — modularni, temabilni panel za labwc/Openbox i ostale (Wayland i X11).
#include "app.h"
#include "config.h"
#include "i18n.h"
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

namespace {

// Opcije komandne linije. Opisi se prave tek kad je jezik učitan (za --help).
struct Cli {
    QCommandLineParser parser;
    QCommandLineOption config{{QStringLiteral("c"), QStringLiteral("config")}, {}, QStringLiteral("file")};
    QCommandLineOption theme{{QStringLiteral("t"), QStringLiteral("theme")}, {}, QStringLiteral("name")};
    QCommandLineOption windowed{QStringLiteral("windowed")};
    QCommandLineOption reload{QStringLiteral("reload")};
    QCommandLineOption quit{QStringLiteral("quit")};
    QCommandLineOption toggle{QStringLiteral("toggle-menu")};
    QCommandLineOption setup{QStringLiteral("setup-labwc")};
    QCommandLineOption settings{QStringLiteral("settings")};
    QCommandLineOption list{QStringLiteral("list-themes")};
    QCommandLineOption debug{{QStringLiteral("d"), QStringLiteral("debug")}};
    QCommandLineOption version{{QStringLiteral("v"), QStringLiteral("version")}};
    QCommandLineOption help{{QStringLiteral("h"), QStringLiteral("help")}};

    explicit Cli(bool describe)
    {
        if (describe) {
            parser.setApplicationDescription(Tr::tr("WavePanel — modular panel for Wayland and X11"));
            config.setDescription(Tr::tr("Path to config.toml"));
            config.setValueName(Tr::tr("file"));
            theme.setDescription(Tr::tr("Theme (overrides the one in the config; if the panel is already "
                                        "running, changes its theme)"));
            theme.setValueName(Tr::tr("name"));
            windowed.setDescription(Tr::tr("Ordinary window, for trying out themes and plugins"));
            reload.setDescription(Tr::tr("Tell the running panel to reload the config and theme"));
            quit.setDescription(Tr::tr("Quit the running panel"));
            toggle.setDescription(Tr::tr("Open/close the menu (for a keyboard shortcut)"));
            setup.setDescription(Tr::tr("Add a binding to labwc's rc.xml so the Super key opens the menu"));
            settings.setDescription(Tr::tr("Settings and theme editor; optional page: panel | layout | "
                                           "plugins | themes"));
            list.setDescription(Tr::tr("List available themes"));
            debug.setDescription(Tr::tr("Verbose output"));
            version.setDescription(Tr::tr("Version"));
            help.setDescription(Tr::tr("This help"));
        }
        parser.addOptions({config, theme, windowed, reload, quit, toggle, setup, settings, list, debug, version, help});
    }
};

int remote(const char *method, const QVariantList &args = {})
{
    QTextStream err(stderr);
    QDBusInterface iface(QString::fromLatin1(kDBusService), QString::fromLatin1(kDBusPath),
                         QString::fromLatin1(kDBusInterface), QDBusConnection::sessionBus());
    if (!iface.isValid()) {
        err << Tr::tr("WavePanel is not running.") << "\n";
        return 1;
    }
    const QDBusMessage reply = iface.callWithArgumentList(QDBus::Block, QString::fromLatin1(method), args);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        err << Tr::tr("Error: %1").arg(reply.errorMessage()) << "\n";
        return 1;
    }
    return 0;
}

}  // namespace

int main(int argc, char *argv[])
{
    std::setlocale(LC_ALL, "");

    QStringList arguments;
    for (int i = 0; i < argc; ++i)
        arguments << QString::fromLocal8Bit(argv[i]);

    Cli cli(false);
    QTextStream out(stdout), err(stderr);
    if (!cli.parser.parse(arguments)) {
        err << cli.parser.errorText() << "\n";
        return 2;
    }
    if (cli.parser.isSet(cli.version)) {
        out << "WavePanel (Qt) " << WAVEPANEL_VERSION << "\n";
        return 0;
    }

    qSetMessagePattern(QStringLiteral("%{time HH:mm:ss} %{if-debug}DEBUG  %{endif}%{if-info}INFO   %{endif}"
                                      "%{if-warning}WARNING%{endif}%{if-critical}ERROR  %{endif}"
                                      "%{if-fatal}FATAL  %{endif} %{category}: %{message}"));
    QLoggingCategory::setFilterRules(cli.parser.isSet(cli.debug) ? QStringLiteral("wavepanel*.debug=true")
                                                                 : QStringLiteral("wavepanel*.debug=false"));

    const QString configPath = cli.parser.value(cli.config).isEmpty() ? paths::configFile()
                                                                      : cli.parser.value(cli.config);
    if (cli.parser.isSet(cli.settings))
        return runSettings(argc, argv, cli.parser.value(cli.config), cli.parser.positionalArguments().value(0));

    // Komande koje ne traže grafiku
    if (cli.parser.isSet(cli.help) || cli.parser.isSet(cli.list) || cli.parser.isSet(cli.reload)
        || cli.parser.isSet(cli.quit) || cli.parser.isSet(cli.toggle) || cli.parser.isSet(cli.setup)) {
        QCoreApplication core(argc, argv);
        i18n::apply(i18n::configured(configPath));
        if (cli.parser.isSet(cli.help)) {
            Cli described(true);
            out << described.parser.helpText();
            return 0;
        }
        if (cli.parser.isSet(cli.reload))
            return remote("Reload");
        if (cli.parser.isSet(cli.quit))
            return remote("Quit");
        if (cli.parser.isSet(cli.toggle))
            return remote("ToggleMenu");
        if (cli.parser.isSet(cli.setup)) {
            out << setupLabwcSuperKey(true) << "\n";
            return 0;
        }
        for (const ThemeInfo &t : Theme::list())
            out << QStringLiteral("%1  %2  %3%4\n")
                       .arg(t.name, -14).arg(t.title, -16)
                       .arg(t.dark ? Tr::tr("dark ") : Tr::tr("light"),
                            t.user ? Tr::tr("  (yours)") : QString());
        return 0;
    }

    platform::preInit(cli.parser.isSet(cli.windowed));
    QGuiApplication gui(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("wavepanel-qt"));
    QGuiApplication::setDesktopFileName(QStringLiteral("wavepanel-qt"));
    QGuiApplication::setQuitOnLastWindowClosed(false);
    i18n::apply(i18n::configured(configPath));

    // Jedan primerak po sesiji. Bez D-Bus-a panel i dalje radi, samo bez --reload/--quit.
    QDBusConnection bus = QDBusConnection::sessionBus();
    // --windowed je proba: sme da radi uz pravi panel i ne javlja se na D-Bus.
    const bool haveBus = bus.isConnected() && !cli.parser.isSet(cli.windowed);
    auto alreadyRunning = [&] {
        if (cli.parser.isSet(cli.theme))
            return remote("SetTheme", {cli.parser.value(cli.theme)});
        err << Tr::tr("WavePanel is already running. Use --reload, --quit or --theme NAME.") << "\n";
        return 1;
    };
    if (haveBus && bus.interface()->isServiceRegistered(QString::fromLatin1(kDBusService)))
        return alreadyRunning();

    Options options;
    options.configPath = cli.parser.value(cli.config);
    options.themeOverride = cli.parser.value(cli.theme);
    App app(options);
    if (haveBus) {
        new Adaptor(&app);
        bus.registerObject(QString::fromLatin1(kDBusPath), &app);
        // Zauzimanje imena je jedina provera bez trke: dva panela pokrenuta u istom trenutku
        // oba prođu proveru iznad, ali ime dobija samo jedan.
        const QDBusReply<QDBusConnectionInterface::RegisterServiceReply> reply = bus.interface()->registerService(
            QString::fromLatin1(kDBusService), QDBusConnectionInterface::DontQueueService,
            QDBusConnectionInterface::DontAllowReplacement);
        if (reply.isValid() && reply.value() != QDBusConnectionInterface::ServiceRegistered) {
            bus.unregisterObject(QString::fromLatin1(kDBusPath));
            return alreadyRunning();
        }
    } else if (!cli.parser.isSet(cli.windowed)) {
        qWarning().noquote() << Tr::tr("No D-Bus session — --reload and --quit will not work");
    }
    if (!app.start()) {
        err << Tr::tr("The panel could not be created (see the messages above).") << "\n";
        return 1;
    }
    return gui.exec();
}
