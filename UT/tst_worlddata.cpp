#include <QtTest>
#include <climits>
#include <QJsonArray>
#include "TestSupport.h"

class TestWorldData : public QObject {
    Q_OBJECT
private slots:
    void tileTypeValuesMatchSavedGames();
    void mapsExistAndHaveValidBounds();
    void portalsTargetWalkableTiles();
    void entityReferencesValid();
    void chestsAreVisibleAndReachable();
    void cavernGateGuardsWarden();
    void spireBarrierGuardsArchon();
    void everyZoneIsConnectedByPortals();
    void carpetsLieOnIndoorFloors();
    void treesShareTheGroundAroundThem();
    void torchesHangOnTheWallAroundThem();
    void decorationsStandOnFreeTiles();
    void externalDataFilesLoadAndValidate();
    void externalDataRootOverrideWorks();
    void brokenOverrideFallsBackToEmbeddedData();
    void partialLocaleOverrideKeepsOtherText();
    void validationReportsMissingStartZone();
    void expandedMapsHaveProperScaleAndGrindingMonsters();
    void everythingPlacedCanBeReached();
    void signsStandOnSignposts();
    void deferredZonesMatchFullZones();
    void validationReportsDuplicateIds();
    void portalsLeadBackToWhereTheyCameFrom();

private:
    static QSet<QPoint> reachableFrom(const MapZone& z, const QVector<QPoint>& starts);
    static bool canTouch(const QSet<QPoint>& reachable, const QPoint& p);
};

void TestWorldData::mapsExistAndHaveValidBounds() {
    const auto maps = WorldData::createWorldMaps();
    const QStringList expected = {
        QStringLiteral("harborwatch"),
        QStringLiteral("mistveil"),
        QStringLiteral("ironcrest"),
        QStringLiteral("whispering_woods"),
        QStringLiteral("spire_of_seals"),
        QStringLiteral("sunken_temple"),
        QStringLiteral("snow_town")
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

    const StoryData story = WorldData::loadStoryData();
    for (const QString& rid : { QStringLiteral("lyra"), QStringLiteral("seraphina"), QStringLiteral("pippa") }) {
        QVERIFY2(story.recruits.contains(rid), qPrintable(rid));
        const Character& rc = story.recruits.value(rid).templateChar;
        QVERIFY2(rc.equipped.contains(EquipSlot::Weapon), qPrintable(rid + QStringLiteral(" missing starting weapon")));
        QVERIFY2(rc.equipped.size() >= 3, qPrintable(rid + QStringLiteral(" needs full starting gear")));
        for (const QString& eq : rc.equipped) {
            QVERIFY2(items.contains(eq), qPrintable(eq));
            QVERIFY2(equipBlock(rc, items.value(eq), items) == EquipBlock::None, qPrintable(rid + QStringLiteral(" cannot equip ") + eq));
        }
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

// Tiles the player can walk to, opening ordinary doors on the way.
QSet<QPoint> TestWorldData::reachableFrom(const MapZone& z, const QVector<QPoint>& starts) {
    QSet<QPoint> seen;
    QVector<QPoint> queue = starts;
    while (!queue.isEmpty()) {
        const QPoint p = queue.takeLast();
        if (seen.contains(p) || !z.inBounds(p.x(), p.y())) continue;
        const TileType t = z.tileAt(p.x(), p.y());
        if (!isTileWalkable(t) && t != TileType::DoorClosed) continue;
        seen.insert(p);
        queue << p + QPoint(1, 0) << p + QPoint(-1, 0) << p + QPoint(0, 1) << p + QPoint(0, -1);
    }
    return seen;
}

bool TestWorldData::canTouch(const QSet<QPoint>& reachable, const QPoint& p) {
    return reachable.contains(p + QPoint(1, 0)) || reachable.contains(p + QPoint(-1, 0))
        || reachable.contains(p + QPoint(0, 1)) || reachable.contains(p + QPoint(0, -1));
}

void TestWorldData::chestsAreVisibleAndReachable() {
    const auto maps = WorldData::createWorldMaps();
    for (MapZone z : maps) {
        // Assume that the zone's puzzles are solved.
        for (TileType& t : z.tiles) {
            if (t == TileType::PortcullisClosed || t == TileType::MistBarrier) t = TileType::Path;
        }
        QVector<QPoint> entrances;
        for (const MapZone& from : maps) {
            for (const Portal& p : from.portals) {
                if (p.targetZoneId == z.id) entrances << QPoint(p.targetX, p.targetY);
            }
        }
        const QSet<QPoint> reachable = reachableFrom(z, entrances);
        for (const ChestData& c : z.chests) {
            const QString where = QStringLiteral("%1 chest (%2,%3)").arg(z.id).arg(c.x).arg(c.y);
            QVERIFY2(z.tileAt(c.x, c.y) == TileType::ChestClosed, qPrintable(where));
            QVERIFY2(canTouch(reachable, QPoint(c.x, c.y)), qPrintable(where));
        }
    }
}

void TestWorldData::cavernGateGuardsWarden() {
    MapZone z = WorldData::createWorldMaps().value(QStringLiteral("whispering_woods"));
    const QVector<QPoint> entrance = { QPoint(2, 10) };
    const QPoint warden(22, 12);
    const QPoint exitPortal(22, 18);

    const QSet<QPoint> before = reachableFrom(z, entrance);
    int levers = 0;
    for (int y = 0; y < z.height; ++y) {
        for (int x = 0; x < z.width; ++x) {
            if (z.tileAt(x, y) != TileType::LeverOff) continue;
            ++levers;
            QVERIFY(canTouch(before, QPoint(x, y)));
        }
    }
    QCOMPARE(levers, 2);
    QVERIFY(!before.contains(warden));
    QVERIFY(!before.contains(exitPortal));

    for (TileType& t : z.tiles) {
        if (t == TileType::PortcullisClosed) t = TileType::PortcullisOpen;
    }
    const QSet<QPoint> after = reachableFrom(z, entrance);
    QVERIFY(after.contains(warden));
    QVERIFY(after.contains(exitPortal));
}

void TestWorldData::spireBarrierGuardsArchon() {
    MapZone z = WorldData::createWorldMaps().value(QStringLiteral("spire_of_seals"));
    const QVector<QPoint> entrance = { QPoint(14, 18) };
    const QPoint archon(13, 3);
    const QPoint exitPortal(13, 1);

    const QSet<QPoint> before = reachableFrom(z, entrance);
    int pillars = 0;
    for (int y = 0; y < z.height; ++y) {
        for (int x = 0; x < z.width; ++x) {
            if (z.tileAt(x, y) != TileType::SevenStarPillarOff) continue;
            ++pillars;
            QVERIFY(canTouch(before, QPoint(x, y)));
        }
    }
    QCOMPARE(pillars, 3);
    QVERIFY(!before.contains(archon));
    QVERIFY(!before.contains(exitPortal));

    for (TileType& t : z.tiles) {
        if (t == TileType::MistBarrier) t = TileType::DarkFloor;
    }
    const QSet<QPoint> after = reachableFrom(z, entrance);
    QVERIFY(after.contains(archon));
    QVERIFY(after.contains(exitPortal));
}

void TestWorldData::everyZoneIsConnectedByPortals() {
    const auto maps = WorldData::createWorldMaps();
    QSet<QString> seen = { QStringLiteral("harborwatch") };
    QStringList queue = { QStringLiteral("harborwatch") };
    while (!queue.isEmpty()) {
        for (const Portal& p : maps.value(queue.takeFirst()).portals) {
            if (seen.contains(p.targetZoneId)) continue;
            seen.insert(p.targetZoneId);
            queue.append(p.targetZoneId);
        }
    }
    for (auto it = maps.constBegin(); it != maps.constEnd(); ++it) {
        QVERIFY2(seen.contains(it.key()), qPrintable(QStringLiteral("No way to reach ") + it.key()));
    }

    // The road east stays closed until Marta is cured.
    bool found = false;
    for (const Portal& p : maps.value(QStringLiteral("harborwatch")).portals) {
        if (p.targetZoneId != QStringLiteral("ironcrest")) continue;
        found = true;
        QCOMPARE(QPoint(p.x, p.y), QPoint(59, 10));
        QCOMPARE(p.requiredFlag, QStringLiteral("marta_cured"));
        QVERIFY(!p.lockedMessage.isEmpty());
    }
    QVERIFY(found);

    // Ironcrest connects north to the ES2 Snow Town extension, and Snow Town connects back.
    bool icToSnow = false;
    for (const Portal& p : maps.value(QStringLiteral("ironcrest")).portals) {
        if (p.targetZoneId == QStringLiteral("snow_town")) icToSnow = true;
    }
    bool snowToIc = false;
    for (const Portal& p : maps.value(QStringLiteral("snow_town")).portals) {
        if (p.targetZoneId == QStringLiteral("ironcrest")) snowToIc = true;
    }
    QVERIFY(icToSnow);
    QVERIFY(snowToIc);
}

void TestWorldData::carpetsLieOnIndoorFloors() {
    const auto maps = WorldData::createWorldMaps();
    for (const MapZone& z : maps) {
        for (int y = 0; y < z.height; ++y) {
            for (int x = 0; x < z.width; ++x) {
                const TileType t = z.tileAt(x, y);
                if (t != TileType::CarpetRed && t != TileType::CarpetBlue && t != TileType::Altar) continue;
                const TileType g = z.groundAt(x, y);
                QVERIFY2(g == TileType::StoneFloor || g == TileType::DarkFloor || g == TileType::WoodFloor ||
                         g == TileType::ObsidianFloor || g == TileType::SunkenFloor,
                         qPrintable(QStringLiteral("%1 (%2,%3) lies on %4").arg(z.id).arg(x).arg(y).arg(tileDisplayName(g))));
            }
        }
    }
    // The chest in the shrine shares its floor.
    QCOMPARE(maps.value(QStringLiteral("mistveil")).groundAt(11, 2), TileType::StoneFloor);
}

void TestWorldData::treesShareTheGroundAroundThem() {
    const auto maps = WorldData::createWorldMaps();
    const QMap<QString, TileType> expected = {
        { QStringLiteral("whispering_woods"), TileType::MossFloor },
        { QStringLiteral("mistveil"), TileType::MoonGrass },
    };
    for (auto it = expected.constBegin(); it != expected.constEnd(); ++it) {
        const MapZone& z = maps[it.key()];
        int plants = 0;
        for (int y = 0; y < z.height; ++y) {
            for (int x = 0; x < z.width; ++x) {
                const TileType t = z.tileAt(x, y);
                if (!isFoliage(t)) continue;
                ++plants;
                QVERIFY2(z.groundAt(x, y) == it.value(),
                         qPrintable(QStringLiteral("%1 (%2,%3)").arg(z.id).arg(x).arg(y)));
            }
        }
        QVERIFY(plants > 0);
    }

    // Anywhere else, a plant beside natural ground stands on natural ground too.
    for (const MapZone& z : maps) {
        for (int y = 0; y < z.height; ++y) {
            for (int x = 0; x < z.width; ++x) {
                if (!isFoliage(z.tileAt(x, y))) continue;
                bool beside = false;
                for (const QPoint& d : { QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1) }) {
                    beside |= z.inBounds(x + d.x(), y + d.y()) && isNaturalGround(z.tileAt(x + d.x(), y + d.y()));
                }
                QVERIFY2(!beside || isNaturalGround(z.groundAt(x, y)),
                         qPrintable(QStringLiteral("%1 (%2,%3)").arg(z.id).arg(x).arg(y)));
            }
        }
    }
    // A palm between beach and path, and the banyan in the paved square.
    QCOMPARE(maps[QStringLiteral("harborwatch")].groundAt(6, 15), TileType::Sand);
    QCOMPARE(maps[QStringLiteral("snow_town")].groundAt(12, 10), TileType::FlagstonePath);
}

void TestWorldData::torchesHangOnTheWallAroundThem() {
    DataOverride data;
    QVERIFY(data.write(QStringLiteral("maps/index.json"), R"({"maps":["torches"]})"));
    QVERIFY(data.write(QStringLiteral("maps/torches.json"),
                       R"({"id":"torches","rows":["HiH.DiD",".......","#i#..i.","......."]})"));
    const MapZone z = WorldData::createWorldMaps().value(QStringLiteral("torches"));
    QCOMPARE(z.tileAt(1, 0), TileType::TorchWall);
    QCOMPARE(z.groundAt(1, 0), TileType::WoodWall);
    QCOMPARE(z.groundAt(5, 0), TileType::DungeonWall);
    QCOMPARE(z.groundAt(1, 2), TileType::StoneWall);
    // Free-standing: the usual wall of the zone.
    QCOMPARE(z.groundAt(5, 2), TileType::StoneWall);
}

void TestWorldData::decorationsStandOnFreeTiles() {
    // Banners hang on walls; everything else needs a floor or a piece of furniture.
    const auto maps = WorldData::createWorldMaps();
    QStringList misplaced;
    for (const MapZone& z : maps) {
        for (const MapObject& o : z.objects) {
            const TileType t = z.tileAt(o.x, o.y);
            if (isTileWalkable(t) || t == TileType::Table || t == TileType::Counter) continue;
            if (o.objectId.contains(QStringLiteral("banner")) && isTileOpaque(t)) continue;
            misplaced.append(QStringLiteral("%1/%2 on %3").arg(z.id, o.id, tileDisplayName(t)));
        }
    }
    QVERIFY2(misplaced.isEmpty(), qPrintable(misplaced.join(QStringLiteral("; "))));
}

void TestWorldData::tileTypeValuesMatchSavedGames() {
    // 存檔以整數記錄地塊。這些是 v1.0.1 的值，改動會讓舊存檔的地圖錯亂。
    QCOMPARE(static_cast<int>(TileType::RoofRed), 19);
    QCOMPARE(static_cast<int>(TileType::Tree), 21);
    QCOMPARE(static_cast<int>(TileType::DoorClosed), 28);
    QCOMPARE(static_cast<int>(TileType::Portal), 46);
    QCOMPARE(static_cast<int>(TileType::StairsUp), 48);
}

void TestWorldData::externalDataFilesLoadAndValidate() {
    const QStringList errors = WorldData::validateAllData();
    QVERIFY2(errors.isEmpty(), qPrintable(errors.join(QLatin1Char('\n'))));
    const auto locales = WorldData::availableLocales();
    QVERIFY(locales.size() >= 2);
}

void TestWorldData::externalDataRootOverrideWorks() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir(dir.path()).mkpath(QStringLiteral("locales/en")));
    QFile storyFile(dir.filePath(QStringLiteral("locales/en/story.json")));
    QVERIFY(storyFile.open(QIODevice::WriteOnly));
    storyFile.write(R"({
        "zones": {
            "harborwatch": { "name": "Modded Port", "subtitle": "Loaded from disk" }
        }
    })");
    storyFile.close();

    WorldData::setDataRoot(dir.path());
    const auto enMaps = WorldData::createWorldMaps(QStringLiteral("en"));
    WorldData::setDataRoot(QString());

    QCOMPARE(enMaps.value(QStringLiteral("harborwatch")).name, QStringLiteral("Modded Port"));
    QCOMPARE(enMaps.value(QStringLiteral("harborwatch")).subtitle, QStringLiteral("Loaded from disk"));
    // Unspecified keys fall back to embedded resources.
    QVERIFY(!enMaps.value(QStringLiteral("mistveil")).name.isEmpty());
}

void TestWorldData::brokenOverrideFallsBackToEmbeddedData() {
    const auto stock = WorldData::createWorldMaps();
    const DataOverride data;
    QVERIFY(data.write(QStringLiteral("maps/harborwatch.json"), "{ \"id\": \"harborwatch\",, }"));
    QVERIFY(data.write(QStringLiteral("story/catalog.json"), "{"));

    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("harborwatch\\.json")));
    const auto maps = WorldData::createWorldMaps();
    QCOMPARE(maps.keys(), stock.keys());
    QCOMPARE(maps[QStringLiteral("harborwatch")].tiles, stock[QStringLiteral("harborwatch")].tiles);
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("catalog\\.json")));
    QVERIFY(!WorldData::createItems().isEmpty());

    // The fallback must not hide the mistake from validation.
    const QString errors = WorldData::validateAllData().join(QLatin1Char('\n'));
    QVERIFY(errors.contains(QStringLiteral("harborwatch.json")));
    QVERIFY(errors.contains(QStringLiteral("catalog.json")));
}

void TestWorldData::partialLocaleOverrideKeepsOtherText() {
    const QByteArray story = R"({ "zones": { "harborwatch": { "name": "Modded Port" } } })";
    for (const QString& locale : { QStringLiteral("zh-Hant"), QStringLiteral("en") }) {
        const auto stockMaps = WorldData::createWorldMaps(locale);
        const auto stockItems = WorldData::createItems(locale);
        const QString stockHero = WorldData::createInitialParty(locale).first().name;
        const QString stockLog = WorldData::loadStoryData(locale).openingLogLines.first().text;
        QVERIFY(!stockHero.isEmpty() && !stockLog.isEmpty());

        const DataOverride data;
        QVERIFY(data.write(QStringLiteral("locales/%1/story.json").arg(locale), story));
        const auto maps = WorldData::createWorldMaps(locale);
        const QString harbor = QStringLiteral("harborwatch");
        QCOMPARE(maps[harbor].name, QStringLiteral("Modded Port"));
        QCOMPARE(maps[harbor].subtitle, stockMaps[harbor].subtitle);
        QCOMPARE(maps[QStringLiteral("mistveil")].name, stockMaps[QStringLiteral("mistveil")].name);
        QCOMPARE(WorldData::createInitialParty(locale).first().name, stockHero);
        QCOMPARE(WorldData::loadStoryData(locale).openingLogLines.first().text, stockLog);
        const auto items = WorldData::createItems(locale);
        for (const Item& item : items) QCOMPARE(item.name, stockItems[item.id].name);
        // Text that is left out comes from the embedded files, so it is not an error.
        QCOMPARE(WorldData::validateAllData(), QStringList());
    }
}

void TestWorldData::validationReportsMissingStartZone() {
    const DataOverride data;
    QVERIFY(data.write(QStringLiteral("maps/index.json"), R"({ "maps": ["mistveil"] })"));
    QVERIFY(WorldData::validateAllData().join(QLatin1Char('\n')).contains(QStringLiteral("start zone: harborwatch")));
}

void TestWorldData::expandedMapsHaveProperScaleAndGrindingMonsters() {
    const auto maps = WorldData::createWorldMaps();
    int totalMonsters = 0;
    int totalRespawners = 0;
    for (auto it = maps.constBegin(); it != maps.constEnd(); ++it) {
        const MapZone& z = it.value();
        QVERIFY2(z.width >= 56 && z.height >= 44, qPrintable(QStringLiteral("%1 is %2x%3").arg(z.id).arg(z.width).arg(z.height)));
        totalMonsters += z.monsters.size();
        for (const Monster& m : z.monsters) {
            if (m.respawnTurns > 0 && m.bossTag.isEmpty()) ++totalRespawners;
        }
    }
    QVERIFY2(totalMonsters >= 80, qPrintable(QStringLiteral("Expected >=80 monsters, got %1").arg(totalMonsters)));
    QVERIFY2(totalRespawners >= 60, qPrintable(QStringLiteral("Expected >=60 respawning monsters, got %1").arg(totalRespawners)));
    QVERIFY(WorldData::createInitialQuests().size() >= 17);
}

// Unlike reachableFrom, this respects what stops a walking player: portals carry them away, and
// people and solid objects never step aside.
void TestWorldData::everythingPlacedCanBeReached() {
    const auto maps = WorldData::createWorldMaps();
    const StoryData story = WorldData::loadStoryData();
    // Closed off on purpose: fires burn before the great hall's south gate, and the smith works in his doorway.
    const QSet<QString> sealedDoors = { QStringLiteral("ironcrest 13,14"), QStringLiteral("ironcrest 14,14"),
                                        QStringLiteral("snow_town 18,21") };
    QStringList problems;
    for (MapZone z : maps) {
        for (TileType& t : z.tiles) {
            if (t == TileType::PortcullisClosed || t == TileType::MistBarrier) t = TileType::Path;
        }
        QSet<QPoint> blocked, portals;
        for (const NPC& n : z.npcs) if (n.visible) blocked.insert(QPoint(n.x, n.y));
        for (const MapObject& o : z.objects) if (o.blocksMovement) blocked.insert(QPoint(o.x, o.y));
        for (const Portal& p : z.portals) portals.insert(QPoint(p.x, p.y));

        QVector<QPoint> queue;
        if (story.start.zoneId == z.id) queue << QPoint(story.start.x, story.start.y);
        for (const MapZone& from : maps) {
            for (const Portal& p : from.portals) {
                if (p.targetZoneId == z.id) queue << QPoint(p.targetX, p.targetY);
            }
        }
        const QVector<QPoint> arrivals = queue;
        const QPoint steps[] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
        QSet<QPoint> seen;
        while (!queue.isEmpty()) {
            const QPoint p = queue.takeLast();
            if (seen.contains(p) || blocked.contains(p) || !z.inBounds(p.x(), p.y())) continue;
            const TileType t = z.tileAt(p.x(), p.y());
            if (!isTileWalkable(t) && t != TileType::DoorClosed && t != TileType::ChestClosed) continue;
            seen.insert(p);
            if (portals.contains(p) && !arrivals.contains(p)) continue; // walking off an arrival portal is fine
            for (const QPoint& d : steps) queue << p + d;
        }

        auto expect = [&](bool ok, const QString& what, int x, int y) {
            if (!ok) problems << QStringLiteral("%1 %2 (%3,%4)").arg(z.id, what).arg(x).arg(y);
        };
        for (const NPC& n : z.npcs) {
            // Shopkeepers are talked to across their counter.
            bool near = canTouch(seen, QPoint(n.x, n.y));
            for (const QPoint& d : steps) {
                const QPoint c = QPoint(n.x, n.y) + d;
                if (z.tileAt(c.x(), c.y()) == TileType::Counter && canTouch(seen, c)) near = true;
            }
            expect(near, n.id, n.x, n.y);
            const TileType under = z.tileAt(n.x, n.y);
            expect(isTileWalkable(under) || under == TileType::Counter, n.id + QStringLiteral(" stands on ") + tileDisplayName(under), n.x, n.y);
        }
        for (const Monster& m : z.monsters) {
            // One old wraith starts inside a wall and walks out of it.
            expect(seen.contains(QPoint(m.x, m.y)) || canTouch(seen, QPoint(m.x, m.y)), m.id, m.x, m.y);
        }
        for (const ChestData& c : z.chests) expect(canTouch(seen, QPoint(c.x, c.y)), c.id, c.x, c.y);
        for (int y = 0; y < z.height; ++y) {
            for (int x = 0; x < z.width; ++x) {
                const TileType t = z.tileAt(x, y);
                if (t != TileType::DoorOpen && t != TileType::DoorClosed) continue;
                if (sealedDoors.contains(QStringLiteral("%1 %2,%3").arg(z.id).arg(x).arg(y))) continue;
                const auto open = [&](int dx, int dy) { return seen.contains(QPoint(x + dx, y + dy)); };
                expect((open(0, -1) && open(0, 1)) || (open(-1, 0) && open(1, 0)),
                       QStringLiteral("door leads nowhere"), x, y);
            }
        }
    }
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QStringLiteral("; "))));
}

void TestWorldData::signsStandOnSignposts() {
    for (const MapZone& z : WorldData::createWorldMaps()) {
        for (const SignData& s : z.signs) QVERIFY2(z.tileAt(s.x, s.y) == TileType::Signpost, qPrintable(s.id));
    }
}

void TestWorldData::deferredZonesMatchFullZones() {
    const auto maps = WorldData::createWorldMaps();
    for (const MapZone& full : maps) {
        MapZone z = WorldData::loadZone(full.id, QString(), true);
        QVERIFY(!z.isChunkLoaded(1, 1));
        // A change made before the chunk is loaded must survive the load.
        z.setTile(20, 20, TileType::Altar);
        QVERIFY(z.isChunkLoaded(1, 1));
        z.setTile(20, 20, full.tileAt(20, 20));
        z.setGround(20, 20, full.groundAt(20, 20));
        z.ensureAllChunksLoaded();
        QVERIFY2(z.tiles == full.tiles, qPrintable(full.id));
        QVERIFY2(z.groundTiles == full.groundTiles, qPrintable(full.id));
    }
}

void TestWorldData::validationReportsDuplicateIds() {
    QFile file(QStringLiteral(":/data/maps/harborwatch.json"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QJsonObject map = QJsonDocument::fromJson(file.readAll()).object();
    QJsonArray signs = map[QStringLiteral("signs")].toArray();
    QVERIFY(signs.size() >= 2);
    signs[1] = signs[0];
    map[QStringLiteral("signs")] = signs;
    DataOverride data;
    QVERIFY(data.write(QStringLiteral("maps/harborwatch.json"), QJsonDocument(map).toJson()));
    QVERIFY(WorldData::validateAllData().join(QLatin1Char('\n')).contains(QStringLiteral("reuses an id in signs: hw_sign_east")));
}

void TestWorldData::portalsLeadBackToWhereTheyCameFrom() {
    const auto maps = WorldData::createWorldMaps();
    for (const MapZone& z : maps) {
        for (const Portal& p : z.portals) {
            int nearest = INT_MAX;
            for (const Portal& back : maps.value(p.targetZoneId).portals) {
                if (back.targetZoneId != z.id) continue;
                nearest = qMin(nearest, qAbs(back.x - p.targetX) + qAbs(back.y - p.targetY));
            }
            QVERIFY2(nearest <= 3, qPrintable(QStringLiteral("%1 lands %2 tiles from the way back").arg(p.id).arg(nearest)));
        }
    }
}

QTEST_MAIN(TestWorldData)
#include "tst_worlddata.moc"
