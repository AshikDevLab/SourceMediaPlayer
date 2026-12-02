#include "app/WindowController.hpp"
#include "engine/MpvController.hpp"
#include "engine/VideoSurface.hpp"
#include "library/HistoryStore.hpp"
#include "library/PlaylistModel.hpp"
#include "media/AlbumArtProvider.hpp"
#include "media/ClipExporter.hpp"
#include "media/ThumbnailProvider.hpp"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QGuiApplication>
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

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("SourceMediaPlayer — Cross-platform flagship media player"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption waylandOption(
        QStringLiteral("wayland"),
        QStringLiteral("Use native Wayland QPA backend instead of XWayland."));
    parser.addOption(waylandOption);
    parser.addPositionalArgument(
        QStringLiteral("media"),
        QStringLiteral("Optional media file path or URL to open on launch."),
        QStringLiteral("[media]"));
    parser.process(app);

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

    // Declare controller before engine so QML/VideoSurface/mpv_render_context
    // are destroyed before MpvController tears down mpv_handle.
    smp::MpvController mpvController;
    smp::PlaylistModel playlistModel;
    const QString dbPath =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/history.db");
    smp::HistoryStore historyStore(dbPath);
    smp::WindowController windowController;
    smp::ClipExporter clipExporter;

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
        {QStringLiteral("windowController"), QVariant::fromValue(&windowController)},
        {QStringLiteral("clipExporter"), QVariant::fromValue(&clipExporter)}
    });

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("SourceMediaPlayer"), QStringLiteral("Main"));

    const QStringList positionalArgs = parser.positionalArguments();
    if (!positionalArgs.isEmpty()) {
        playlistModel.openFromPath(positionalArgs.first());
    }

    return app.exec();
}
