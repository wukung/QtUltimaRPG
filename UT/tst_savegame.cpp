// Saving, loading, and saves written by earlier versions of the maps and rules.
#include <QtTest>
#include <QJsonArray>
#include <functional>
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
    void savesFromSmallerMapsKeepProgress();
    void curedMartaIsMovedOnce();
    void realSaveFromV106Loads();
    void zonesWithoutExplorationKeepTheirState();
    void storyFlagsRepairMissingZones();
    void monsterSpawnedFromAfarSurvivesSaving();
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
        if (tiles.isEmpty()) {
            const MapZone tmpl = WorldData::loadZone(zoneId, QString(), false);
            for (TileType tt : tmpl.tiles) tiles.append(static_cast<int>(tt));
            zone[QStringLiteral("explored")] = QString(tmpl.tiles.size(), QLatin1Char('0'));
        }
        if (index >= 0 && index < tiles.size()) tiles[index] = static_cast<int>(t);
        zone[QStringLiteral("tiles")] = tiles;
        zones[zoneId] = zone;
    };
    breakTile(QStringLiteral("harborwatch"), 3 * 60 + 23, TileType::WoodFloor);
    breakTile(QStringLiteral("whispering_woods"), 4 * 64 + 18, TileType::DarkFloor);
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

void TestSaveGame::savesFromSmallerMapsKeepProgress() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("old.json"));
    GameEngine engine;
    // Harborwatch: open the chest and a door.
    MapZone& harbor = engine.currentZoneMutable();
    harbor.chests[0].opened = true;
    harbor.setTile(harbor.chests[0].x, harbor.chests[0].y, TileType::ChestOpen);
    const QPoint chest(harbor.chests[0].x, harbor.chests[0].y);
    harbor.setTile(4, 6, TileType::DoorOpen);
    teleport(engine, QStringLiteral("mistveil"), 12, 4);
    MapZone& isle = engine.currentZoneMutable();
    isle.ensureAllChunksLoaded();
    for (TileType& t : isle.tiles) {
        if (t == TileType::MoonStatueOff) t = TileType::MoonStatueOn;
        if (t == TileType::MistBarrier) t = TileType::Path;
    }
    QVERIFY(engine.saveToFile(path));

    // Up to v1.0.6 the maps were smaller, closed at the edge, and saved without their width.
    QJsonObject root = readJson(path);
    QJsonObject zones = root[QStringLiteral("zones")].toObject();
    const QMap<QString, QSize> oldSizes = { { QStringLiteral("harborwatch"), QSize(28, 22) },
                                            { QStringLiteral("mistveil"), QSize(26, 20) } };
    for (auto it = oldSizes.begin(); it != oldSizes.end(); ++it) {
        QJsonObject zone = zones[it.key()].toObject();
        const int width = zone.take(QStringLiteral("width")).toInt();
        const QString explored = zone[QStringLiteral("explored")].toString();
        for (const QString& key : { QStringLiteral("tiles"), QStringLiteral("groundTiles") }) {
            const QJsonArray all = zone[key].toArray();
            QJsonArray part;
            for (int y = 0; y < it->height(); ++y) {
                for (int x = 0; x < it->width(); ++x) {
                    part.append(x == it->width() - 1 ? QJsonValue(static_cast<int>(TileType::DeepWater)) : all[y * width + x]);
                }
            }
            zone[key] = part;
        }
        QString seen;
        for (int y = 0; y < it->height(); ++y) seen += explored.mid(y * width, it->width());
        zone[QStringLiteral("explored")] = seen;
        zones[it.key()] = zone;
    }
    root[QStringLiteral("zones")] = zones;
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QJsonDocument(root).toJson());
    file.close();

    GameEngine loaded;
    QVERIFY(loaded.loadFromFile(path));
    const MapZone& z = loaded.currentZone();
    QCOMPARE(z.id, QStringLiteral("mistveil"));
    QVERIFY(!z.tiles.contains(TileType::MistBarrier));
    QVERIFY(!z.tiles.contains(TileType::MoonStatueOff));
    QVERIFY(z.isExplored(12, 3));
    QVERIFY(!z.isExplored(40, 30));
    // The old outer edge must not close off the new areas.
    QCOMPARE(z.tileAt(25, 12), TileType::Path);

    teleport(loaded, QStringLiteral("harborwatch"), 13, 8);
    loaded.currentZoneMutable().ensureAllChunksLoaded();
    QCOMPARE(loaded.currentZone().tileAt(chest.x(), chest.y()), TileType::ChestOpen);
    QCOMPARE(loaded.currentZone().tileAt(4, 6), TileType::DoorOpen);
    QCOMPARE(loaded.currentZone().tileAt(27, 10), TileType::Path);
}

void TestSaveGame::curedMartaIsMovedOnce() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("cured.json"));
    GameEngine engine;
    engine.addItem(QStringLiteral("dawnstar_elixir"), 1);
    engine.talkToNpc(QStringLiteral("marta"));
    engine.submitDialogueKeyword(QStringLiteral("靈藥"));
    QVERIFY(engine.hasFlag(QStringLiteral("marta_cured")));
    teleport(engine, QStringLiteral("ironcrest"), 13, 17);
    QVERIFY(engine.saveToFile(path));

    GameEngine loaded;
    QVERIFY(loaded.loadFromFile(path));
    teleport(loaded, QStringLiteral("harborwatch"), 13, 8);
    for (const NPC& n : loaded.currentZone().npcs) {
        if (n.id == QStringLiteral("marta")) QCOMPARE(QPoint(n.x, n.y), QPoint(7, 3));
    }
}

// Written by the v1.0.6 program: Marta cured, one chest opened, the mist barrier solved, saved in the sanctuary.
void TestSaveGame::realSaveFromV106Loads() {
    const QString path = QFINDTESTDATA("data/save-v1.0.6.json");
    QVERIFY(!path.isEmpty());
    GameEngine engine;
    QVERIFY(engine.loadFromFile(path));
    QCOMPARE(engine.currentZoneId(), QStringLiteral("mistveil"));
    QVERIFY(!engine.currentZone().tiles.contains(TileType::MistBarrier));
    QCOMPARE(engine.currentZone().tiles.count(TileType::MoonStatueOn), 4);
    QVERIFY(engine.currentZone().explored.contains(true));

    // Walk out of the sanctuary, which the barrier used to close off.
    QCOMPARE(QPoint(engine.playerX(), engine.playerY()), QPoint(12, 4));
    engine.movePlayer(Direction::East);
    for (int i = 0; i < 6; ++i) engine.movePlayer(Direction::South);
    QVERIFY2(engine.playerY() >= 8, qPrintable(QString::number(engine.playerY())));

    teleport(engine, QStringLiteral("harborwatch"), 13, 8);
    MapZone& z = engine.currentZoneMutable();
    z.ensureAllChunksLoaded();
    QCOMPARE(z.tileAt(23, 3), TileType::ChestOpen);
    QVERIFY(!z.chests[1].opened); // did not exist in v1.0.6
    QVERIFY(engine.npcAt(7, 3) && engine.npcAt(7, 3)->id == QStringLiteral("marta"));
}

namespace {

// Seraphina recruited in Ironcrest, the mist barrier solved, a chest opened, saved in Harborwatch.
void playAndSave(const QString& path) {
    GameEngine engine;
    teleport(engine, QStringLiteral("mistveil"), 12, 17);
    MapZone& isle = engine.currentZoneMutable();
    isle.ensureAllChunksLoaded();
    const int last = isle.tiles.indexOf(TileType::MoonStatueOff);
    for (int i = last + 1; i < isle.tiles.size(); ++i) {
        if (isle.tiles[i] == TileType::MoonStatueOff) isle.tiles[i] = TileType::MoonStatueOn;
    }
    const QPoint statue(last % isle.width, last / isle.width);
    teleport(engine, QStringLiteral("mistveil"), statue.x(), statue.y() + 1);
    engine.useTile(statue.x(), statue.y());
    QVERIFY(engine.hasFlag(QStringLiteral("mistveil_barrier_down")));

    teleport(engine, QStringLiteral("ironcrest"), 12, 9);
    engine.talkToNpc(QStringLiteral("seraphina_npc"));
    engine.submitDialogueKeyword(QStringLiteral("比武"));
    for (Monster& m : engine.currentZoneMutable().monsters) {
        if (m.id != QStringLiteral("duel_seraphina")) continue;
        m.hp = 1;
        m.x = engine.playerX() + 1;
        m.y = engine.playerY();
    }
    for (int i = 0; i < 50 && !engine.hasFlag(QStringLiteral("seraphina_joined")); ++i) {
        engine.attackAtTile(engine.playerX() + 1, engine.playerY());
    }
    QVERIFY(engine.hasFlag(QStringLiteral("seraphina_joined")));
    const QPoint chest(engine.currentZone().chests[0].x, engine.currentZone().chests[0].y);
    teleport(engine, QStringLiteral("ironcrest"), chest.x(), chest.y() + 1);
    engine.useTile(chest.x(), chest.y());
    QVERIFY(engine.currentZone().chests[0].opened);
    teleport(engine, QStringLiteral("harborwatch"), 13, 8);
    QVERIFY(engine.saveToFile(path));
}

void rewriteZones(const QString& path, const std::function<void(QJsonObject&)>& change) {
    QJsonObject root = readJson(path);
    QJsonObject zones = root[QStringLiteral("zones")].toObject();
    change(zones);
    root[QStringLiteral("zones")] = zones;
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QJsonDocument(root).toJson());
}

bool npcVisible(const GameEngine& engine, const QString& id) {
    for (const NPC& n : engine.currentZone().npcs) {
        if (n.id == id) return n.visible;
    }
    return false;
}

} // namespace

void TestSaveGame::zonesWithoutExplorationKeepTheirState() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("save.json"));
    playAndSave(path);
    rewriteZones(path, [](QJsonObject& zones) {
        QJsonObject zone = zones[QStringLiteral("ironcrest")].toObject();
        zone[QStringLiteral("explored")] = QString(zone[QStringLiteral("explored")].toString().size(), QLatin1Char('0'));
        zones[QStringLiteral("ironcrest")] = zone;
    });
    GameEngine engine;
    QVERIFY(engine.loadFromFile(path));
    teleport(engine, QStringLiteral("ironcrest"), 13, 17);
    QVERIFY(!npcVisible(engine, QStringLiteral("seraphina_npc")));
    QVERIFY(engine.currentZone().chests[0].opened);
}

void TestSaveGame::storyFlagsRepairMissingZones() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("save.json"));
    playAndSave(path);
    // One zone is gone from the save, and another was saved after its state had been lost.
    rewriteZones(path, [](QJsonObject& zones) {
        zones.remove(QStringLiteral("mistveil"));
        QJsonObject zone = zones[QStringLiteral("ironcrest")].toObject();
        QJsonArray visible = zone[QStringLiteral("npcVisible")].toArray();
        for (int i = 0; i < visible.size(); ++i) visible[i] = true;
        zone[QStringLiteral("npcVisible")] = visible;
        zones[QStringLiteral("ironcrest")] = zone;
    });
    GameEngine engine;
    QVERIFY(engine.loadFromFile(path));
    teleport(engine, QStringLiteral("ironcrest"), 13, 17);
    QVERIFY(!npcVisible(engine, QStringLiteral("seraphina_npc")));
    teleport(engine, QStringLiteral("mistveil"), 12, 17);
    QVERIFY(!engine.currentZone().tiles.contains(TileType::MistBarrier));
    QVERIFY(!engine.currentZone().tiles.contains(TileType::MoonStatueOff));
    // The Spire has a barrier of the same kind, whose own puzzle is unsolved.
    teleport(engine, QStringLiteral("spire_of_seals"), 14, 17);
    engine.currentZoneMutable().ensureAllChunksLoaded();
    QVERIFY(engine.currentZone().tiles.contains(TileType::MistBarrier));
}

void TestSaveGame::monsterSpawnedFromAfarSurvivesSaving() {
    QFile file(QStringLiteral(":/data/story/events.json"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QJsonObject events = QJsonDocument::fromJson(file.readAll()).object();
    events[QStringLiteral("zoneEnterEvents")] = QJsonArray{ QJsonObject{
        { QStringLiteral("zoneId"), QStringLiteral("ironcrest") },
        { QStringLiteral("actions"), QJsonArray{ QJsonObject{
            { QStringLiteral("type"), QStringLiteral("spawnMonster") },
            { QStringLiteral("targetId"), QStringLiteral("mv_ambush") },
            { QStringLiteral("zoneId"), QStringLiteral("mistveil") },
            { QStringLiteral("onceFlag"), QStringLiteral("t_spawned") } } } } } };
    DataOverride data;
    QVERIFY(data.write(QStringLiteral("story/events.json"), QJsonDocument(events).toJson()));

    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("save.json"));
    GameEngine engine;
    teleport(engine, QStringLiteral("ironcrest"), 13, 17);
    QVERIFY(engine.saveToFile(path));
    GameEngine loaded;
    QVERIFY(loaded.loadFromFile(path));
    teleport(loaded, QStringLiteral("mistveil"), 12, 17);
    QVERIFY(findMonster(loaded, QStringLiteral("mv_ambush")));
}

QTEST_MAIN(TestSaveGame)
#include "tst_savegame.moc"
