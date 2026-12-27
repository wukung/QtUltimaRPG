#include <QtTest>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include "GameEngine.h"
#include "WorldData.h"

// Points WorldData at a directory of override files for the length of a test.
class DataOverride {
public:
    DataOverride() { WorldData::setDataRoot(m_dir.path()); }
    ~DataOverride() { WorldData::setDataRoot(QString()); }
    bool write(const QString& relativePath, const QByteArray& content) const {
        const QString path = m_dir.filePath(relativePath);
        QFile file(path);
        return QDir().mkpath(QFileInfo(path).path()) && file.open(QIODevice::WriteOnly)
            && file.write(content) == content.size();
    }

private:
    QTemporaryDir m_dir;
};

#ifdef Q_OS_UNIX
#include <csignal>
#include <sys/resource.h>
#endif

static QJsonObject readJson(const QString& path);

class TestGameEngine : public QObject {
    Q_OBJECT
private slots:
    void movementAndWallCollision();
    void lineOfSightBlocksBehindWalls();
    void aldousTeachesAstralSlashForAle();
    void mistveilStatuesLowerBarrier();
    void equipUpdatesStats();
    void saveAndLoadRoundTrip();
    void saveDuringDuelKeepsSeraphina();
    void saveKeepsMistveilAmbusher();
    void failedSaveKeepsPreviousSave();
    void defeatedPartyCannotCampOrSave();
    void leversOpenCavernGate();
    void oldSavesGetMapFixes();
    void oldSavesCloseTheHarborPool();
    void oldSavesOpenTheSnowTownGate();
    void oldSavesGiveCastersUsableGear();
    void martaMovesBesideHerBedAfterTreatment();
    void newGameAndLoadEndDialogue();
    void duelStartsOnSeraphinasOwnTile();
    void lateRecruitsHaveStatsForTheirLevel();
    void wallsBlockTalkingAndLooting();
    void obstaclesBlockAttacksAndSpells_data();
    void obstaclesBlockAttacksAndSpells();
    void cannotCampNearEnemies();
    void lightsDoNotRevealThroughWalls();
    void switchingLocaleUpdatesDialogueAndPreservesState();
    void storyEventsWorkInEnglishLocale();
    void loadingShowsPartyInCurrentLanguage();
    void bossEventsMaySpawnAndRecruit();
    void loadWithoutSavedZoneUsesCampaignStart();
    void snowTownPassageAndQuestsWorkInBothLocales();
    void castersUseStavesCannotUseShieldsAndRecruitsHaveStartingGear();
    void twoHandedWeaponsRuleOutShields();

private:
    static void teleport(GameEngine& engine, const QString& zoneId, int x, int y);
    static const Monster* findMonster(const GameEngine& engine, const QString& id);
};

void TestGameEngine::teleport(GameEngine& engine, const QString& zoneId, int x, int y) {
    auto& z = engine.currentZoneMutable();
    const int px = engine.playerX();
    const int py = engine.playerY() + 1;
    z.setTile(px, py, TileType::StoneFloor);
    z.portals.prepend({ px, py, zoneId, x, y, QString(), QString(), QString() });
    engine.movePlayer(Direction::South);
}

const Monster* TestGameEngine::findMonster(const GameEngine& engine, const QString& id) {
    for (const Monster& m : engine.currentZone().monsters) {
        if (m.id == id) return &m;
    }
    return nullptr;
}

void TestGameEngine::movementAndWallCollision() {
    GameEngine engine;
    int startX = engine.playerX();
    int startY = engine.playerY();
    QVERIFY(engine.movePlayer(Direction::East));
    QCOMPARE(engine.playerX(), startX + 1);
    QCOMPARE(engine.playerY(), startY);

    // Move onto deep water edge in harborwatch should fail
    engine.currentZoneMutable().setTile(engine.playerX() + 1, engine.playerY(), TileType::StoneWall);
    int bx = engine.playerX();
    QVERIFY(!engine.movePlayer(Direction::East));
    QCOMPARE(engine.playerX(), bx);
}

void TestGameEngine::lineOfSightBlocksBehindWalls() {
    GameEngine engine;
    auto& z = engine.currentZoneMutable();
    // Place an opaque wall directly north of player
    int px = engine.playerX();
    int py = engine.playerY();
    z.setTile(px, py - 1, TileType::StoneWall);
    z.setTile(px, py - 2, TileType::StoneFloor);
    z.setTile(px, py - 3, TileType::StoneFloor);
    // Clear any neighboring light sources for clean check
    for (int i = 0; i < z.tiles.size(); ++i) {
        if (isTileLightSource(z.tiles[i])) z.tiles[i] = TileType::Cobble;
    }
    engine.computeVisibility();
    QVERIFY(engine.isTileVisible(px, py - 1));
    QVERIFY(!engine.isTileVisible(px, py - 3));
}

void TestGameEngine::aldousTeachesAstralSlashForAle() {
    GameEngine engine;
    QVERIFY(!engine.party()[0].spells.contains(SpellId::AstralSlash));
    engine.addItem(QStringLiteral("dragonfire_ale"), 1);
    engine.talkToNpc(QStringLiteral("aldous"));
    engine.submitDialogueKeyword(QStringLiteral("ale")); // English alias -> 麥酒
    QVERIFY(engine.hasFlag(QStringLiteral("aldous_taught")));
    QVERIFY(!engine.hasItem(QStringLiteral("dragonfire_ale")));
    QVERIFY(engine.party()[0].spells.contains(SpellId::AstralSlash));
}

void TestGameEngine::mistveilStatuesLowerBarrier() {
    GameEngine engine;
    // Teleport via portal directly
    engine.currentZoneMutable().portals.append({ engine.playerX(), engine.playerY() + 1, QStringLiteral("mistveil"), 12, 17, QString(), QString(), QString() });
    QVERIFY(engine.movePlayer(Direction::South));
    QCOMPARE(engine.currentZoneId(), QStringLiteral("mistveil"));
    QCOMPARE(engine.currentZone().tileAt(12, 6), TileType::MistBarrier);

    // Activate all 4 statues directly by placing player adjacent
    QVector<QPoint> statues = { {6,4}, {19,4}, {5,10}, {20,10} };
    for (const QPoint& s : statues) {
        // Test via direct zone placement by moving player via portal hack
        engine.currentZoneMutable().portals.append({ engine.playerX() + 1, engine.playerY(), QStringLiteral("mistveil"), s.x(), s.y() + 1, QString(), QString(), QString() });
        engine.movePlayer(Direction::East);
        engine.useTile(s.x(), s.y());
    }
    QVERIFY(engine.hasFlag(QStringLiteral("mistveil_barrier_down")));
    QCOMPARE(engine.currentZone().tileAt(12, 6), TileType::Path);
}

void TestGameEngine::equipUpdatesStats() {
    GameEngine engine;
    int baseAtk = engine.party()[0].totalAtk(engine.itemDb());
    engine.addItem(QStringLiteral("astral_greatsword"), 1);
    QVERIFY(engine.equipItem(QStringLiteral("astral_greatsword")));
    int newAtk = engine.party()[0].totalAtk(engine.itemDb());
    QVERIFY(newAtk > baseAtk);
    QVERIFY(engine.unequipSlot(EquipSlot::Weapon));
    QVERIFY(engine.hasItem(QStringLiteral("astral_greatsword")));
}

void TestGameEngine::saveAndLoadRoundTrip() {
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

void TestGameEngine::saveDuringDuelKeepsSeraphina() {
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

void TestGameEngine::saveKeepsMistveilAmbusher() {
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

void TestGameEngine::failedSaveKeepsPreviousSave() {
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

void TestGameEngine::defeatedPartyCannotCampOrSave() {
    QTemporaryDir dir;
    const QString path = dir.path() + QStringLiteral("/defeated.json");
    GameEngine engine;
    const int px = engine.playerX();
    const int py = engine.playerY();
    engine.currentZoneMutable().monsters.append({ QStringLiteral("test_ogre"), QStringLiteral("ogre"), QStringLiteral("cult_acolyte"),
        px + 1, py, 99999, 99999, 9999, 0, 0, 0, 5, 0, true, true, QString(), QString(), QString() });
    for (int i = 0; i < 10 && !engine.isPartyDefeated(); ++i) {
        engine.cycleActivePartyMember();
        engine.attackAtTile(px + 1, py);
    }
    QVERIFY(engine.isPartyDefeated());

    engine.restParty();
    for (const Character& c : engine.party()) QCOMPARE(c.hp, 0);
    QVERIFY(!engine.saveToFile(path));
    QVERIFY(!QFile::exists(path));

    engine.reviveAtInn();
    QVERIFY(!engine.isPartyDefeated());
    QVERIFY(engine.saveToFile(path));
}

void TestGameEngine::leversOpenCavernGate() {
    GameEngine engine;
    teleport(engine, QStringLiteral("whispering_woods"), 18, 5);
    engine.useTile(18, 4);
    QCOMPARE(engine.currentZone().tileAt(18, 4), TileType::LeverOn);
    QCOMPARE(engine.currentZone().tileAt(22, 9), TileType::PortcullisClosed);
    teleport(engine, QStringLiteral("whispering_woods"), 26, 5);
    engine.useTile(26, 4);
    QCOMPARE(engine.currentZone().tileAt(22, 9), TileType::PortcullisOpen);
    QCOMPARE(engine.currentZone().tileAt(23, 9), TileType::PortcullisOpen);
}

// Saves made before the chests and levers were fixed contain the broken tiles.
void TestGameEngine::oldSavesGetMapFixes() {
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

void TestGameEngine::oldSavesCloseTheHarborPool() {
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

void TestGameEngine::oldSavesOpenTheSnowTownGate() {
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

void TestGameEngine::oldSavesGiveCastersUsableGear() {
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

void TestGameEngine::martaMovesBesideHerBedAfterTreatment() {
    GameEngine engine;
    const QPoint bed(6, 3);
    const QString harbor = QStringLiteral("harborwatch");
    teleport(engine, harbor, 7, 3);
    const NPC* sick = engine.npcAt(bed.x(), bed.y());
    QVERIFY(sick);
    QCOMPARE(sick->spriteId, QStringLiteral("marta_in_bed"));
    engine.talkAtTile(bed.x(), bed.y());
    QCOMPARE(engine.activeNpcId(), QStringLiteral("marta"));
    engine.submitDialogueKeyword(QStringLiteral("靈藥"));
    QVERIFY(!engine.hasFlag(QStringLiteral("marta_cured")));

    engine.addItem(QStringLiteral("dawnstar_elixir"), 1);
    engine.submitDialogueKeyword(QStringLiteral("靈藥"));
    QVERIFY(engine.hasFlag(QStringLiteral("marta_cured")));
    QVERIFY(!engine.npcAt(bed.x(), bed.y()));
    QCOMPARE(engine.currentZone().tileAt(bed.x(), bed.y()), TileType::Bed);
    const NPC* healed = engine.npcAt(6, 2);
    QVERIFY(healed);
    QCOMPARE(healed->spriteId, QStringLiteral("innkeeper"));

    QTemporaryDir saveDir;
    const QString path = saveDir.filePath(QStringLiteral("save.json"));
    QVERIFY(engine.saveToFile(path));
    GameEngine loaded;
    QVERIFY(loaded.loadFromFile(path));
    QVERIFY(!loaded.npcAt(bed.x(), bed.y()));
    QVERIFY(loaded.npcAt(6, 2));
    QCOMPARE(loaded.npcAt(6, 2)->id, QStringLiteral("marta"));
    loaded.newGame();
    QVERIFY(loaded.npcAt(bed.x(), bed.y()));
    QCOMPARE(loaded.npcAt(bed.x(), bed.y())->spriteId, QStringLiteral("marta_in_bed"));
}

void TestGameEngine::newGameAndLoadEndDialogue() {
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

void TestGameEngine::duelStartsOnSeraphinasOwnTile() {
    GameEngine engine;
    // South of Seraphina, where a player coming from the west gate talks to her.
    teleport(engine, QStringLiteral("ironcrest"), 13, 10);
    engine.talkToNpc(QStringLiteral("seraphina_npc"));
    engine.submitDialogueKeyword(QStringLiteral("比武"));
    const Monster* duel = findMonster(engine, QStringLiteral("duel_seraphina"));
    QVERIFY(duel);
    QCOMPARE(QPoint(duel->x, duel->y), QPoint(13, 9));
}

void TestGameEngine::lateRecruitsHaveStatsForTheirLevel() {
    auto recruitLyraAfterXp = [](int xp) {
        GameEngine engine;
        const int px = engine.playerX();
        const int py = engine.playerY();
        engine.currentZoneMutable().monsters.append({ QStringLiteral("test_dummy"), QStringLiteral("dummy"), QStringLiteral("cult_acolyte"),
            px + 1, py, 1, 1, 0, 0, xp, 0, 0, 0, true, true, QString(), QString(), QString() });
        engine.attackAtTile(px + 1, py);
        teleport(engine, QStringLiteral("mistveil"), 12, 4);
        engine.talkToNpc(QStringLiteral("evelyn"));
        engine.submitDialogueKeyword(QStringLiteral("靈藥"));
        return engine.party();
    };

    const Character early = recruitLyraAfterXp(0).last();
    QCOMPARE(early.id, QStringLiteral("lyra"));
    QCOMPARE(early.level, 2);
    QCOMPARE(early.maxHp, 105);

    const QVector<Character> party = recruitLyraAfterXp(1500);
    const Character late = party.last();
    QVERIFY(late.level > 3);
    QCOMPARE(late.level, party.first().level);
    // The same as if she had joined early and gained the levels herself.
    Character grown = early;
    while (grown.level < late.level) grown.gainXp(grown.nextLevelXp);
    QCOMPARE(late.maxHp, grown.maxHp);
    QCOMPARE(late.hp, late.maxHp);
    QCOMPARE(late.maxMp, grown.maxMp);
    QCOMPARE(late.baseAtk, grown.baseAtk);
    QCOMPARE(late.baseDef, grown.baseDef);
    QCOMPARE(late.baseInt, grown.baseInt);
    QCOMPARE(late.nextLevelXp, grown.nextLevelXp);
    QCOMPARE(late.xp, 0);
}

void TestGameEngine::wallsBlockTalkingAndLooting() {
    GameEngine engine;
    // Outside the east wall of the blacksmith's shop, two tiles from the chest.
    teleport(engine, QStringLiteral("harborwatch"), 25, 3);
    engine.getItemAt(23, 3);
    engine.useTile(23, 3);
    QCOMPARE(engine.currentZone().tileAt(23, 3), TileType::ChestClosed);
    QVERIFY(!engine.hasItem(QStringLiteral("iron_shield")));
    teleport(engine, QStringLiteral("harborwatch"), 22, 2);
    engine.useTile(23, 3);
    QVERIFY(engine.hasItem(QStringLiteral("iron_shield")));

    // Outside the west wall of Evelyn's temple.
    teleport(engine, QStringLiteral("mistveil"), 9, 3);
    engine.talkAtTile(12, 3);
    QVERIFY(!engine.isInDialogue());
    teleport(engine, QStringLiteral("mistveil"), 12, 4);
    engine.talkAtTile(12, 3);
    QCOMPARE(engine.activeNpcId(), QStringLiteral("evelyn"));

    // Furniture does not block a conversation.
    engine.endDialogue();
    engine.currentZoneMutable().setTile(12, 4, TileType::Counter);
    teleport(engine, QStringLiteral("mistveil"), 12, 5);
    engine.talkAtTile(12, 3);
    QCOMPARE(engine.activeNpcId(), QStringLiteral("evelyn"));
}

void TestGameEngine::obstaclesBlockAttacksAndSpells_data() {
    QTest::addColumn<int>("obstacle");
    QTest::addColumn<bool>("blocked");
    QTest::newRow("wall") << static_cast<int>(TileType::StoneWall) << true;
    QTest::newRow("closed door") << static_cast<int>(TileType::DoorClosed) << true;
    QTest::newRow("mist barrier") << static_cast<int>(TileType::MistBarrier) << true;
    QTest::newRow("closed portcullis") << static_cast<int>(TileType::PortcullisClosed) << true;
    QTest::newRow("open floor") << static_cast<int>(TileType::StoneFloor) << false;
    QTest::newRow("fence") << static_cast<int>(TileType::Fence) << false;
}

void TestGameEngine::obstaclesBlockAttacksAndSpells() {
    QFETCH(int, obstacle);
    QFETCH(bool, blocked);

    GameEngine engine;
    const int px = engine.playerX();
    const int py = engine.playerY();
    auto& z = engine.currentZoneMutable();
    z.setTile(px + 1, py, static_cast<TileType>(obstacle));
    z.monsters.clear();
    z.monsters.append({ QStringLiteral("test_dummy"), QStringLiteral("dummy"), QStringLiteral("cult_acolyte"),
        px + 2, py, 9999, 9999, 0, 0, 0, 0, 0, 0, true, true, QString(), QString(), QString() });
    auto hurtBy = [&](auto action) {
        const int hp = engine.currentZone().monsters[0].hp;
        action();
        return engine.currentZone().monsters[0].hp < hp;
    };

    QCOMPARE(hurtBy([&]() { engine.attackAtTile(px + 2, py); }), !blocked);

    engine.selectSpell(SpellId::GaleStep);
    const int mp = engine.party()[0].mp;
    QCOMPARE(hurtBy([&]() { engine.castSpellAt(px + 2, py); }), !blocked);
    // A spell that cannot reach its target costs nothing.
    QCOMPARE(engine.party()[0].mp == mp, blocked);

    engine.selectSpell(SpellId::TempestOfBlades);
    QCOMPARE(hurtBy([&]() { engine.castSpellAt(px, py); }), !blocked);
}

void TestGameEngine::cannotCampNearEnemies() {
    GameEngine engine;
    const int px = engine.playerX();
    const int py = engine.playerY();
    auto& z = engine.currentZoneMutable();
    z.monsters.clear();
    z.monsters.append({ QStringLiteral("test_ogre"), QStringLiteral("ogre"), QStringLiteral("cult_acolyte"),
        px + 1, py, 9999, 9999, 30, 0, 0, 0, 5, 0, true, true, QString(), QString(), QString() });
    engine.attackAtTile(px + 1, py);
    const int hurtHp = engine.party()[0].hp;
    QVERIFY(hurtHp < engine.party()[0].maxHp);

    const int minutes = engine.gameMinutes();
    engine.restParty();
    QCOMPARE(engine.party()[0].hp, hurtHp);
    QCOMPARE(engine.gameMinutes(), minutes);

    // Out of its aggro range, camping works.
    engine.currentZoneMutable().monsters[0].x = px + 6;
    engine.restParty();
    QVERIFY(engine.party()[0].hp > hurtHp);

    // So does camping next to a dead monster.
    engine.currentZoneMutable().monsters[0].x = px + 1;
    engine.currentZoneMutable().monsters[0].alive = false;
    const int laterMinutes = engine.gameMinutes();
    engine.restParty();
    QVERIFY(engine.gameMinutes() > laterMinutes);
}

void TestGameEngine::lightsDoNotRevealThroughWalls() {
    GameEngine engine;
    // On the street south of the Ironcrest inn. Its door is closed.
    teleport(engine, QStringLiteral("ironcrest"), 20, 5);
    QCOMPARE(engine.currentZone().id, QStringLiteral("ironcrest"));
    QCOMPARE(engine.currentZone().tileAt(22, 4), TileType::DoorClosed);
    for (const QPoint& p : { QPoint(21, 2), QPoint(22, 2), QPoint(23, 2) }) {
        QVERIFY(!engine.isTileVisible(p.x(), p.y()));
        QVERIFY(!engine.currentZone().isExplored(p.x(), p.y()));
    }

    // The same goes for light-source tiles.
    MapZone& z = engine.currentZoneMutable();
    z.setTile(21, 2, TileType::Campfire);
    engine.computeVisibility();
    QVERIFY(!engine.isTileVisible(21, 2));

    // A light in the open is still seen from beyond the player's own light.
    z.isDungeon = true;
    z.baseLightRadius = 2;
    engine.computeVisibility();
    QVERIFY(!engine.isTileVisible(11, 5));
    z.objects.append({ QStringLiteral("t_brazier"), QStringLiteral("brazier"), 11, 5, 1, 0, false, true,
                       QColor(255, 178, 72), QString() });
    engine.computeVisibility();
    QVERIFY(engine.isTileVisible(11, 5));
}

void TestGameEngine::switchingLocaleUpdatesDialogueAndPreservesState() {
    GameEngine engine;
    QCOMPARE(engine.locale(), QStringLiteral("zh-Hant"));
    QCOMPARE(engine.currentZone().name, QStringLiteral("望港村"));

    engine.setLocale(QStringLiteral("en"));
    QCOMPARE(engine.locale(), QStringLiteral("en"));
    QCOMPARE(engine.currentZone().name, QStringLiteral("Harborwatch"));
    QCOMPARE(engine.quests().first().title, QStringLiteral("The Drunken Saint's Bargain"));
    QCOMPARE(engine.tileName(TileType::Grass), QStringLiteral("Grass"));
    QCOMPARE(engine.timeOfDayString(), QStringLiteral("Morning 08:30"));
    QCOMPARE(engine.describeTileBrief(0, 0), QStringLiteral("Unknown shadow"));
    QCOMPARE(engine.describeTileBrief(engine.playerX(), engine.playerY()), QStringLiteral("Dirt Path"));

    teleport(engine, QStringLiteral("harborwatch"), 7, 3);
    engine.talkAtTile(6, 3);
    QCOMPARE(engine.activeNpcId(), QStringLiteral("marta"));
    const NPC* sick = engine.npcAt(6, 3);
    QVERIFY(sick);
    QVERIFY(sick->suggestedKeywords.contains(QStringLiteral("Elixir")));
    QVERIFY(sick->greeting.contains(QStringLiteral("Rowan")));

    engine.addItem(QStringLiteral("dawnstar_elixir"), 1);
    engine.submitDialogueKeyword(QStringLiteral("elixir"));
    QVERIFY(engine.hasFlag(QStringLiteral("marta_cured")));
    const NPC* healedEn = engine.npcAt(6, 2);
    QVERIFY(healedEn);
    const QString curedEnGreeting = healedEn->greeting;
    QVERIFY(curedEnGreeting.contains(QStringLiteral("right as rain")));

    engine.setLocale(QStringLiteral("zh-Hant"));
    const NPC* healedZh = engine.npcAt(6, 2);
    QVERIFY(healedZh);
    QCOMPARE(healedZh->spriteId, QStringLiteral("innkeeper"));
    QVERIFY(healedZh->greeting.contains(QStringLiteral("好多了")));
    QVERIFY(engine.hasFlag(QStringLiteral("marta_cured")));

    engine.setLocale(QStringLiteral("en"));
    QCOMPARE(engine.npcAt(6, 2)->greeting, curedEnGreeting);
}

void TestGameEngine::storyEventsWorkInEnglishLocale() {
    GameEngine engine;
    engine.setLocale(QStringLiteral("en"));

    // Aldous teaches Astral Slash
    engine.addItem(QStringLiteral("dragonfire_ale"), 1);
    engine.talkToNpc(QStringLiteral("aldous"));
    engine.submitDialogueKeyword(QStringLiteral("Ale"));
    QVERIFY(engine.hasFlag(QStringLiteral("aldous_taught")));
    QVERIFY(engine.party()[0].spells.contains(SpellId::AstralSlash));

    // Evelyn gives Dawnstar Elixir, Lyra joins, ambusher spawns
    teleport(engine, QStringLiteral("mistveil"), 12, 4);
    engine.talkToNpc(QStringLiteral("evelyn"));
    engine.submitDialogueKeyword(QStringLiteral("Elixir"));
    QVERIFY(engine.hasFlag(QStringLiteral("got_elixir")));
    QVERIFY(engine.hasFlag(QStringLiteral("lyra_joined")));
    QVERIFY(findMonster(engine, QStringLiteral("mv_ambush")));
    QCOMPARE(findMonster(engine, QStringLiteral("mv_ambush"))->name, QStringLiteral("Eclipse Ambusher"));

    // Seraphina duel starts on her tile
    teleport(engine, QStringLiteral("ironcrest"), 13, 10);
    engine.talkToNpc(QStringLiteral("seraphina_npc"));
    engine.submitDialogueKeyword(QStringLiteral("Duel"));
    const Monster* duel = findMonster(engine, QStringLiteral("duel_seraphina"));
    QVERIFY(duel);
    QCOMPARE(QPoint(duel->x, duel->y), QPoint(13, 9));
    QCOMPARE(duel->name, QStringLiteral("Seraphina (Duel)"));

    // Pippa joins in Sunken Temple
    teleport(engine, QStringLiteral("sunken_temple"), 12, 17);
    engine.talkToNpc(QStringLiteral("pippa"));
    engine.submitDialogueKeyword(QStringLiteral("Join"));
    QVERIFY(engine.hasFlag(QStringLiteral("pippa_joined")));
}

static QJsonObject readJson(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

void TestGameEngine::loadingShowsPartyInCurrentLanguage() {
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

void TestGameEngine::bossEventsMaySpawnAndRecruit() {
    // The warden's defeat adds a monster and a party member while an attack or spell is resolving.
    QJsonObject events = readJson(QStringLiteral(":/data/story/events.json"));
    QJsonArray bosses = events[QStringLiteral("bossDefeatEvents")].toArray();
    bosses.prepend(QJsonObject{
        { QStringLiteral("bossTag"), QStringLiteral("serpent_warden") },
        { QStringLiteral("actions"), QJsonArray{
            QJsonObject{ { QStringLiteral("type"), QStringLiteral("spawnMonster") },
                         { QStringLiteral("targetId"), QStringLiteral("mv_ambush") } },
            QJsonObject{ { QStringLiteral("type"), QStringLiteral("recruit") },
                         { QStringLiteral("targetId"), QStringLiteral("lyra") } } } }
    });
    events[QStringLiteral("bossDefeatEvents")] = bosses;
    const DataOverride data;
    QVERIFY(data.write(QStringLiteral("story/events.json"), QJsonDocument(events).toJson()));

    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("save.json"));
    for (const bool spell : { false, true }) {
        GameEngine engine;
        QVERIFY(engine.saveToFile(path));
        QJsonObject root = readJson(path);
        root[QStringLiteral("currentZoneId")] = QStringLiteral("whispering_woods");
        root[QStringLiteral("playerX")] = 22;
        root[QStringLiteral("playerY")] = 13;
        QJsonArray party = root[QStringLiteral("party")].toArray();
        QJsonObject hero = party[0].toObject();
        hero[QStringLiteral("spells")] = QJsonArray{ static_cast<int>(SpellId::TempestOfBlades) };
        hero[QStringLiteral("mp")] = 200;
        party[0] = hero;
        root[QStringLiteral("party")] = party;
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(root).toJson());
        file.close();
        QVERIFY(engine.loadFromFile(path));

        // Put the boss first, with another target after it for the area spell to hit.
        auto& monsters = engine.currentZoneMutable().monsters;
        std::reverse(monsters.begin(), monsters.end());
        QCOMPARE(monsters[0].bossTag, QStringLiteral("serpent_warden"));
        monsters[0].hp = 1;
        monsters[1].x = 21;
        monsters[1].y = 12;
        const int otherHp = monsters[1].hp;

        if (spell) engine.castSpellAt(22, 12);
        else engine.attackAtTile(22, 12);

        QVERIFY(!findMonster(engine, QStringLiteral("ww_warden"))->alive);
        QVERIFY(engine.hasFlag(QStringLiteral("serpent_defeated")));
        QCOMPARE(engine.party().size(), 2);
        const Monster* spawned = findMonster(engine, QStringLiteral("mv_ambush"));
        QVERIFY(spawned);
        QCOMPARE(spawned->hp, spawned->maxHp);
        QCOMPARE(engine.currentZone().monsters[1].hp < otherHp, spell);
    }
}

void TestGameEngine::loadWithoutSavedZoneUsesCampaignStart() {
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

void TestGameEngine::snowTownPassageAndQuestsWorkInBothLocales() {
    GameEngine engine;
    teleport(engine, QStringLiteral("ironcrest"), 13, 1);
    QVERIFY(engine.movePlayer(Direction::North));
    QCOMPARE(engine.currentZoneId(), QStringLiteral("snow_town"));
    QCOMPARE(QPoint(engine.playerX(), engine.playerY()), QPoint(2, 11));
    QVERIFY(engine.hasFlag(QStringLiteral("snow_town_entered")));

    // Return west to Ironcrest.
    teleport(engine, QStringLiteral("snow_town"), 1, 11);
    QVERIFY(engine.movePlayer(Direction::West));
    QCOMPARE(engine.currentZoneId(), QStringLiteral("ironcrest"));
    QCOMPARE(QPoint(engine.playerX(), engine.playerY()), QPoint(13, 2));

    // Travel back to Snow Town and complete Arbao's quest in zh-Hant.
    teleport(engine, QStringLiteral("ironcrest"), 13, 1);
    QVERIFY(engine.movePlayer(Direction::North));
    engine.addItem(QStringLiteral("roast_chicken"), 1);
    engine.talkToNpc(QStringLiteral("snow_arbao"));
    engine.submitDialogueKeyword(QStringLiteral("紅燒雞"));
    QVERIFY(engine.hasFlag(QStringLiteral("snow_arbao_fed")));
    QVERIFY(!engine.hasItem(QStringLiteral("roast_chicken")));
    QVERIFY(engine.hasItem(QStringLiteral("syndicator_dagger")));

    // Switch to English and complete the Girl in White and Chen Weisha quests.
    engine.setLocale(QStringLiteral("en"));
    QCOMPARE(engine.currentZone().name, QStringLiteral("Snow Town"));
    engine.addItem(QStringLiteral("bronze_hairpin"), 1);
    engine.talkToNpc(QStringLiteral("snow_girl"));
    engine.submitDialogueKeyword(QStringLiteral("Hairpin"));
    QVERIFY(engine.hasFlag(QStringLiteral("snow_got_invitation")));
    QVERIFY(!engine.hasItem(QStringLiteral("bronze_hairpin")));
    QVERIFY(engine.hasItem(QStringLiteral("hero_invitation")));
    // She no longer asks for the hairpin once she has it back.
    QString reply;
    QString alreadyGiven;
    const auto watching = connect(&engine, &GameEngine::dialogueUpdated, this, [&](const NPC& npc, const QString& text) {
        reply = text;
        alreadyGiven = npc.eventReplies.value(QStringLiteral("already_given"));
    });
    engine.submitDialogueKeyword(QStringLiteral("Invitation"));
    disconnect(watching);
    QVERIFY(!alreadyGiven.isEmpty());
    QCOMPARE(reply, alreadyGiven);

    // Defeat the Old Pine Bandit Chief, then collect the Silver-Washed Sword.
    for (Monster& m : engine.currentZoneMutable().monsters) {
        if (m.id == QStringLiteral("snow_bandit_chief")) {
            m.x = engine.playerX() + 1;
            m.y = engine.playerY();
            m.hp = 1;
            break;
        }
    }
    engine.attackAtTile(engine.playerX() + 1, engine.playerY());
    QVERIFY(engine.hasFlag(QStringLiteral("oldpine_chief_defeated")));
    engine.talkToNpc(QStringLiteral("snow_alchemist"));
    engine.submitDialogueKeyword(QStringLiteral("Bandits"));
    QVERIFY(engine.hasFlag(QStringLiteral("snow_alchemist_rewarded")));
    QVERIFY(engine.hasItem(QStringLiteral("silver_sword")));

    // Round-trip save & load in Snow Town preserves progress.
    QTemporaryDir dir;
    const QString savePath = dir.filePath(QStringLiteral("snow_save.json"));
    QVERIFY(engine.saveToFile(savePath));
    GameEngine loaded;
    QVERIFY(loaded.loadFromFile(savePath));
    QCOMPARE(loaded.currentZoneId(), QStringLiteral("snow_town"));
    QVERIFY(loaded.hasFlag(QStringLiteral("snow_arbao_fed")));
    QVERIFY(loaded.hasFlag(QStringLiteral("snow_got_invitation")));
    QVERIFY(loaded.hasFlag(QStringLiteral("snow_alchemist_rewarded")));
    QVERIFY(loaded.hasItem(QStringLiteral("syndicator_dagger")));
    QVERIFY(loaded.hasItem(QStringLiteral("hero_invitation")));
    QVERIFY(loaded.hasItem(QStringLiteral("silver_sword")));
}

void TestGameEngine::castersUseStavesCannotUseShieldsAndRecruitsHaveStartingGear() {
    GameEngine engine;
    // Recruit Lyra (caster)
    teleport(engine, QStringLiteral("mistveil"), 12, 4);
    engine.talkToNpc(QStringLiteral("evelyn"));
    engine.submitDialogueKeyword(QStringLiteral("靈藥"));
    QCOMPARE(engine.party().size(), 2);
    const Character& lyra = engine.party()[1];
    QVERIFY(lyra.isCaster);
    QCOMPARE(lyra.equipped.value(EquipSlot::Weapon), QStringLiteral("moonlight_staff"));
    QCOMPARE(lyra.equipped.value(EquipSlot::Armor), QStringLiteral("moonborn_vestments"));
    QCOMPARE(lyra.equipped.value(EquipSlot::Accessory), QStringLiteral("lunar_jade_ring"));

    // Lyra can wear rings and caster staves, cannot equip shields or swords
    engine.setActivePartyIndex(1);
    engine.addItem(QStringLiteral("iron_shield"), 1);
    engine.addItem(QStringLiteral("wooden_sword"), 1);
    engine.addItem(QStringLiteral("astral_scepter"), 1);
    engine.addItem(QStringLiteral("silver_ring"), 1);
    QVERIFY(!engine.equipItem(QStringLiteral("iron_shield")));
    QVERIFY(!engine.equipItem(QStringLiteral("wooden_sword")));
    QVERIFY(engine.equipItem(QStringLiteral("astral_scepter")));
    QVERIFY(engine.equipItem(QStringLiteral("silver_ring")));

    // Rowan (martial) cannot equip caster staves
    engine.setActivePartyIndex(0);
    engine.addItem(QStringLiteral("moonlight_staff"), 1);
    QVERIFY(!engine.equipItem(QStringLiteral("moonlight_staff")));

    // Recruit Pippa (caster)
    teleport(engine, QStringLiteral("sunken_temple"), 12, 17);
    engine.talkToNpc(QStringLiteral("pippa"));
    engine.submitDialogueKeyword(QStringLiteral("同行"));
    QCOMPARE(engine.party().size(), 3);
    const Character& pippa = engine.party()[2];
    QVERIFY(pippa.isCaster);
    QCOMPARE(pippa.equipped.value(EquipSlot::Weapon), QStringLiteral("verdant_staff"));
    QCOMPARE(pippa.equipped.value(EquipSlot::Armor), QStringLiteral("druid_mantle"));
    QCOMPARE(pippa.equipped.value(EquipSlot::Accessory), QStringLiteral("amber_leaf_ring"));

    // Save & load preserves isCaster and starting gear
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("caster_save.json"));
    QVERIFY(engine.saveToFile(path));
    GameEngine loaded;
    QVERIFY(loaded.loadFromFile(path));
    QVERIFY(loaded.party()[1].isCaster);
    QVERIFY(loaded.party()[2].isCaster);
    QCOMPARE(loaded.party()[1].equipped.value(EquipSlot::Weapon), QStringLiteral("astral_scepter"));
    QCOMPARE(loaded.party()[2].equipped.value(EquipSlot::Weapon), QStringLiteral("verdant_staff"));
}

void TestGameEngine::twoHandedWeaponsRuleOutShields() {
    // Only staves are two-handed in the game's own data, and Rowan cannot hold those.
    const QString blade = QStringLiteral("iron_blade");
    const QString shield = QStringLiteral("iron_shield");
    QJsonObject catalog = readJson(QStringLiteral(":/data/story/catalog.json"));
    QJsonArray items = catalog[QStringLiteral("items")].toArray();
    for (int i = 0; i < items.size(); ++i) {
        QJsonObject item = items[i].toObject();
        if (item[QStringLiteral("id")].toString() != blade) continue;
        item[QStringLiteral("twoHanded")] = true;
        items[i] = item;
    }
    catalog[QStringLiteral("items")] = items;
    const DataOverride data;
    QVERIFY(data.write(QStringLiteral("story/catalog.json"), QJsonDocument(catalog).toJson()));

    GameEngine engine;
    engine.addItem(blade, 1);
    engine.addItem(shield, 1);
    QVERIFY(engine.canEquipItem(engine.party()[0], shield));
    QVERIFY(engine.equipItem(shield));

    // Taking up the weapon puts the shield back in the bag, and it cannot be worn again.
    QVERIFY(engine.equipItem(blade));
    const auto& equipped = engine.party()[0].equipped;
    QCOMPARE(equipped.value(EquipSlot::Weapon), blade);
    QVERIFY(!equipped.contains(EquipSlot::Shield));
    QCOMPARE(engine.inventory().value(shield), 1);
    QVERIFY(!engine.canEquipItem(engine.party()[0], shield));
    QVERIFY(!engine.equipItem(shield));
    QVERIFY(!equipped.contains(EquipSlot::Shield));
    QCOMPARE(engine.inventory().value(shield), 1);

    // With the weapon put away the shield fits again.
    QVERIFY(engine.unequipSlot(EquipSlot::Weapon));
    QVERIFY(engine.equipItem(shield));
    QCOMPARE(equipped.value(EquipSlot::Shield), shield);
}

QTEST_MAIN(TestGameEngine)
#include "tst_gameengine.moc"
