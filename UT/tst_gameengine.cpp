#include <QtTest>
#include <QJsonArray>
#include "TestSupport.h"

class TestGameEngine : public QObject {
    Q_OBJECT
private slots:
    void movementAndWallCollision();
    void lineOfSightBlocksBehindWalls();
    void aldousTeachesAstralSlashForAle();
    void mistveilStatuesLowerBarrier();
    void equipUpdatesStats();
    void defeatedPartyCannotCampOrSave();
    void leversOpenCavernGate();
    void martaMovesBesideHerBedAfterTreatment();
    void duelStartsOnSeraphinasOwnTile();
    void lateRecruitsHaveStatsForTheirLevel();
    void wallsBlockTalkingAndLooting();
    void obstaclesBlockAttacksAndSpells_data();
    void obstaclesBlockAttacksAndSpells();
    void cannotCampNearEnemies();
    void lightsDoNotRevealThroughWalls();
    void switchingLocaleUpdatesDialogueAndPreservesState();
    void storyEventsWorkInEnglishLocale();
    void bossEventsMaySpawnAndRecruit();
    void lazyZoneAndChunkStreamingAroundPlayer();
    void wildMonstersRespawnAfterTurns();
    void mapMonsterRespawnsOnlyWhilePlayerIsAway();
    void storyAmbusherStaysDead();
    void portalToMissingMapKeepsPlayer();
    void puzzlePartsMayBeFarApart();
    void eventsMaySpawnInUnvisitedZones();

};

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
        for (int i = 0; i < monsters.size(); ++i) {
            if (monsters[i].bossTag == QStringLiteral("serpent_warden")) {
                monsters.swapItemsAt(0, i);
                break;
            }
        }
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

void TestGameEngine::lazyZoneAndChunkStreamingAroundPlayer() {
    GameEngine engine;
    QCOMPARE(engine.loadedZoneCount(), 1);
    QVERIFY(engine.currentZone().isTileInActiveChunk(engine.playerX(), engine.playerY()));
    QVERIFY(!engine.currentZone().isTileInActiveChunk(engine.currentZone().width - 1, engine.currentZone().height - 1));

    // Stepping into a portal lazily hydrates the destination zone.
    teleport(engine, QStringLiteral("mistveil"), 12, 17);
    QCOMPARE(engine.currentZoneId(), QStringLiteral("mistveil"));
    QCOMPARE(engine.loadedZoneCount(), 2);
}

void TestGameEngine::wildMonstersRespawnAfterTurns() {
    GameEngine engine;
    MapZone& z = engine.currentZoneMutable();
    const int sx = engine.playerX() + 10;
    const int sy = engine.playerY();
    for (int x = engine.playerX(); x <= sx + 1; ++x) z.setTile(x, sy, TileType::Grass);
    z.objects.clear();
    z.npcs.clear();
    z.monsters.clear();

    Monster wild;
    wild.id = QStringLiteral("t_wild");
    wild.spriteId = QStringLiteral("wild_boar");
    wild.x = sx;
    wild.y = sy;
    wild.spawnX = sx;
    wild.spawnY = sy;
    wild.hp = 0;
    wild.maxHp = 40;
    wild.alive = false;
    wild.respawnTurns = 3;
    wild.deadTurns = 0;
    z.monsters.append(wild);

    Monster boss = wild;
    boss.id = QStringLiteral("t_boss");
    boss.x = sx + 1;
    boss.spawnX = sx + 1;
    boss.bossTag = QStringLiteral("test_boss");
    boss.respawnTurns = 3;
    z.monsters.append(boss);

    // Move 3 turns far enough from (sx, sy) (>= 8 Manhattan distance).
    for (int i = 0; i < 3; ++i) {
        engine.currentZoneMutable().setTile(engine.playerX(), engine.playerY() + 1, TileType::Grass);
        engine.movePlayer(i % 2 == 0 ? Direction::South : Direction::North);
    }
    const Monster* mWild = findMonster(engine, QStringLiteral("t_wild"));
    const Monster* mBoss = findMonster(engine, QStringLiteral("t_boss"));
    QVERIFY(mWild && mWild->alive);
    QCOMPARE(mWild->hp, mWild->maxHp);
    QCOMPARE(QPoint(mWild->x, mWild->y), QPoint(sx, sy));
    QVERIFY(mBoss && !mBoss->alive);
}

void TestGameEngine::mapMonsterRespawnsOnlyWhilePlayerIsAway() {
    GameEngine engine;
    const QString id = QStringLiteral("hw_bandit1");
    teleport(engine, QStringLiteral("harborwatch"), 46, 18);
    auto& monsters = engine.currentZoneMutable().monsters;
    monsters.removeIf([&](const Monster& m) { return m.id != id; }); // nobody else to interrupt
    monsters[0].x = 47; // killed away from its spawn point
    monsters[0].y = 18;
    monsters[0].hp = 1;
    for (int i = 0; i < 50 && findMonster(engine, id)->alive; ++i) engine.attackAtTile(47, 18);
    QVERIFY(!findMonster(engine, id)->alive);
    const int turns = findMonster(engine, id)->respawnTurns;
    QVERIFY(turns > 0);

    auto pace = [&engine](int steps) {
        for (int i = 0; i < steps; ++i) engine.movePlayer(i % 2 ? Direction::West : Direction::East);
    };
    pace(turns + 5);
    QVERIFY2(!findMonster(engine, id)->alive, "must not appear beside the player");
    teleport(engine, QStringLiteral("harborwatch"), 13, 8);
    pace(2);
    const Monster* m = findMonster(engine, id);
    QVERIFY(m->alive);
    QCOMPARE(m->hp, m->maxHp);
    QCOMPARE(QPoint(m->x, m->y), QPoint(46, 17));
}

void TestGameEngine::storyAmbusherStaysDead() {
    const StoryData story = WorldData::loadStoryData();
    for (const Monster& m : story.spawnedMonsters) QVERIFY2(m.respawnTurns == 0, qPrintable(m.id));

    GameEngine engine;
    teleport(engine, QStringLiteral("mistveil"), 13, 30);
    auto& monsters = engine.currentZoneMutable().monsters;
    monsters = { story.spawnedMonsters.value(QStringLiteral("mv_ambush")) };
    monsters[0].alive = false;
    for (int i = 0; i < 60; ++i) engine.movePlayer(i % 2 ? Direction::West : Direction::East);
    QVERIFY(!findMonster(engine, QStringLiteral("mv_ambush"))->alive);
}

void TestGameEngine::portalToMissingMapKeepsPlayer() {
    DataOverride data;
    QFile file(QStringLiteral(":/data/maps/index.json"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QJsonObject index = QJsonDocument::fromJson(file.readAll()).object();
    QJsonArray maps = index[QStringLiteral("maps")].toArray();
    maps.append(QStringLiteral("lost_isle"));
    index[QStringLiteral("maps")] = maps;
    QVERIFY(data.write(QStringLiteral("maps/index.json"), QJsonDocument(index).toJson()));

    GameEngine engine;
    const QString zone = engine.currentZoneId();
    teleport(engine, QStringLiteral("lost_isle"), 3, 3);
    QCOMPARE(engine.currentZoneId(), zone);
    QCOMPARE(engine.loadedZoneCount(), 1);
    QVERIFY(engine.currentZone().width > 0);
    QVERIFY(engine.movePlayer(Direction::North));
}

void TestGameEngine::puzzlePartsMayBeFarApart() {
    QStringList rows(20, QString(60, QLatin1Char('.')));
    rows[5][5] = QLatin1Char('l');
    rows[5][50] = QLatin1Char('l');
    rows[8][50] = QLatin1Char('G');
    const QJsonObject map{ { QStringLiteral("id"), QStringLiteral("harborwatch") },
                           { QStringLiteral("rows"), QJsonArray::fromStringList(rows) } };
    DataOverride data;
    QVERIFY(data.write(QStringLiteral("maps/harborwatch.json"), QJsonDocument(map).toJson()));

    GameEngine engine;
    teleport(engine, QStringLiteral("harborwatch"), 5, 6);
    engine.useTile(5, 5);
    QCOMPARE(engine.currentZone().tileAt(5, 5), TileType::LeverOn);
    QVERIFY(!engine.hasFlag(QStringLiteral("cavern_portcullis_open")));
    teleport(engine, QStringLiteral("harborwatch"), 50, 6);
    engine.useTile(50, 5);
    QVERIFY(engine.hasFlag(QStringLiteral("cavern_portcullis_open")));
    QCOMPARE(engine.currentZone().tileAt(50, 8), TileType::PortcullisOpen);
}

void TestGameEngine::eventsMaySpawnInUnvisitedZones() {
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

    GameEngine engine;
    teleport(engine, QStringLiteral("ironcrest"), 13, 17);
    QCOMPARE(engine.currentZoneId(), QStringLiteral("ironcrest"));
    QVERIFY(engine.hasFlag(QStringLiteral("t_spawned")));
    teleport(engine, QStringLiteral("mistveil"), 12, 17);
    QVERIFY(findMonster(engine, QStringLiteral("mv_ambush")));
}

QTEST_MAIN(TestGameEngine)
#include "tst_gameengine.moc"
