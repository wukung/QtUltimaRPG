// Saving, loading, and saves written by earlier versions of the maps and rules.
#include <QtTest>
#include <QJsonArray>
#include "TestSupport.h"

#ifdef Q_OS_UNIX
#include <csignal>
#include <sys/resource.h>
#endif

class TestSaveGame : public QObject {
    Q_OBJECT
private slots:
    void saveAndLoadRoundTrip();
    void saveDuringDuelKeepsSeraphina();
    void saveKeepsMistveilAmbusher();
    void failedSaveKeepsPreviousSave();
    void oldSavesGetMapFixes();
    void oldSavesCloseTheHarborPool();
    void oldSavesOpenTheSnowTownGate();
    void oldSavesGiveCastersUsableGear();
    void newGameAndLoadEndDialogue();
    void loadingShowsPartyInCurrentLanguage();
    void loadWithoutSavedZoneUsesCampaignStart();
};

void TestSaveGame::saveAndLoadRoundTrip() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.path() + QStringLiteral("/test_save.json");

    GameEngine engine;
    engine.addItem(QStringLiteral("dragonfire_ale"), 1);
    engine.talkToNpc(QStringLiteral("aldous"));
    engine.submitDialogueKeyword(QStringLiteral("麥酒"));
    engine.movePlayer(Direction::East);
    int savedX = engine.playerX();
    int savedY = engine.playerY();
    int savedGold = engine.gold();
    QVERIFY(engine.saveToFile(path));

    GameEngine loaded;
    QVERIFY(loaded.loadFromFile(path));
    QCOMPARE(loaded.playerX(), savedX);
    QCOMPARE(loaded.playerY(), savedY);
    QCOMPARE(loaded.gold(), savedGold);
    QVERIFY(loaded.hasFlag(QStringLiteral("aldous_taught")));
    QVERIFY(loaded.party()[0].spells.contains(SpellId::AstralSlash));
}

void TestSaveGame::saveDuringDuelKeepsSeraphina() {
    QTemporaryDir dir;
    const QString path = dir.path() + QStringLiteral("/duel.json");
    const QString duelId = QStringLiteral("duel_seraphina");

    GameEngine engine;
    teleport(engine, QStringLiteral("ironcrest"), 12, 9);
    QCOMPARE(engine.currentZoneId(), QStringLiteral("ironcrest"));
    engine.talkToNpc(QStringLiteral("seraphina_npc"));
    engine.submitDialogueKeyword(QStringLiteral("比武"));
    QVERIFY(findMonster(engine, duelId));
    for (Monster& m : engine.currentZoneMutable().monsters) {
        if (m.id == duelId) m.hp = 41;
    }
    QVERIFY(engine.saveToFile(path));

    GameEngine loaded;
    QVERIFY(loaded.loadFromFile(path));
    const Monster* duel = findMonster(loaded, duelId);
    QVERIFY(duel);
    QVERIFY(duel->alive);
    QCOMPARE(duel->hp, 41);
    QCOMPARE(duel->maxHp, 88);
    QCOMPARE(duel->bossTag, QStringLiteral("seraphina_duel"));
}

void TestSaveGame::saveKeepsMistveilAmbusher() {
    QTemporaryDir dir;
    const QString path = dir.path() + QStringLiteral("/ambush.json");

    GameEngine engine;
    teleport(engine, QStringLiteral("mistveil"), 12, 4);
    engine.talkToNpc(QStringLiteral("evelyn"));
    engine.submitDialogueKeyword(QStringLiteral("靈藥"));
    QVERIFY(findMonster(engine, QStringLiteral("mv_ambush")));
    QVERIFY(engine.saveToFile(path));

    GameEngine loaded;
    QVERIFY(loaded.loadFromFile(path));
    QVERIFY(findMonster(loaded, QStringLiteral("mv_ambush")));
}

void TestSaveGame::failedSaveKeepsPreviousSave() {
#ifdef Q_OS_UNIX
    QTemporaryDir dir;
    const QString path = dir.path() + QStringLiteral("/save.json");
    GameEngine engine;
    QVERIFY(engine.saveToFile(path));

    // Cap the file size so that the write fails part-way, as on a full disk.
    rlimit oldLimit;
    QCOMPARE(getrlimit(RLIMIT_FSIZE, &oldLimit), 0);
    rlimit smallLimit = oldLimit;
    smallLimit.rlim_cur = 1024;
    auto oldHandler = std::signal(SIGXFSZ, SIG_IGN);
    QCOMPARE(setrlimit(RLIMIT_FSIZE, &smallLimit), 0);
    const bool saved = engine.saveToFile(path);
    setrlimit(RLIMIT_FSIZE, &oldLimit);
    std::signal(SIGXFSZ, oldHandler);

    QVERIFY(!saved);
    GameEngine loaded;
    QVERIFY(loaded.loadFromFile(path));
#else
    QSKIP("Needs setrlimit");
#endif
}

void TestSaveGame::oldSavesGetMapFixes() {
    QTemporaryDir dir;
    const QString path = dir.path() + QStringLiteral("/old.json");
    GameEngine engine;
    QVERIFY(engine.saveToFile(path));

    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    QJsonObject zones = root[QStringLiteral("zones")].toObject();
    auto breakTile = [&zones](const QString& zoneId, int index, TileType t) {
        QJsonObject zone = zones[zoneId].toObject();
        QJsonArray tiles = zone[QStringLiteral("tiles")].toArray();
        tiles[index] = static_cast<int>(t);
        zone[QStringLiteral("tiles")] = tiles;
        zones[zoneId] = zone;
    };
    breakTile(QStringLiteral("harborwatch"), 3 * 28 + 23, TileType::WoodFloor);
    breakTile(QStringLiteral("whispering_woods"), 4 * 30 + 18, TileType::DarkFloor);
    root[QStringLiteral("zones")] = zones;
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QJsonDocument(root).toJson());
    file.close();

    GameEngine loaded;
    QVERIFY(loaded.loadFromFile(path));
    QCOMPARE(loaded.currentZone().tileAt(23, 3), TileType::ChestClosed);
    teleport(loaded, QStringLiteral("harborwatch"), 23, 4);
    loaded.useTile(23, 3);
    QVERIFY(loaded.hasItem(QStringLiteral("iron_shield")));
    // An opened chest stays open.
    QVERIFY(loaded.saveToFile(path));
    QVERIFY(loaded.loadFromFile(path));
    QCOMPARE(loaded.currentZone().tileAt(23, 3), TileType::ChestOpen);
    // A zone the player has not visited yet uses the current map.
    teleport(loaded, QStringLiteral("whispering_woods"), 18, 5);
    QCOMPARE(loaded.currentZone().tileAt(18, 4), TileType::LeverOff);
}

void TestSaveGame::oldSavesCloseTheHarborPool() {
    // 舊版的池緣是可通行的石板路，新遊戲起點 (13, 10) 就在池內。
    QTemporaryDir dir;
    const QString path = dir.path() + QStringLiteral("/old.json");
    for (const QPoint& start : { QPoint(13, 10), QPoint(12, 10), QPoint(13, 9), QPoint(13, 7) }) {
        for (bool withGround : { true, false }) {
            GameEngine engine;
            MapZone& z = engine.currentZoneMutable();
            for (int y = 9; y <= 11; ++y) {
                for (int x = 11; x <= 14; ++x) {
                    if (z.tileAt(x, y) == TileType::LowStoneWall) z.setTile(x, y, TileType::Cobble);
                }
            }
            QVERIFY(engine.saveToFile(path));
            QFile file(path);
            QVERIFY(file.open(QIODevice::ReadOnly));
            QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
            file.close();
            root[QStringLiteral("playerX")] = start.x();
            root[QStringLiteral("playerY")] = start.y();
            if (!withGround) {
                QJsonObject zones = root[QStringLiteral("zones")].toObject();
                QJsonObject harbor = zones[QStringLiteral("harborwatch")].toObject();
                harbor.remove(QStringLiteral("groundTiles"));
                zones[QStringLiteral("harborwatch")] = harbor;
                root[QStringLiteral("zones")] = zones;
            }
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(QJsonDocument(root).toJson());
            file.close();

            GameEngine loaded;
            QVERIFY(loaded.loadFromFile(path));
            const MapZone& now = loaded.currentZone();
            const MapZone fresh = GameEngine().currentZone();
            for (int y = 9; y <= 11; ++y) {
                for (int x = 11; x <= 14; ++x) {
                    const bool water = y == 10 && (x == 12 || x == 13);
                    QCOMPARE(now.tileAt(x, y), water ? TileType::StoneFloor : TileType::LowStoneWall);
                    QCOMPARE(now.groundAt(x, y), fresh.groundAt(x, y));
                }
            }
            const QPoint at(loaded.playerX(), loaded.playerY());
            QVERIFY(!QRect(11, 9, 4, 3).contains(at));
            QVERIFY(isTileWalkable(now.tileAt(at.x(), at.y())));
            QVERIFY(qAbs(at.x() - start.x()) + qAbs(at.y() - start.y()) <= 2);
            if (start == QPoint(13, 7)) QCOMPARE(at, start); // 池外的玩家留在原地
            QCOMPARE(loaded.partyTrail().first(), at);
        }
    }
}

void TestSaveGame::oldSavesOpenTheSnowTownGate() {
    // Up to v1.0.4 Ironcrest had a solid north wall and no signpost beside the avenue.
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("old.json"));
    GameEngine engine;
    teleport(engine, QStringLiteral("ironcrest"), 10, 5);
    MapZone& z = engine.currentZoneMutable();
    z.setTile(13, 0, TileType::StoneWall);
    z.setTile(14, 0, TileType::StoneWall);
    z.setTile(10, 5, TileType::Grass);
    z.explored.fill(true);
    QVERIFY(engine.saveToFile(path));

    GameEngine loaded;
    QVERIFY(loaded.loadFromFile(path));
    QCOMPARE(loaded.currentZone().tileAt(10, 5), TileType::Signpost);
    // The player stood where the signpost is now.
    QVERIFY(QPoint(loaded.playerX(), loaded.playerY()) != QPoint(10, 5));
    QVERIFY(isTileWalkable(loaded.currentZone().tileAt(loaded.playerX(), loaded.playerY())));
    for (int x : { 13, 14 }) {
        QVERIFY(loaded.loadFromFile(path));
        QCOMPARE(loaded.currentZone().tileAt(x, 0), TileType::Portal);
        teleport(loaded, QStringLiteral("ironcrest"), x, 1);
        QVERIFY(loaded.movePlayer(Direction::North));
        QCOMPARE(loaded.currentZoneId(), QStringLiteral("snow_town"));
    }
}

void TestSaveGame::oldSavesGiveCastersUsableGear() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("old.json"));
    GameEngine engine;
    teleport(engine, QStringLiteral("mistveil"), 12, 4);
    engine.talkToNpc(QStringLiteral("evelyn"));
    engine.submitDialogueKeyword(QStringLiteral("靈藥"));
    teleport(engine, QStringLiteral("sunken_temple"), 12, 17);
    engine.talkToNpc(QStringLiteral("pippa"));
    engine.submitDialogueKeyword(QStringLiteral("同行"));
    QCOMPARE(engine.party().size(), 3);
    QVERIFY(engine.saveToFile(path));

    // Up to v1.0.4 anybody could hold a sword and a shield, and casters started with nothing.
    QJsonObject root = readJson(path);
    QJsonArray party = root[QStringLiteral("party")].toArray();
    for (int i = 0; i < party.size(); ++i) {
        QJsonObject member = party[i].toObject();
        member.remove(QStringLiteral("isCaster"));
        QJsonObject gear;
        if (i < 2) {
            gear[QStringLiteral("weapon")] = QStringLiteral("knight_longsword");
            gear[QStringLiteral("shield")] = QStringLiteral("kite_shield");
            gear[QStringLiteral("helm")] = QStringLiteral("steel_helm");
        }
        member[QStringLiteral("equipped")] = gear;
        party[i] = member;
    }
    root[QStringLiteral("party")] = party;
    root[QStringLiteral("inventory")] = QJsonObject{ { QStringLiteral("kite_shield"), 1 } };
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QJsonDocument(root).toJson());
    file.close();

    GameEngine loaded;
    QVERIFY(loaded.loadFromFile(path));
    const Character& rowan = loaded.party()[0];
    QCOMPARE(rowan.equipped.value(EquipSlot::Weapon), QStringLiteral("knight_longsword"));
    QCOMPARE(rowan.equipped.value(EquipSlot::Shield), QStringLiteral("kite_shield"));
    const Character& lyra = loaded.party()[1];
    QCOMPARE(lyra.equipped.value(EquipSlot::Weapon), QStringLiteral("moonlight_staff"));
    QVERIFY(!lyra.equipped.contains(EquipSlot::Shield));
    QCOMPARE(lyra.equipped.value(EquipSlot::Helm), QStringLiteral("steel_helm"));
    QCOMPARE(loaded.party()[2].equipped.value(EquipSlot::Weapon), QStringLiteral("verdant_staff"));
    QCOMPARE(loaded.inventory().value(QStringLiteral("knight_longsword")), 1);
    QCOMPARE(loaded.inventory().value(QStringLiteral("kite_shield")), 2);

    // The gear is only handed over once: a staff the player took off stays in the bag.
    loaded.setActivePartyIndex(1);
    QVERIFY(loaded.unequipSlot(EquipSlot::Weapon));
    QVERIFY(loaded.saveToFile(path));
    QVERIFY(loaded.loadFromFile(path));
    QVERIFY(!loaded.party()[1].equipped.contains(EquipSlot::Weapon));
    QCOMPARE(loaded.inventory().value(QStringLiteral("moonlight_staff")), 1);
    QCOMPARE(loaded.inventory().value(QStringLiteral("kite_shield")), 2);
}

void TestSaveGame::newGameAndLoadEndDialogue() {
    QTemporaryDir dir;
    const QString path = dir.path() + QStringLiteral("/dialogue.json");
    GameEngine engine;
    QVERIFY(engine.saveToFile(path));
    QSignalSpy ended(&engine, &GameEngine::dialogueEnded);

    engine.talkToNpc(QStringLiteral("marta"));
    QVERIFY(engine.loadFromFile(path));
    QVERIFY(!engine.isInDialogue());
    QCOMPARE(ended.count(), 1);

    engine.talkToNpc(QStringLiteral("marta"));
    engine.newGame();
    QVERIFY(!engine.isInDialogue());
    QCOMPARE(ended.count(), 2);

    // A failed load changes nothing, so the conversation goes on.
    engine.talkToNpc(QStringLiteral("marta"));
    QVERIFY(!engine.loadFromFile(dir.path() + QStringLiteral("/missing.json")));
    QVERIFY(engine.isInDialogue());
    QCOMPARE(ended.count(), 2);
}

void TestSaveGame::loadingShowsPartyInCurrentLanguage() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("save.json"));
    GameEngine zh;
    QVERIFY(zh.saveToFile(path));
    const QString zhName = zh.party()[0].name;

    // Add somebody the current data does not know: their saved name is all there is.
    QJsonObject root = readJson(path);
    QJsonArray party = root[QStringLiteral("party")].toArray();
    QJsonObject stranger = party[0].toObject();
    stranger[QStringLiteral("id")] = QStringLiteral("stranger");
    stranger[QStringLiteral("name")] = QStringLiteral("Stranger");
    party.append(stranger);
    root[QStringLiteral("party")] = party;
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QJsonDocument(root).toJson());
    file.close();

    GameEngine en;
    en.setLocale(QStringLiteral("en"));
    QVERIFY(en.loadFromFile(path));
    QCOMPARE(en.party()[0].name, QStringLiteral("Rowan Vane"));
    QCOMPARE(en.party()[0].title, QStringLiteral("Inn Steward / Astral Squire"));
    QCOMPARE(en.party()[1].name, QStringLiteral("Stranger"));

    QVERIFY(en.saveToFile(path));
    QVERIFY(zh.loadFromFile(path));
    QCOMPARE(zh.party()[0].name, zhName);
}

void TestSaveGame::loadWithoutSavedZoneUsesCampaignStart() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("save.json"));
    QVERIFY(GameEngine().saveToFile(path));

    QJsonObject campaign = readJson(QStringLiteral(":/data/story/campaign.json"));
    QJsonObject start = campaign[QStringLiteral("start")].toObject();
    start[QStringLiteral("zoneId")] = QStringLiteral("mistveil");
    start[QStringLiteral("x")] = 12;
    start[QStringLiteral("y")] = 5;
    campaign[QStringLiteral("start")] = start;
    const DataOverride data;
    QVERIFY(data.write(QStringLiteral("story/campaign.json"), QJsonDocument(campaign).toJson()));
    QVERIFY(data.write(QStringLiteral("maps/index.json"), R"({ "maps": ["mistveil", "ironcrest"] })"));

    GameEngine engine;
    QVERIFY(engine.loadFromFile(path));
    QCOMPARE(engine.currentZone().id, QStringLiteral("mistveil"));
    QCOMPARE(QPoint(engine.playerX(), engine.playerY()), QPoint(12, 5));

    // Neither the saved zone nor the start zone exists: keep the running game as it is.
    QVERIFY(data.write(QStringLiteral("maps/index.json"), R"({ "maps": ["ironcrest"] })"));
    engine.addItem(QStringLiteral("dragonfire_ale"), 1);
    QVERIFY(!engine.loadFromFile(path));
    QCOMPARE(engine.currentZone().id, QStringLiteral("mistveil"));
    QVERIFY(engine.hasItem(QStringLiteral("dragonfire_ale")));
}

QTEST_MAIN(TestSaveGame)
#include "tst_savegame.moc"
