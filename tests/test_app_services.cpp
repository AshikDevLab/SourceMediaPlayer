#include "app/HotkeyStore.hpp"
#include "app/MprisController.hpp"
#include "app/SettingsStore.hpp"
#include "app/SingleInstanceGuard.hpp"
#include "engine/MpvController.hpp"
#include "library/PlaylistModel.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

#include <atomic>
#include <clocale>
#include <thread>

class TestAppServices : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        std::setlocale(LC_NUMERIC, "C");
    }

    void settingsPersistenceRoundTripAndClamping()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString iniPath = tempDir.path() + QStringLiteral("/settings.ini");

        {
            smp::SettingsStore store(iniPath);
            smp::MpvController mpv;
            smp::PlaylistModel playlist;

            store.applyTo(mpv, playlist);
            store.bindTo(mpv, playlist);

            mpv.setVolume(145.0);
            mpv.setMuted(true);
            mpv.setSpeed(1.5);
            mpv.setEqBand(0, 4.5);
            mpv.setEqBand(9, -3.0);
            mpv.setLoudnessNorm(true);
            mpv.setReplayGainMode(QStringLiteral("album"));
            mpv.setShaderPreset(QStringLiteral("cinema_sharpen"));
            mpv.setDeband(true);
            mpv.setSubScale(1.35);
            mpv.setSubPos(88);
            playlist.setRepeatMode(smp::PlaylistModel::RepeatAll);
            playlist.setShuffle(true);
            store.saveWindowSize(1440, 900);
        }

        {
            smp::SettingsStore reloaded(iniPath);
            smp::MpvController freshMpv;
            smp::PlaylistModel freshPlaylist;
            reloaded.applyTo(freshMpv, freshPlaylist);

            QCOMPARE(freshMpv.volume(), 145.0);
            QCOMPARE(freshMpv.muted(), true);
            QCOMPARE(freshMpv.speed(), 1.5);
            QCOMPARE(freshMpv.eqPreset(), QStringLiteral("custom"));
            QCOMPARE(freshMpv.eqBands().at(0).toDouble(), 4.5);
            QCOMPARE(freshMpv.eqBands().at(9).toDouble(), -3.0);
            QCOMPARE(freshMpv.loudnessNorm(), true);
            QCOMPARE(freshMpv.replayGainMode(), QStringLiteral("album"));
            QCOMPARE(freshMpv.shaderPreset(), QStringLiteral("cinema_sharpen"));
            QCOMPARE(freshMpv.deband(), true);
            QCOMPARE(freshMpv.subScale(), 1.35);
            QCOMPARE(freshMpv.subPos(), 88);
            QCOMPARE(freshPlaylist.repeatMode(), smp::PlaylistModel::RepeatAll);
            QCOMPARE(freshPlaylist.shuffle(), true);
            QCOMPARE(reloaded.windowWidth(), 1440);
            QCOMPARE(reloaded.windowHeight(), 900);
        }

        // Verify out-of-range INI tampering is clamped safely on load.
        {
            QSettings raw(iniPath, QSettings::IniFormat);
            raw.setValue(QStringLiteral("playback/volume"), 999.0);
            raw.setValue(QStringLiteral("playback/speed"), 0.01);
            raw.setValue(QStringLiteral("studio/replayGainMode"), QStringLiteral("bogus"));
            raw.setValue(QStringLiteral("window/width"), 100);
            raw.sync();

            smp::SettingsStore clamped(iniPath);
            QCOMPARE(clamped.volume(), 200.0);
            QCOMPARE(clamped.speed(), 0.25);
            QCOMPARE(clamped.replayGainMode(), QStringLiteral("no"));
            QCOMPARE(clamped.windowWidth(), 640);
        }
    }

    void singleInstanceIpcForwardsArgs()
    {
        const QString serverName = QStringLiteral("smp-test-ipc-%1")
                                       .arg(QCoreApplication::applicationPid());

        smp::SingleInstanceGuard primary(serverName);
        QVERIFY(primary.startPrimaryServer());
        QVERIFY(primary.isPrimary());

        QSignalSpy spy(&primary, &smp::SingleInstanceGuard::activationRequested);
        QVERIFY(spy.isValid());

        const QStringList args{QStringLiteral("/tmp/movie.mkv"), QStringLiteral("/tmp/track.flac")};
        std::atomic<bool> forwarded{false};
        std::thread clientThread([serverName, args, &forwarded]() {
            smp::SingleInstanceGuard secondary(serverName);
            forwarded.store(secondary.tryForwardToExisting(args));
        });

        QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 2000);
        clientThread.join();
        QVERIFY(forwarded.load());
        QCOMPARE(spy.takeFirst().at(0).toStringList(), args);
    }

    void mprisControllerSafeLifecycle()
    {
        smp::MpvController mpv;
        smp::PlaylistModel playlist;
        smp::MprisController mpris(&mpv, &playlist);

        mpv.setVolume(85.0);
        mpv.setSpeed(1.25);
        playlist.setShuffle(true);
        QVERIFY(mpris.serviceName().isEmpty() == !mpris.isActive());
    }

    void hotkeyStorePersistenceAndConflictCheck()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString iniPath = tempDir.path() + QStringLiteral("/hotkeys.ini");

        {
            smp::HotkeyStore store(iniPath);
            QCOMPARE(store.sequenceFor(QStringLiteral("playPause")), QStringLiteral("Space"));
            QCOMPARE(store.formatKeyEvent(Qt::Key_Control, Qt::ControlModifier), QString{});
            QCOMPARE(store.formatKeyEvent(Qt::Key_K, Qt::ControlModifier), QStringLiteral("Ctrl+K"));

            // Conflict against existing "fullscreen" ("F")
            const QString conflictErr = store.setBinding(QStringLiteral("playPause"), QStringLiteral("F"));
            QVERIFY(!conflictErr.isEmpty());
            QCOMPARE(store.sequenceFor(QStringLiteral("playPause")), QStringLiteral("Space"));

            // Invalid sequence rejected
            QVERIFY(!store.setBinding(QStringLiteral("playPause"), QString{}).isEmpty());

            // Valid rebind persists
            QCOMPARE(store.setBinding(QStringLiteral("playPause"), QStringLiteral("Ctrl+K")), QString{});
            QCOMPARE(store.sequenceFor(QStringLiteral("playPause")), QStringLiteral("Ctrl+K"));
        }

        {
            smp::HotkeyStore reloaded(iniPath);
            QCOMPARE(reloaded.sequenceFor(QStringLiteral("playPause")), QStringLiteral("Ctrl+K"));
            reloaded.resetDefaults();
            QCOMPARE(reloaded.sequenceFor(QStringLiteral("playPause")), QStringLiteral("Space"));
        }
    }

    void settingsCustomShaderAndApiKeyRoundTrip()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString iniPath = tempDir.path() + QStringLiteral("/settings.ini");
        const QString shaderPath = tempDir.path() + QStringLiteral("/custom.glsl");

        QFile shaderFile(shaderPath);
        QVERIFY(shaderFile.open(QIODevice::WriteOnly));
        shaderFile.write("//!HOOK MAIN\nvec4 hook() { return HOOKED_tex(HOOKED_pos); }\n");
        shaderFile.close();

        {
            smp::SettingsStore store(iniPath);
            smp::MpvController mpv;
            smp::PlaylistModel playlist;
            store.applyTo(mpv, playlist);
            store.bindTo(mpv, playlist);

            store.setOpenSubtitlesApiKey(QStringLiteral("test-api-key-123"));
            store.setThemeAccent(QStringLiteral("emerald"));
            store.setWheelAction(QStringLiteral("seek"));
            mpv.setCustomShaderPath(shaderPath);
            mpv.setAudioDevice(QStringLiteral("alsa/hdmi"));
            mpv.setAudioChannels(QStringLiteral("5.1"));
            mpv.setAudioPassthrough(true);
            mpv.setDeinterlace(true);
            mpv.setToneMapping(QStringLiteral("bt.2446a"));
            mpv.setHwdecMode(QStringLiteral("no"));
            mpv.setSubFont(QStringLiteral("serif"));
            mpv.setSubColor(QStringLiteral("#67E8F9"));
            mpv.setSubBorderSize(4.0);
            mpv.setSubBackOpacity(0.55);
        }

        {
            smp::SettingsStore reloaded(iniPath);
            smp::MpvController freshMpv;
            smp::PlaylistModel freshPlaylist;
            reloaded.applyTo(freshMpv, freshPlaylist);

            QCOMPARE(reloaded.openSubtitlesApiKey(), QStringLiteral("test-api-key-123"));
            QCOMPARE(reloaded.themeAccent(), QStringLiteral("emerald"));
            QCOMPARE(reloaded.wheelAction(), QStringLiteral("seek"));
            QCOMPARE(freshMpv.shaderPreset(), QStringLiteral("custom"));
            QCOMPARE(freshMpv.customShaderPath(), shaderPath);
            QCOMPARE(reloaded.audioDevice(), QStringLiteral("alsa/hdmi"));
            QCOMPARE(freshMpv.activeAudioDevice(), QStringLiteral("alsa/hdmi"));
            QCOMPARE(reloaded.audioChannels(), QStringLiteral("5.1"));
            QCOMPARE(freshMpv.audioChannels(), QStringLiteral("5.1"));
            QCOMPARE(reloaded.audioPassthrough(), true);
            QCOMPARE(freshMpv.audioPassthrough(), true);
            QCOMPARE(reloaded.deinterlace(), true);
            QCOMPARE(freshMpv.deinterlace(), true);
            QCOMPARE(reloaded.toneMapping(), QStringLiteral("bt.2446a"));
            QCOMPARE(freshMpv.toneMapping(), QStringLiteral("bt.2446a"));
            QCOMPARE(reloaded.hwdecMode(), QStringLiteral("no"));
            QCOMPARE(freshMpv.hwdecMode(), QStringLiteral("no"));
            QCOMPARE(reloaded.subFont(), QStringLiteral("serif"));
            QCOMPARE(freshMpv.subFont(), QStringLiteral("serif"));
            QCOMPARE(reloaded.subColor(), QStringLiteral("#67E8F9"));
            QCOMPARE(freshMpv.subColor(), QStringLiteral("#67E8F9"));
            QCOMPARE(reloaded.subBorderSize(), 4.0);
            QCOMPARE(freshMpv.subBorderSize(), 4.0);
            QCOMPARE(reloaded.subBackOpacity(), 0.55);
            QCOMPARE(freshMpv.subBackOpacity(), 0.55);
        }
    }
};

QTEST_MAIN(TestAppServices)
#include "test_app_services.moc"
