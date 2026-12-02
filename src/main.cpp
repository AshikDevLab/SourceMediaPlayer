#include "engine/MpvController.hpp"
#include "engine/VideoSurface.hpp"
#include "library/PlaylistModel.hpp"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QVariant>
#include <QtQml>

#include <clocale>

int main(int argc, char *argv[])
{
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

    // Declare controller before engine so QML/VideoSurface/mpv_render_context
    // are destroyed before MpvController tears down mpv_handle.
    smp::MpvController mpvController;
    smp::PlaylistModel playlistModel;

    QObject::connect(
        &playlistModel,
        &smp::PlaylistModel::playRequested,
        &mpvController,
        &smp::MpvController::openMedia);

    QQmlApplicationEngine engine;
    engine.setInitialProperties({
        {QStringLiteral("mpvController"), QVariant::fromValue(&mpvController)},
        {QStringLiteral("playlistModel"), QVariant::fromValue(&playlistModel)}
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
