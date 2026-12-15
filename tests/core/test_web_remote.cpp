#include <QTest>
#include <QSignalSpy>
#include <QTcpSocket>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include "WebRemoteController.h"
#include "SoundboardProjectController.h"
#include "AudioRoutingController.h"
#include "SoundboardTabModel.h"
#include "SoundboardGridModel.h"
#include "SoundTileController.h"
#include "PttController.h"

class TestWebRemote : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_settingsDir;

    static QByteArray sendHttpRequest(quint16 port, const QString &method, const QString &path,
                                      const QMap<QString, QString> &headers = QMap<QString, QString>())
    {
        QTcpSocket socket;
        socket.connectToHost("127.0.0.1", port);
        for (int i = 0; i < 200 && socket.state() != QTcpSocket::ConnectedState; ++i) {
            QTest::qWait(10);
        }
        if (socket.state() != QTcpSocket::ConnectedState) {
            return QByteArray();
        }

        QByteArray req = method.toUtf8() + " " + path.toUtf8() + " HTTP/1.1\r\n"
                         "Host: 127.0.0.1:" + QByteArray::number(port) + "\r\n";

        for (auto it = headers.constBegin(); it != headers.constEnd(); ++it) {
            req += it.key().toUtf8() + ": " + it.value().toUtf8() + "\r\n";
        }
        req += "\r\n";

        socket.write(req);

        QByteArray response;
        for (int i = 0; i < 200; ++i) {
            QTest::qWait(10);
            if (socket.bytesAvailable() > 0) {
                response += socket.readAll();
            }
            if (socket.state() == QTcpSocket::UnconnectedState && !response.isEmpty()) {
                break;
            }
        }

        return response;
    }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QVERIFY(m_settingsDir.isValid());
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, m_settingsDir.path());
        QSettings s("JupiterBroadcasting", "CasterSoundboard");
        s.setValue("web/port", 15052);
        s.setValue("web/bindAddress", "127.0.0.1");
        s.setValue("web/username", "testuser");
        s.setValue("web/password", "testpass");
        s.setValue("web/autoStart", false);
    }

    void init()
    {
        QSettings s("JupiterBroadcasting", "CasterSoundboard");
        s.remove("defaults");
        s.remove("startup");
        s.sync();
    }

    void cleanupTestCase()
    {
        QSettings s("JupiterBroadcasting", "CasterSoundboard");
        s.remove("web");
    }

    void testInitialState()
    {
        WebRemoteController web;
        QCOMPARE(web.isRunning(), false);
        QCOMPARE(web.port(), 15052);
        QCOMPARE(web.bindAddress(), QString("127.0.0.1"));
        QCOMPARE(web.username(), QString("testuser"));
        QCOMPARE(web.password(), QString("testpass"));
        QCOMPARE(web.autoStart(), false);
        QCOMPARE(web.connectedClients(), 0);
    }

    void testServerStartStop()
    {
        WebRemoteController web;
        QCOMPARE(web.startServer(), true);
        QCOMPARE(web.isRunning(), true);
        QCOMPARE(web.localUrl(), QString("http://localhost:15052"));

        web.stopServer();
        QCOMPARE(web.isRunning(), false);
    }

    void testAuthentication()
    {
        SoundboardProjectController project;
        WebRemoteController web;
        web.setProjectController(&project);
        QVERIFY(web.startServer());

        // 1. Request without auth header should be rejected with 401
        QByteArray resp1 = sendHttpRequest(15052, "GET", "/api/state");
        QVERIFY(resp1.startsWith("HTTP/1.1 401 Unauthorized"));
        QVERIFY(resp1.contains("WWW-Authenticate: Basic"));

        // 2. Request with wrong auth credentials should be rejected with 401
        QMap<QString, QString> badHeaders;
        badHeaders["Authorization"] = "Basic " + QByteArray("testuser:wrongpass").toBase64();
        QByteArray resp2 = sendHttpRequest(15052, "GET", "/api/state", badHeaders);
        QVERIFY(resp2.startsWith("HTTP/1.1 401 Unauthorized"));

        // 3. Request with correct credentials should return 200 OK and JSON
        QMap<QString, QString> goodHeaders;
        goodHeaders["Authorization"] = "Basic " + QByteArray("testuser:testpass").toBase64();
        QByteArray resp3 = sendHttpRequest(15052, "GET", "/api/state", goodHeaders);
        QVERIFY(resp3.startsWith("HTTP/1.1 200 OK"));
        QVERIFY(resp3.contains("application/json"));
        QVERIFY(resp3.contains("\"appName\":\"CasterSoundboard\""));

        web.stopServer();
    }

    void testStopAllAndDucking()
    {
        SoundboardProjectController project;
        WebRemoteController web;
        web.setProjectController(&project);
        QVERIFY(web.startServer());

        QMap<QString, QString> authHeaders;
        authHeaders["Authorization"] = "Basic " + QByteArray("testuser:testpass").toBase64();

        // 1. POST without X-Caster-Remote header should be rejected with 403 Forbidden
        QByteArray respNoCsrf = sendHttpRequest(15052, "POST", "/api/duck", authHeaders);
        QVERIFY(respNoCsrf.startsWith("HTTP/1.1 403 Forbidden"));

        // 2. POST with X-Caster-Remote header should toggle ducking
        QMap<QString, QString> validHeaders = authHeaders;
        validHeaders["X-Caster-Remote"] = "1";

        QCOMPARE(project.isDuckingActive(), false);
        QByteArray respDuck = sendHttpRequest(15052, "POST", "/api/duck", validHeaders);
        QVERIFY(respDuck.startsWith("HTTP/1.1 204 No Content"));
        QCOMPARE(project.isDuckingActive(), true);

        // 3. POST stopAll
        QByteArray respStop = sendHttpRequest(15052, "POST", "/api/stopAll", validHeaders);
        QVERIFY(respStop.startsWith("HTTP/1.1 204 No Content"));

        web.stopServer();
    }

    void testOptionsCorsPreflight()
    {
        WebRemoteController web;
        QVERIFY(web.startServer());

        // OPTIONS request should return 204 without requiring authentication
        QByteArray resp = sendHttpRequest(15052, "OPTIONS", "/api/stopAll");
        QVERIFY(resp.startsWith("HTTP/1.1 204 No Content"));
        QVERIFY(resp.contains("Access-Control-Allow-Origin: *"));
        QVERIFY(resp.contains("Access-Control-Allow-Methods: GET, POST, OPTIONS"));

        web.stopServer();
    }

    void testQueryStringAndAjaxSync()
    {
        SoundboardProjectController project;
        WebRemoteController web;
        web.setProjectController(&project);
        QVERIFY(web.startServer());

        QMap<QString, QString> authHeaders;
        authHeaders["Authorization"] = "Basic " + QByteArray("testuser:testpass").toBase64();

        // AJAX GET with cache-busting timestamp parameter
        QByteArray resp = sendHttpRequest(15052, "GET", "/api/state?_t=123456789", authHeaders);
        QVERIFY(resp.startsWith("HTTP/1.1 200 OK"));
        QVERIFY(resp.contains("Cache-Control: no-store"));
        QVERIFY(resp.contains("\"appName\":\"CasterSoundboard\""));

        web.stopServer();
    }

    void testDesktopAppChangesReflectInWebRemote()
    {
        SoundboardProjectController project;
        WebRemoteController web;
        web.setProjectController(&project);
        QVERIFY(web.startServer());

        // Recreate default project to test signal hookup after project initialization
        project.newProject();

        QMap<QString, QString> authHeaders;
        authHeaders["Authorization"] = "Basic " + QByteArray("testuser:testpass").toBase64();

        // Check initial state
        QByteArray resp1 = sendHttpRequest(15052, "GET", "/api/state", authHeaders);
        QVERIFY(resp1.startsWith("HTTP/1.1 200 OK"));
        QVERIFY(resp1.contains("Sound Set 1"));

        // Simulate user action in desktop app: rename tab, add tile, set properties
        project.tabModel()->renameTab(0, "Morning Show SFX");
        auto *grid = project.tabModel()->gridModelAt(0);
        QVERIFY(grid != nullptr);

        auto *tile = grid->appendTile();
        QVERIFY(tile != nullptr);
        tile->setDisplayName("Airhorn Drop");
        tile->setColor("#123456");

        // Fetch state via AJAX again and verify desktop changes reflected immediately
        QByteArray resp2 = sendHttpRequest(15052, "GET", "/api/state", authHeaders);
        QVERIFY(resp2.startsWith("HTTP/1.1 200 OK"));
        QVERIFY(resp2.contains("Morning Show SFX"));
        QVERIFY(resp2.contains("Airhorn Drop"));
        QVERIFY(resp2.contains("#123456"));

        web.stopServer();
    }

    void testPttStateReflectedInWebRemote()
    {
        SoundboardProjectController project;
        WebRemoteController web;
        web.setProjectController(&project);
        QVERIFY(web.startServer());

        project.newProject();

        QMap<QString, QString> authHeaders;
        authHeaders["Authorization"] = "Basic " + QByteArray("testuser:testpass").toBase64();

        // 1. Initial state: not transmitting
        QByteArray resp1 = sendHttpRequest(15052, "GET", "/api/state", authHeaders);
        QVERIFY(resp1.startsWith("HTTP/1.1 200 OK"));
        int jsonIdx1 = resp1.indexOf("\r\n\r\n") + 4;
        QJsonDocument doc1 = QJsonDocument::fromJson(resp1.mid(jsonIdx1));
        QVERIFY(!doc1.isNull());
        QCOMPARE(doc1.object().value("isPttActive").toBool(), false);

        // 2. Configure PTT profile pinned to Tab 0
        PttController *ptt = project.pttController();
        QVERIFY(ptt != nullptr);
        int profIdx = ptt->addProfile("PTT Profile");
        QVariantMap profData = ptt->getProfile(profIdx);
        profData["pinnedTabName"] = "Sound Set 1";
        profData["pttKey"] = "KEY_V";
        ptt->setProfile(profIdx, profData);

        // 3. Trigger test transmission on KEY_V
        ptt->testTriggerKey("KEY_V", 2000);
        QVERIFY(ptt->isTransmitting());

        // 4. Fetch state and verify PTT active
        QByteArray resp2 = sendHttpRequest(15052, "GET", "/api/state", authHeaders);
        QVERIFY(resp2.startsWith("HTTP/1.1 200 OK"));
        int jsonIdx2 = resp2.indexOf("\r\n\r\n") + 4;
        QJsonDocument doc2 = QJsonDocument::fromJson(resp2.mid(jsonIdx2));
        QVERIFY(!doc2.isNull());
        QCOMPARE(doc2.object().value("isPttActive").toBool(), true);
        QCOMPARE(doc2.object().value("activeTransmittingKey").toString(), QString("KEY_V"));
        QJsonArray txKeys = doc2.object().value("transmittingKeys").toArray();
        QCOMPARE(txKeys.size(), 1);
        QCOMPARE(txKeys.at(0).toString(), QString("KEY_V"));

        QJsonArray tabs = doc2.object().value("tabs").toArray();
        QVERIFY(!tabs.isEmpty());
        QCOMPARE(tabs.at(0).toObject().value("isTransmitting").toBool(), true);
        QCOMPARE(tabs.at(0).toObject().value("actionBadge").toString(), QString("PTT: V"));

        // 5. Stop transmission
        ptt->stopAll();
        QVERIFY(!ptt->isTransmitting());

        QByteArray resp3 = sendHttpRequest(15052, "GET", "/api/state", authHeaders);
        int jsonIdx3 = resp3.indexOf("\r\n\r\n") + 4;
        QJsonDocument doc3 = QJsonDocument::fromJson(resp3.mid(jsonIdx3));
        QCOMPARE(doc3.object().value("isPttActive").toBool(), false);
        QCOMPARE(doc3.object().value("activeTransmittingKey").toString(), QString());
        QCOMPARE(doc3.object().value("transmittingKeys").toArray().size(), 0);

        web.stopServer();
    }

    void testMixerEndpoints()
    {
        SoundboardProjectController project;
        AudioRoutingController routing;
        WebRemoteController web;
        web.setProjectController(&project);
        web.setAudioRoutingController(&routing);
        QVERIFY(web.startServer());

        QMap<QString, QString> authHeaders;
        authHeaders["Authorization"] = "Basic " + QByteArray("testuser:testpass").toBase64();
        QMap<QString, QString> postHeaders = authHeaders;
        postHeaders["X-Caster-Remote"] = "1";

        // 1. State JSON includes mixer fields
        {
            QByteArray resp = sendHttpRequest(15052, "GET", "/api/state", authHeaders);
            QVERIFY(resp.startsWith("HTTP/1.1 200 OK"));
            int jsonIdx = resp.indexOf("\r\n\r\n") + 4;
            QJsonDocument doc = QJsonDocument::fromJson(resp.mid(jsonIdx));
            QVERIFY(doc.isObject());
            QJsonObject obj = doc.object();
            QVERIFY(obj.contains("isSfxMuted"));
            QVERIFY(obj.contains("isRoutingActive"));
            QVERIFY(obj.contains("mixer"));
            QJsonObject mixer = obj.value("mixer").toObject();
            QVERIFY(mixer.contains("mic"));
            QVERIFY(mixer.contains("sfx"));
            QVERIFY(mixer.contains("monitor"));
        }

        // 2. Direct SFX mute + volume
        routing.setRoutingActiveForTesting(false);
        QVERIFY(!project.isSfxMuted());
        QVERIFY(sendHttpRequest(15052, "POST", "/api/mixer/sfx/mute", postHeaders).startsWith("HTTP/1.1 204 No Content"));
        QVERIFY(project.isSfxMuted());
        QVERIFY(sendHttpRequest(15052, "POST", "/api/mixer/sfx/volume/65", postHeaders).startsWith("HTTP/1.1 204 No Content"));
        QCOMPARE(project.masterVolume(), 0.65);

        // 3. MIC and MON channels
        routing.setMicPassthroughMuted(false);
        routing.setMonitorMuted(false);
        routing.setSfxToMicMuted(false);
        QVERIFY(sendHttpRequest(15052, "POST", "/api/mixer/mic/mute", postHeaders).startsWith("HTTP/1.1 204 No Content"));
        QVERIFY(routing.micPassthroughMuted());
        QVERIFY(sendHttpRequest(15052, "POST", "/api/mixer/mic/volume/125", postHeaders).startsWith("HTTP/1.1 204 No Content"));
        QCOMPARE(routing.micMixVolume(), 1.25);

        QVERIFY(sendHttpRequest(15052, "POST", "/api/mixer/monitor/mute", postHeaders).startsWith("HTTP/1.1 204 No Content"));
        QVERIFY(routing.monitorMuted());
        QVERIFY(sendHttpRequest(15052, "POST", "/api/mixer/monitor/volume/80", postHeaders).startsWith("HTTP/1.1 204 No Content"));
        QCOMPARE(routing.monitorVolume(), 0.8);

        // 4. Virtual-mic SFX mode when routing active
        routing.setRoutingActiveForTesting(true);
        QVERIFY(sendHttpRequest(15052, "POST", "/api/mixer/sfx/mute", postHeaders).startsWith("HTTP/1.1 204 No Content"));
        QVERIFY(routing.sfxToMicMuted());
        QVERIFY(sendHttpRequest(15052, "POST", "/api/mixer/sfx/volume/135", postHeaders).startsWith("HTTP/1.1 204 No Content"));
        QCOMPARE(routing.sfxToMicVolume(), 1.35);
        routing.setRoutingActiveForTesting(false);

        // 5. Invalid channel / non-numeric volume
        QVERIFY(sendHttpRequest(15052, "POST", "/api/mixer/bogus/mute", postHeaders).startsWith("HTTP/1.1 404 Not Found"));
        QVERIFY(sendHttpRequest(15052, "POST", "/api/mixer/mic/volume/abc", postHeaders).startsWith("HTTP/1.1 400 Bad Request"));

        web.stopServer();
    }

    void testAutoDuckingStateReflectedInWebRemote()
    {
        SoundboardProjectController project;
        WebRemoteController web;
        web.setProjectController(&project);
        QVERIFY(web.startServer());

        QMap<QString, QString> authHeaders;
        authHeaders["Authorization"] = "Basic " + QByteArray("testuser:testpass").toBase64();

        auto fetchJson = [&]() -> QJsonObject {
            QByteArray resp = sendHttpRequest(15052, "GET", "/api/state", authHeaders);
            if (!resp.startsWith("HTTP/1.1 200 OK")) return QJsonObject();
            int jsonIdx = resp.indexOf("\r\n\r\n") + 4;
            QJsonDocument doc = QJsonDocument::fromJson(resp.mid(jsonIdx));
            return doc.object();
        };

        // 1. Initial state
        QJsonObject obj1 = fetchJson();
        QVERIFY(!obj1.isEmpty());
        QCOMPARE(obj1.value("autoDuckEnabled").toBool(true), false);
        QCOMPARE(obj1.value("isAutoDuckingActive").toBool(true), false);
        QCOMPARE(obj1.value("isEffectiveDuckingActive").toBool(true), false);

        // 2. Enable voice auto-ducking (armed, not yet triggered)
        project.setAutoDuckEnabled(true);
        QJsonObject obj2 = fetchJson();
        QCOMPARE(obj2.value("autoDuckEnabled").toBool(false), true);
        QCOMPARE(obj2.value("isAutoDuckingActive").toBool(true), false);
        QCOMPARE(obj2.value("isEffectiveDuckingActive").toBool(true), false);

        // 3. Trigger voice auto-ducking with mic level above threshold
        project.processVoiceLevelDb(-10.0, 33);
        QJsonObject obj3 = fetchJson();
        QCOMPARE(obj3.value("isAutoDuckingActive").toBool(false), true);
        QCOMPARE(obj3.value("isEffectiveDuckingActive").toBool(false), true);
        QCOMPARE(obj3.value("isDuckingActive").toBool(true), false);

        // 4. Drop voice level below threshold past hold timeout to release
        project.processVoiceLevelDb(-80.0, 1000);
        QJsonObject obj4 = fetchJson();
        QCOMPARE(obj4.value("isAutoDuckingActive").toBool(true), false);
        QCOMPARE(obj4.value("isEffectiveDuckingActive").toBool(true), false);

        web.stopServer();
    }
};

QTEST_MAIN(TestWebRemote)
#include "test_web_remote.moc"

