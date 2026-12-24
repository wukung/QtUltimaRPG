#include <QtTest>
#include <QTemporaryDir>
#include "GameEngine.h"

class TestGameEngine : public QObject {
    Q_OBJECT
private slots:
    void movementAndWallCollision();
    void lineOfSightBlocksBehindWalls();
    void aldousTeachesAstralSlashForAle();
    void mistveilStatuesLowerBarrier();
    void equipUpdatesStats();
    void saveAndLoadRoundTrip();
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

QTEST_MAIN(TestGameEngine)
#include "tst_gameengine.moc"
