#include <QTest>
#include <QSignalSpy>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTcpSocket>

#include "McpServerController.h"
#include "SoundboardProjectController.h"
#include "AudioRoutingController.h"
#include "SoundboardTabModel.h"
#include "SoundboardGridModel.h"
#include "SoundTileController.h"

class TestMcpServer : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_settingsDir;

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QVERIFY(m_settingsDir.isValid());
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, m_settingsDir.path());
        m_project = new SoundboardProjectController(this);
        m_routing = new AudioRoutingController(this);
        m_mcp = new McpServerController(this);

        m_mcp->setProjectController(m_project);
        m_mcp->setAudioRoutingController(m_routing);
        m_mcp->setPort(5060); // Use 5060 for testing to avoid conflicts

        // Populate sample sound tab
        m_project->newProject();
        m_project->tabModel()->renameTab(0, "Main SFX");

        auto *grid = m_project->tabModel()->gridModelAt(0);
        QVERIFY(grid != nullptr);
        auto *tile0 = grid->appendTile();
        QVERIFY(tile0 != nullptr);
        tile0->setDisplayName("Test Chime");
        tile0->setFilePath("tests/cues/test_loop_chime.wav");

        // Add a second tab
        auto *grid2 = m_project->tabModel()->addTab("Background Ambience");
        QVERIFY(grid2 != nullptr);
        QCOMPARE(m_project->tabModel()->count(), 2);
    }

    void cleanupTestCase()
    {
        if (m_mcp) {
            m_mcp->stopServer();
        }
    }

    void testServerStartStop()
    {
        QVERIFY(!m_mcp->isRunning());
        QSignalSpy runSpy(m_mcp, &McpServerController::runningChanged);

        bool started = m_mcp->startServer();
        QVERIFY(started);
        QVERIFY(m_mcp->isRunning());
        QCOMPARE(runSpy.count(), 1);

        m_mcp->stopServer();
        QVERIFY(!m_mcp->isRunning());
        QCOMPARE(runSpy.count(), 2);
    }

    void testInitializeRpc()
    {
        QJsonObject req;
        req["jsonrpc"] = "2.0";
        req["id"] = 1;
        req["method"] = "initialize";
        req["params"] = QJsonObject();

        QJsonObject res = m_mcp->handleJsonRpc(req);
        QCOMPARE(res["jsonrpc"].toString(), QString("2.0"));
        QCOMPARE(res["id"].toInt(), 1);
        QVERIFY(res.contains("result"));

        QJsonObject result = res["result"].toObject();
        QCOMPARE(result["protocolVersion"].toString(), QString("2024-11-05"));
        QVERIFY(result.contains("capabilities"));
        QCOMPARE(result["serverInfo"].toObject()["name"].toString(), QString("caster-soundboard"));
    }

    void testToolsListRpc()
    {
        QJsonObject req;
        req["jsonrpc"] = "2.0";
        req["id"] = 2;
        req["method"] = "tools/list";

        QJsonObject res = m_mcp->handleJsonRpc(req);
        QVERIFY(res.contains("result"));
        QJsonObject result = res["result"].toObject();
        QVERIFY(result.contains("tools"));

        QJsonArray tools = result["tools"].toArray();
        QVERIFY(tools.size() >= 9);

        QStringList expectedTools = {
            "caster_get_state",
            "caster_trigger_sound",
            "caster_stop_all",
            "caster_set_ducking",
            "caster_switch_tab",
            "caster_set_volume",
            "caster_get_audio_routing",
            "caster_set_mixer",
            "caster_set_normalization"
        };

        QStringList actualTools;
        for (const auto &val : tools) {
            actualTools << val.toObject()["name"].toString();
        }

        for (const auto &expected : expectedTools) {
            QVERIFY2(actualTools.contains(expected), qPrintable(QString("Missing tool: %1").arg(expected)));
        }
    }

    void testCallGetState()
    {
        QJsonObject req;
        req["jsonrpc"] = "2.0";
        req["id"] = 3;
        req["method"] = "tools/call";
        QJsonObject params;
        params["name"] = "caster_get_state";
        params["arguments"] = QJsonObject();
        req["params"] = params;

        QJsonObject res = m_mcp->handleJsonRpc(req);
        QVERIFY(res.contains("result"));
        QJsonObject result = res["result"].toObject();
        QVERIFY(!result["isError"].toBool());

        QJsonArray content = result["content"].toArray();
        QCOMPARE(content.size(), 1);
        QString text = content.first().toObject()["text"].toString();

        QJsonDocument parsedState = QJsonDocument::fromJson(text.toUtf8());
        QVERIFY(parsedState.isObject());
        const QJsonObject stateObj = parsedState.object();
        QCOMPARE(stateObj["appName"].toString(), QString("CasterSoundboard"));
        QVERIFY(stateObj.contains("isSfxMuted"));
        QVERIFY(stateObj.contains("autoNormalizeEnabled"));
        QVERIFY(stateObj.contains("targetLufs"));
        QVERIFY(stateObj.contains("loudnessAnalyzingCount"));
        QVERIFY(stateObj.contains("sharedHotkeyMode"));
        QVERIFY(stateObj.contains("tabs"));
        QCOMPARE(stateObj["tabs"].toArray().size(), 2);

        const QJsonArray firstTabTiles = stateObj["tabs"].toArray().first().toObject()["tiles"].toArray();
        QVERIFY(!firstTabTiles.isEmpty());
        QVERIFY(firstTabTiles.first().toObject().contains("hasMeasuredLufs"));
    }

    void testCallTriggerSound()
    {
        QJsonObject req;
        req["jsonrpc"] = "2.0";
        req["id"] = 4;
        req["method"] = "tools/call";
        QJsonObject params;
        params["name"] = "caster_trigger_sound";
        QJsonObject args;
        args["soundName"] = "Test Chime";
        params["arguments"] = args;
        req["params"] = params;

        QJsonObject res = m_mcp->handleJsonRpc(req);
        QVERIFY(res.contains("result"));
        QJsonObject result = res["result"].toObject();
        QVERIFY(!result["isError"].toBool());

        QString text = result["content"].toArray().first().toObject()["text"].toString();
        QVERIFY(text.contains("Test Chime"));
    }

    void testCallStopAll()
    {
        QJsonObject req;
        req["jsonrpc"] = "2.0";
        req["id"] = 5;
        req["method"] = "tools/call";
        QJsonObject params;
        params["name"] = "caster_stop_all";
        params["arguments"] = QJsonObject();
        req["params"] = params;

        QJsonObject res = m_mcp->handleJsonRpc(req);
        QVERIFY(res.contains("result"));
        QJsonObject result = res["result"].toObject();
        QVERIFY(!result["isError"].toBool());
        QString text = result["content"].toArray().first().toObject()["text"].toString();
        QVERIFY(text.contains("Stop All executed"));
    }

    void testCallSetDucking()
    {
        QJsonObject req;
        req["jsonrpc"] = "2.0";
        req["id"] = 6;
        req["method"] = "tools/call";
        QJsonObject params;
        params["name"] = "caster_set_ducking";
        QJsonObject args;
        args["enabled"] = true;
        args["duckingRatio"] = 0.35;
        params["arguments"] = args;
        req["params"] = params;

        QJsonObject res = m_mcp->handleJsonRpc(req);
        QVERIFY(res.contains("result"));
        QJsonObject result = res["result"].toObject();
        QVERIFY(!result["isError"].toBool());

        QVERIFY(m_project->isDuckingActive());
        QCOMPARE(m_project->duckingVolumeRatio(), 0.35);

        // Turn ducking off
        args["enabled"] = false;
        params["arguments"] = args;
        req["params"] = params;
        m_mcp->handleJsonRpc(req);
        QVERIFY(!m_project->isDuckingActive());
    }

    void testCallSwitchTab()
    {
        QJsonObject req;
        req["jsonrpc"] = "2.0";
        req["id"] = 7;
        req["method"] = "tools/call";
        QJsonObject params;
        params["name"] = "caster_switch_tab";
        QJsonObject args;
        args["tabName"] = "Background Ambience";
        params["arguments"] = args;
        req["params"] = params;

        QJsonObject res = m_mcp->handleJsonRpc(req);
        QVERIFY(res.contains("result"));
        QJsonObject result = res["result"].toObject();
        QVERIFY(!result["isError"].toBool());

        QCOMPARE(m_project->tabModel()->currentIndex(), 1);

        // Switch back by index
        args.remove("tabName");
        args["tabIndex"] = 0;
        params["arguments"] = args;
        req["params"] = params;
        m_mcp->handleJsonRpc(req);
        QCOMPARE(m_project->tabModel()->currentIndex(), 0);
    }

    void testCallSetVolume()
    {
        QJsonObject req;
        req["jsonrpc"] = "2.0";
        req["id"] = 8;
        req["method"] = "tools/call";
        QJsonObject params;
        params["name"] = "caster_set_volume";
        QJsonObject args;
        args["masterVolume"] = 0.72;
        params["arguments"] = args;
        req["params"] = params;

        QJsonObject res = m_mcp->handleJsonRpc(req);
        QVERIFY(res.contains("result"));
        QJsonObject result = res["result"].toObject();
        QVERIFY(!result["isError"].toBool());

        QCOMPARE(m_project->masterVolume(), 0.72);
    }

    void testCallAudioRouting()
    {
        QJsonObject req;
        req["jsonrpc"] = "2.0";
        req["id"] = 9;
        req["method"] = "tools/call";
        QJsonObject params;
        params["name"] = "caster_get_audio_routing";
        params["arguments"] = QJsonObject();
        req["params"] = params;

        QJsonObject res = m_mcp->handleJsonRpc(req);
        QVERIFY(res.contains("result"));
        QJsonObject result = res["result"].toObject();
        QVERIFY(!result["isError"].toBool());

        QString text = result["content"].toArray().first().toObject()["text"].toString();
        QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8());
        QVERIFY(doc.isObject());
        const QJsonObject routingObj = doc.object();
        QVERIFY(routingObj.contains("virtualMicName"));
        QVERIFY(routingObj.contains("micMixVolume"));
        QVERIFY(routingObj.contains("micPassthroughMuted"));
        QVERIFY(routingObj.contains("sfxToMicVolume"));
        QVERIFY(routingObj.contains("sfxToMicMuted"));
        QVERIFY(routingObj.contains("monitorVolume"));
        QVERIFY(routingObj.contains("monitorMuted"));
    }

    void testCallSetMixer()
    {
        auto callMixer = [this](const QJsonObject &args) {
            QJsonObject req;
            req["jsonrpc"] = "2.0";
            req["id"] = 91;
            req["method"] = "tools/call";
            QJsonObject params;
            params["name"] = "caster_set_mixer";
            params["arguments"] = args;
            req["params"] = params;
            return m_mcp->handleJsonRpc(req)["result"].toObject();
        };

        // 1. Mic volume + mute + toggleMute
        {
            QJsonObject args;
            args["channel"] = "mic";
            args["volume"] = 1.25;
            args["muted"] = true;
            QJsonObject res = callMixer(args);
            QVERIFY(!res["isError"].toBool());
            QCOMPARE(m_routing->micMixVolume(), 1.25);
            QVERIFY(m_routing->micPassthroughMuted());

            QJsonObject toggleArgs;
            toggleArgs["channel"] = "mic";
            toggleArgs["toggleMute"] = true;
            QJsonObject res2 = callMixer(toggleArgs);
            QVERIFY(!res2["isError"].toBool());
            QVERIFY(!m_routing->micPassthroughMuted());
        }

        // 2. Monitor volume + mute
        {
            QJsonObject args;
            args["channel"] = "monitor";
            args["volume"] = 0.6;
            args["muted"] = true;
            QJsonObject res = callMixer(args);
            QVERIFY(!res["isError"].toBool());
            QCOMPARE(m_routing->monitorVolume(), 0.6);
            QVERIFY(m_routing->monitorMuted());
        }

        // 3. SFX direct mode (routing inactive)
        {
            m_routing->setRoutingActiveForTesting(false);
            QJsonObject args;
            args["channel"] = "sfx";
            args["volume"] = 0.8;
            args["muted"] = true;
            QJsonObject res = callMixer(args);
            QVERIFY(!res["isError"].toBool());
            QCOMPARE(m_project->masterVolume(), 0.8);
            QVERIFY(m_project->isSfxMuted());
        }

        // 4. SFX virtual-mic mode (routing active)
        {
            m_routing->setRoutingActiveForTesting(true);
            QJsonObject args;
            args["channel"] = "sfx";
            args["volume"] = 1.3;
            args["muted"] = true;
            QJsonObject res = callMixer(args);
            QVERIFY(!res["isError"].toBool());
            QCOMPARE(m_routing->sfxToMicVolume(), 1.3);
            QVERIFY(m_routing->sfxToMicMuted());
            m_routing->setRoutingActiveForTesting(false);
        }

        // 5. Error cases
        {
            QJsonObject badChan;
            badChan["channel"] = "invalid";
            badChan["volume"] = 0.5;
            QVERIFY(callMixer(badChan)["isError"].toBool());

            QJsonObject missingAction;
            missingAction["channel"] = "mic";
            QVERIFY(callMixer(missingAction)["isError"].toBool());
        }
    }

    void testCallSetNormalization()
    {
        auto callNorm = [this](const QJsonObject &args) {
            QJsonObject req;
            req["jsonrpc"] = "2.0";
            req["id"] = 92;
            req["method"] = "tools/call";
            QJsonObject params;
            params["name"] = "caster_set_normalization";
            params["arguments"] = args;
            req["params"] = params;
            return m_mcp->handleJsonRpc(req)["result"].toObject();
        };

        // Enable + target LUFS
        {
            QJsonObject args;
            args["enabled"] = true;
            args["targetLufs"] = -16.0;
            QJsonObject res = callNorm(args);
            QVERIFY(!res["isError"].toBool());
            QVERIFY(m_project->autoNormalizeEnabled());
            QCOMPARE(m_project->targetLufs(), -16.0);
        }

        // Clamp out-of-range LUFS
        {
            QJsonObject args;
            args["targetLufs"] = -40.0;
            QJsonObject res = callNorm(args);
            QVERIFY(!res["isError"].toBool());
            QCOMPARE(m_project->targetLufs(), -24.0);
        }

        // Disable
        {
            QJsonObject args;
            args["enabled"] = false;
            QJsonObject res = callNorm(args);
            QVERIFY(!res["isError"].toBool());
            QVERIFY(!m_project->autoNormalizeEnabled());
        }

        // Empty args -> error
        {
            QVERIFY(callNorm(QJsonObject())["isError"].toBool());
        }
    }

    void testErrorHandling()
    {
        // Unknown method
        QJsonObject req;
        req["jsonrpc"] = "2.0";
        req["id"] = 10;
        req["method"] = "invalid_method";
        QJsonObject res = m_mcp->handleJsonRpc(req);
        QVERIFY(res.contains("error"));
        QCOMPARE(res["error"].toObject()["code"].toInt(), -32601);

        // Unknown tool
        req["method"] = "tools/call";
        QJsonObject params;
        params["name"] = "non_existent_tool";
        req["params"] = params;
        res = m_mcp->handleJsonRpc(req);
        QVERIFY(res.contains("error"));
        QCOMPARE(res["error"].toObject()["code"].toInt(), -32602);
    }

private:
    SoundboardProjectController *m_project{nullptr};
    AudioRoutingController *m_routing{nullptr};
    McpServerController *m_mcp{nullptr};
};

QTEST_MAIN(TestMcpServer)
#include "test_mcp_server.moc"
