#include "Application.h"
#include "musictagsettings.h"

#include <KAboutData>
#include <KCrash>
#include <KLocalizedContext>
#include <KLocalizedString>
#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QtQml/qqml.h>
#include <QUrl>

using namespace Qt::Literals::StringLiterals;

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    KLocalizedString::setApplicationDomain("musictag");
    QCoreApplication::setOrganizationName(u"KDE"_s);
    QCoreApplication::setOrganizationDomain(u"kde.org"_s);

    KAboutData aboutData(u"musictag"_s,
                         i18n("MusicTag"),
                         u"2.0.4"_s,
                         i18n("Audio file tag editor"),
                         KAboutLicense::GPL_V3,
                         i18n("© 2026 FarPrince"));
    aboutData.setHomepage(u"https://github.com/FarPrince/MusicTag"_s);
    aboutData.addAuthor(i18n("FarPrince"), QString(), QString(),
                        u"https://github.com/FarPrince"_s);
    aboutData.setDesktopFileName(u"org.kde.musictag"_s);
    KAboutData::setApplicationData(aboutData);
    KCrash::initialize();

    // Wayland app_id -> KWin matches the window to org.kde.musictag.desktop for the task
    // manager icon and grouping. (KAboutData::setDesktopFileName already does this; set it
    // explicitly too so it does not depend on call order.)
    QGuiApplication::setDesktopFileName(u"org.kde.musictag"_s);
    QApplication::setWindowIcon(QIcon::fromTheme(u"org.kde.musictag"_s));

    QCommandLineParser parser;
    aboutData.setupCommandLine(&parser);
    parser.addPositionalArgument(u"folder"_s, i18n("Folder to open on startup"));
    parser.process(app);
    aboutData.processCommandLine(&parser);

    auto *musicTag = new MusicTag::Application(&app);
    qmlRegisterSingletonInstance("org.kde.musictag", 1, 0, "App", musicTag);
    qmlRegisterSingletonInstance("org.kde.musictag", 1, 0, "Config", MusicTag::MusicTagSettings::self());

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextObject(new KLocalizedContext(&engine));
    engine.loadFromModule("org.kde.musictag", u"Main"_s);
    if (engine.rootObjects().isEmpty()) {
        qCritical("musictag: failed to load the QML scene");
        return 1;
    }

    musicTag->startHelper();
    const QStringList args = parser.positionalArguments();
    if (!args.isEmpty())
        musicTag->openFolder(QUrl::fromLocalFile(args.first()));
    else if (const QString last = MusicTag::MusicTagSettings::lastFolder(); !last.isEmpty())
        musicTag->openFolder(QUrl::fromLocalFile(last));

    return app.exec();
}
