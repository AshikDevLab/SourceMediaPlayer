#include "app/HotkeyStore.hpp"
#include "app/MprisController.hpp"
#include "app/SettingsStore.hpp"
#include "app/SingleInstanceGuard.hpp"
#include "app/WindowController.hpp"
#include "engine/MpvController.hpp"
#include "engine/VideoSurface.hpp"
#include "library/HistoryStore.hpp"
#include "library/LibraryStore.hpp"
#include "library/PlaylistModel.hpp"
#include "media/AlbumArtProvider.hpp"
#include "media/ClipExporter.hpp"
#include "media/MediaInspector.hpp"
#include "media/StreamInspector.hpp"
#include "media/SubtitleSearchService.hpp"
#include "media/ThumbnailProvider.hpp"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QStandardPaths>
#include <QVariant>
#include <QtQml>

#include <clocale>
#include <cstring>
#include <memory>

namespace {

void openPositionalMedia(smp::PlaylistModel &playlistModel, const QStringList &args)
{
    if (args.size() == 1) {
        playlistModel.openFromPath(args.first());
    } else if (args.size() > 1) {
        playlistModel.openMultiple(args);
    }
}

void raiseMainWindow(const QQmlApplicationEngine &engine)
{
    if (engine.rootObjects().isEmpty()) {
        return;
    }
    if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first())) {
        if (window->windowState() & Qt::WindowMinimized) {
            window->showNormal();
        }
        window->show();
        window->raise();
        window->requestActivate();
    }
}

} // namespace

int main(int argc, char *argv[])
{
#if defined(Q_OS_LINUX)
    bool forceWayland = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--wayland") == 0) {
            forceWayland = true;
            break;
        }
    }
    if (!forceWayland && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")
        && !qEnvironmentVariableIsEmpty("DISPLAY")) {
        // Default to XWayland/xcb on Linux desktops with DISPLAY so native
        // Always-on-Top (Pin / Mini-Player) works cleanly like VLC.
        qputenv("QT_QPA_PLATFORM", "xcb");
    }
#endif

    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QGuiApplication app(argc, argv);

    // libmpv requires C numeric locale ('.' decimal separator) after QGuiApplication init.
    std::setlocale(LC_NUMERIC, "C");

    QCoreApplication::setApplicationName(QStringLiteral(SMP_APP_NAME));
    QCoreApplication::setOrganizationName(QStringLiteral(SMP_ORG_NAME));
    QCoreApplication::setOrganizationDomain(QStringLiteral(SMP_ORG_DOMAIN));
    QCoreApplication::setApplicationVersion(QStringLiteral(SMP_APP_VERSION));
    QGuiApplication::setDesktopFileName(QStringLiteral(SMP_APP_ID));
    app.setWindowIcon(QIcon(QStringLiteral(":/qt/qml/SourceMediaPlayer/icons/app-icon.svg")));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("SourceMediaPlayer — Cross-platform flagship media player"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption waylandOption(
        QStringLiteral("wayland"),
        QStringLiteral("Use native Wayland QPA backend instead of XWayland."));
    const QCommandLineOption newInstanceOption(
        QStringLiteral("new-instance"),
        QStringLiteral("Launch a separate player window instead of reusing the running instance."));
    parser.addOption(waylandOption);
    parser.addOption(newInstanceOption);
    parser.addPositionalArgument(
        QStringLiteral("media"),
        QStringLiteral("Optional media files, folder, or URL to open on launch."),
        QStringLiteral("[media...]"));
    parser.process(app);

    const QStringList positionalArgs = parser.positionalArguments();

    std::unique_ptr<smp::SingleInstanceGuard> singleInstance;
    const bool useSingleInstance =
        !parser.isSet(newInstanceOption) && QGuiApplication::platformName() != QLatin1String("offscreen");
    if (useSingleInstance) {
        singleInstance = std::make_unique<smp::SingleInstanceGuard>(
            QStringLiteral("org.aisdevlab.SourceMediaPlayer.ipc"));
        if (singleInstance->tryForwardToExisting(positionalArgs)) {
            return 0;
        }
        (void)singleInstance->startPrimaryServer();
    }

    qmlRegisterType<smp::VideoSurface>("SourceMediaPlayer", 1, 0, "VideoSurface");
    qmlRegisterUncreatableType<smp::MpvController>(
        "SourceMediaPlayer",
        1,
        0,
        "MpvController",
        QStringLiteral("MpvController is owned by the application."));
    qmlRegisterUncreatableType<smp::PlaylistModel>(
        "SourceMediaPlayer",
        1,
        0,
        "PlaylistModel",
        QStringLiteral("PlaylistModel is owned by the application."));
    qmlRegisterUncreatableType<smp::HistoryStore>(
        "SourceMediaPlayer",
        1,
        0,
        "HistoryStore",
        QStringLiteral("HistoryStore is owned by the application."));
    qmlRegisterUncreatableType<smp::LibraryStore>(
        "SourceMediaPlayer",
        1,
        0,
        "LibraryStore",
        QStringLiteral("LibraryStore is owned by the application."));
    qmlRegisterUncreatableType<smp::WindowController>(
        "SourceMediaPlayer",
        1,
        0,
        "WindowController",
        QStringLiteral("WindowController is owned by the application."));
    qmlRegisterUncreatableType<smp::ClipExporter>(
        "SourceMediaPlayer",
        1,
        0,
        "ClipExporter",
        QStringLiteral("ClipExporter is owned by the application."));
    qmlRegisterUncreatableType<smp::SettingsStore>(
        "SourceMediaPlayer",
        1,
        0,
        "SettingsStore",
        QStringLiteral("SettingsStore is owned by the application."));
    qmlRegisterUncreatableType<smp::HotkeyStore>(
        "SourceMediaPlayer",
        1,
        0,
        "HotkeyStore",
        QStringLiteral("HotkeyStore is owned by the application."));
    qmlRegisterUncreatableType<smp::SubtitleSearchService>(
        "SourceMediaPlayer",
        1,
        0,
        "SubtitleSearchService",
        QStringLiteral("SubtitleSearchService is owned by the application."));
    qmlRegisterUncreatableType<smp::StreamInspector>(
        "SourceMediaPlayer",
        1,
        0,
        "StreamInspector",
        QStringLiteral("StreamInspector is owned by the application."));

    // Declare controllers before engine so QML/VideoSurface/mpv_render_context
    // and adaptors unwind before MpvController tears down mpv_handle.
    smp::MpvController mpvController;
    smp::PlaylistModel playlistModel;
    const QString dbPath =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/history.db");
    smp::HistoryStore historyStore(dbPath);
    const QString libraryDbPath =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/library.db");
    smp::LibraryStore libraryStore(libraryDbPath, [](const QString &filePath) {
        const smp::MediaMetadata meta = smp::MediaInspector::inspect(filePath);
        smp::LibraryProbeResult res;
        res.valid = meta.valid;
        res.durationSec = meta.durationSec;
        res.title = meta.title;
        res.artist = meta.artist;
        res.album = meta.album;
        res.codecTag = meta.audioCodec;
        return res;
    });
    if (!libraryStore.watchFolders().isEmpty()) {
        libraryStore.rescan();
    }
    smp::WindowController windowController;
    smp::ClipExporter clipExporter;
    smp::StreamInspector streamInspector;
    const QString initialYtDlp = smp::StreamInspector::resolveYtDlpBinary();
    if (!initialYtDlp.isEmpty()) {
        mpvController.setYtDlpPath(initialYtDlp);
    }
    QObject::connect(
        &streamInspector,
        &smp::StreamInspector::ytDlpUpdated,
        &mpvController,
        &smp::MpvController::setYtDlpPath);
    smp::SubtitleSearchService subtitleSearchService;
    smp::SettingsStore settingsStore;
    smp::HotkeyStore hotkeyStore;
    settingsStore.applyTo(mpvController, playlistModel);
    settingsStore.bindTo(mpvController, playlistModel);
    smp::MprisController mprisController(&mpvController, &playlistModel);

    QObject::connect(
        &playlistModel,
        &smp::PlaylistModel::playRequested,
        &mpvController,
        &smp::MpvController::openMedia);

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("thumbnails"), new smp::ThumbnailProvider());
    engine.addImageProvider(QStringLiteral("albumart"), new smp::AlbumArtProvider());
    engine.setInitialProperties({
        {QStringLiteral("mpvController"), QVariant::fromValue(&mpvController)},
        {QStringLiteral("playlistModel"), QVariant::fromValue(&playlistModel)},
        {QStringLiteral("historyStore"), QVariant::fromValue(&historyStore)},
        {QStringLiteral("libraryStore"), QVariant::fromValue(&libraryStore)},
        {QStringLiteral("windowController"), QVariant::fromValue(&windowController)},
        {QStringLiteral("clipExporter"), QVariant::fromValue(&clipExporter)},
        {QStringLiteral("settingsStore"), QVariant::fromValue(&settingsStore)},
        {QStringLiteral("hotkeyStore"), QVariant::fromValue(&hotkeyStore)},
        {QStringLiteral("streamInspector"), QVariant::fromValue(&streamInspector)},
        {QStringLiteral("subtitleSearchService"), QVariant::fromValue(&subtitleSearchService)}
    });

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("SourceMediaPlayer"), QStringLiteral("Main"));

    QObject::connect(&mprisController, &smp::MprisController::raiseRequested, &app, [&engine]() {
        raiseMainWindow(engine);
    });

    if (singleInstance) {
        QObject::connect(
            singleInstance.get(),
            &smp::SingleInstanceGuard::activationRequested,
            &app,
            [&engine, &playlistModel](const QStringList &incomingArgs) {
                raiseMainWindow(engine);
                openPositionalMedia(playlistModel, incomingArgs);
            });
    }

    openPositionalMedia(playlistModel, positionalArgs);

    return app.exec();
}
