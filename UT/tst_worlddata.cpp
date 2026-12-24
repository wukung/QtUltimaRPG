#include <QtTest>
#include "WorldData.h"

class TestWorldData : public QObject {
    Q_OBJECT
private slots:
    void mapsExistAndHaveValidBounds();
    void portalsTargetWalkableTiles();
    void entityReferencesValid();
};

void TestWorldData::mapsExistAndHaveValidBounds() {
    const auto maps = WorldData::createWorldMaps();
    const QStringList expected = {
        QStringLiteral("harborwatch"),
        QStringLiteral("mistveil"),
        QStringLiteral("ironcrest"),
        QStringLiteral("whispering_woods"),
        QStringLiteral("spire_of_seals"),
        QStringLiteral("sunken_temple")
    };
    for (const QString& id : expected) {
        QVERIFY2(maps.contains(id), qPrintable(QStringLiteral("Missing map: ") + id));
        const MapZone& z = maps.value(id);
        QVERIFY(z.width >= 20 && z.height >= 18);
        QCOMPARE(z.tiles.size(), z.width * z.height);
        QCOMPARE(z.explored.size(), z.width * z.height);
    }
}

void TestWorldData::portalsTargetWalkableTiles() {
    const auto maps = WorldData::createWorldMaps();
    for (auto it = maps.constBegin(); it != maps.constEnd(); ++it) {
        const MapZone& z = it.value();
        for (const Portal& p : z.portals) {
            QVERIFY2(z.inBounds(p.x, p.y), qPrintable(QStringLiteral("Portal out of bounds on ") + z.id));
            QVERIFY2(maps.contains(p.targetZoneId), qPrintable(QStringLiteral("Invalid targetZoneId: ") + p.targetZoneId));
            const MapZone& dest = maps.value(p.targetZoneId);
            QVERIFY2(dest.inBounds(p.targetX, p.targetY),
                     qPrintable(QStringLiteral("Target coords out of bounds in ") + p.targetZoneId));
            TileType destTile = dest.tileAt(p.targetX, p.targetY);
            QVERIFY2(isTileWalkable(destTile),
                     qPrintable(QStringLiteral("Portal lands on unwalkable tile in %1 (%2,%3): %4")
                                    .arg(p.targetZoneId).arg(p.targetX).arg(p.targetY).arg(tileDisplayName(destTile))));
        }
    }
}

void TestWorldData::entityReferencesValid() {
    const auto maps = WorldData::createWorldMaps();
    const auto items = WorldData::createItems();
    const auto spells = WorldData::createSpells();
    const auto party = WorldData::createInitialParty();

    QVERIFY(!party.isEmpty());
    for (const Character& c : party) {
        for (SpellId sp : c.spells) QVERIFY(spells.contains(sp));
        for (const QString& eq : c.equipped) QVERIFY(items.contains(eq));
    }

    for (auto it = maps.constBegin(); it != maps.constEnd(); ++it) {
        const MapZone& z = it.value();
        for (const NPC& n : z.npcs) {
            QVERIFY2(z.inBounds(n.x, n.y), qPrintable(n.id));
            for (const QString& sid : n.shopItemIds) {
                QVERIFY2(items.contains(sid), qPrintable(sid));
            }
        }
        for (const Monster& m : z.monsters) {
            QVERIFY2(z.inBounds(m.x, m.y), qPrintable(m.id));
            if (!m.dropItemId.isEmpty()) QVERIFY2(items.contains(m.dropItemId), qPrintable(m.dropItemId));
        }
        for (const ChestData& c : z.chests) {
            QVERIFY2(z.inBounds(c.x, c.y), qPrintable(z.id + QStringLiteral(" chest")));
            for (const QString& id : c.itemIds) QVERIFY2(items.contains(id), qPrintable(id));
        }
        for (const MapItem& mi : z.items) {
            QVERIFY2(z.inBounds(mi.x, mi.y), qPrintable(mi.id));
            QVERIFY2(items.contains(mi.itemId), qPrintable(mi.itemId));
        }
    }
}

QTEST_MAIN(TestWorldData)
#include "tst_worlddata.moc"
