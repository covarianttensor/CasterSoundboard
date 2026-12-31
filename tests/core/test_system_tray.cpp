#include <QTest>
#include <QSignalSpy>
#include <QImage>
#include <QSettings>
#include <QTemporaryDir>
#include "TestSettingsIsolation.h"
#include "SystemTrayController.h"

class TestSystemTray : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_settingsDir;

private slots:
    void initTestCase()
    {
        QVERIFY(m_settingsDir.isValid());
        isolateTestSettings(m_settingsDir.path());
    }

    void testImageArgb32BigEndianConversion()
    {
        QImage img(2, 1, QImage::Format_ARGB32);
        // Pixel (0, 0): alpha=0x80, red=0x11, green=0x22, blue=0x33
        img.setPixel(0, 0, qRgba(0x11, 0x22, 0x33, 0x80));
        // Pixel (1, 0): alpha=0xFF, red=0xAA, green=0xBB, blue=0xCC
        img.setPixel(1, 0, qRgba(0xAA, 0xBB, 0xCC, 0xFF));

        const QByteArray bytes = SystemTrayController::imageToArgb32BigEndian(img);
        QCOMPARE(bytes.size(), 8);
        QCOMPARE(static_cast<unsigned char>(bytes.at(0)), static_cast<unsigned char>(0x80));
        QCOMPARE(static_cast<unsigned char>(bytes.at(1)), static_cast<unsigned char>(0x11));
        QCOMPARE(static_cast<unsigned char>(bytes.at(2)), static_cast<unsigned char>(0x22));
        QCOMPARE(static_cast<unsigned char>(bytes.at(3)), static_cast<unsigned char>(0x33));
        QCOMPARE(static_cast<unsigned char>(bytes.at(4)), static_cast<unsigned char>(0xFF));
        QCOMPARE(static_cast<unsigned char>(bytes.at(5)), static_cast<unsigned char>(0xAA));
        QCOMPARE(static_cast<unsigned char>(bytes.at(6)), static_cast<unsigned char>(0xBB));
        QCOMPARE(static_cast<unsigned char>(bytes.at(7)), static_cast<unsigned char>(0xCC));

        QVERIFY(SystemTrayController::imageToArgb32BigEndian(QImage()).isEmpty());
    }

    void testCloseToTrayTruthTableAndSettings()
    {
        QSettings s(QStringLiteral("CasterSoundboard"), QStringLiteral("Desktop"));
        const QVariant prevTray = s.value(QStringLiteral("trayEnabled"));
        const QVariant prevClose = s.value(QStringLiteral("closeToTray"));
        s.remove(QStringLiteral("trayEnabled"));
        s.remove(QStringLiteral("closeToTray"));
        s.sync();

        SystemTrayController tray;
        QCOMPARE(tray.trayEnabled(), true);
        QCOMPARE(tray.closeToTray(), false);
        QCOMPARE(tray.isAvailable(), false);
        QCOMPARE(tray.shouldMinimizeToTray(), false);

        // Even with closeToTray enabled, never minimize if tray service is unavailable
        tray.setCloseToTray(true);
        QCOMPARE(tray.shouldMinimizeToTray(), false);

        // Available + trayEnabled + closeToTray -> true
        tray.setAvailableForTesting(true);
        QCOMPARE(tray.shouldMinimizeToTray(), true);

        // Disabling tray icon disables minimize-to-tray even when closeToTray is true
        tray.setTrayEnabled(false);
        QCOMPARE(tray.shouldMinimizeToTray(), false);

        tray.setTrayEnabled(true);
        QCOMPARE(tray.shouldMinimizeToTray(), true);

        // Headless initialization is a safe no-op
        tray.initialize(true);
        QCOMPARE(tray.isAvailable(), true); // test state unchanged since initialize(headless) didn't touch D-Bus

        // Restore original user desktop prefs
        if (prevTray.isValid()) s.setValue(QStringLiteral("trayEnabled"), prevTray);
        else s.remove(QStringLiteral("trayEnabled"));
        if (prevClose.isValid()) s.setValue(QStringLiteral("closeToTray"), prevClose);
        else s.remove(QStringLiteral("closeToTray"));
        s.sync();
    }

    void testMenuEventDispatch()
    {
        SystemTrayController tray;

        QSignalSpy activateSpy(&tray, &SystemTrayController::activateRequested);
        QSignalSpy stopAllSpy(&tray, &SystemTrayController::stopAllRequested);
        QSignalSpy duckingSpy(&tray, &SystemTrayController::toggleDuckingRequested);
        QSignalSpy muteSpy(&tray, &SystemTrayController::toggleMuteHotkeysRequested);
        QSignalSpy quitSpy(&tray, &SystemTrayController::quitRequested);

        tray.handleMenuEvent(SystemTrayController::MenuShowHide);
        tray.handleMenuEvent(SystemTrayController::MenuStopAll);
        tray.handleMenuEvent(SystemTrayController::MenuToggleDucking);
        tray.handleMenuEvent(SystemTrayController::MenuMuteHotkeys);
        tray.handleMenuEvent(SystemTrayController::MenuSeparator); // no-op
        tray.handleMenuEvent(SystemTrayController::MenuQuit);

        QCOMPARE(activateSpy.count(), 1);
        QCOMPARE(stopAllSpy.count(), 1);
        QCOMPARE(duckingSpy.count(), 1);
        QCOMPARE(muteSpy.count(), 1);
        QCOMPARE(quitSpy.count(), 1);
    }
};

QTEST_MAIN(TestSystemTray)
#include "test_system_tray.moc"
