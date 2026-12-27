#include <QtTest>
#include <algorithm>
#include "TileAtlas.h"
#include "TileComposer.h"
#include "WorldData.h"

class TestTileAtlas : public QObject {
    Q_OBJECT
private slots:
    void everyPlacementHasATile();
    void everyTileTypeComposes();
    void sideVariantsHaveTheirOwnTiles();
    void wallsShowTopAndFace();
    void wallsJoinNeighbours();
    void unknownNeighboursDoNotLeak();
    void stackedSegmentsAlign();
    void objectsAndActorsValid();
    void commandAndItemIconsValid();
};

void TestTileAtlas::everyPlacementHasATile() {
    // 走訪所有地圖的每一格，組合器引用的編號都必須存在於圖塊檔。
    TileAtlas atlas;
    const QMap<QString, MapZone> zones = WorldData::createWorldMaps();
    QVERIFY(!zones.isEmpty());
    for (const MapZone& z : zones) {
        for (int y = 0; y < z.height; ++y) {
            for (int x = 0; x < z.width; ++x) {
                const QVector<TilePlacement> tiles = TileComposer::compose(z, x, y);
                for (int i = 0; i < tiles.size(); ++i) {
                    QVERIFY2(atlas.tile(tiles[i].id), qPrintable(QStringLiteral("%1 (%2,%3) 缺少編號 %4").arg(z.id).arg(x).arg(y).arg(tiles[i].id)));
                    if (i > 0) QVERIFY(tiles[i - 1].layer <= tiles[i].layer);
                }
            }
        }
    }
}

void TestTileAtlas::everyTileTypeComposes() {
    TileAtlas atlas;
    MapZone z;
    z.width = z.height = 3;
    z.tiles.fill(TileType::Grass, 9);
    z.groundTiles.fill(TileType::Grass, 9);
    for (int i = 0; i < static_cast<int>(TileType::Count); ++i) {
        z.setTile(1, 1, static_cast<TileType>(i));
        const QVector<TilePlacement> tiles = TileComposer::compose(z, 1, 1);
        QVERIFY(!tiles.isEmpty());
        for (const TilePlacement& t : tiles) QVERIFY2(atlas.tile(t.id), qPrintable(tileDisplayName(static_cast<TileType>(i))));
        z.setTile(1, 1, TileType::Grass);
    }
}

void TestTileAtlas::sideVariantsHaveTheirOwnTiles() {
    // Doors and torches on north-south walls use a second number per tile type.
    TileAtlas atlas;
    for (TileType t : { TileType::DoorClosed, TileType::DoorOpen, TileType::PortcullisClosed,
                        TileType::PortcullisOpen, TileType::TorchWall }) {
        MapZone z;
        z.width = z.height = 3;
        z.tiles.fill(TileType::StoneFloor, 9);
        z.groundTiles.fill(TileType::StoneFloor, 9);
        z.setTile(1, 0, TileType::StoneWall);
        z.setTile(1, 1, t);
        z.setTile(1, 2, TileType::StoneWall);
        const int side = TileIds::SideVariant + static_cast<int>(t);
        const auto parts = TileComposer::compose(z, 1, 1);
        QVERIFY2(std::any_of(parts.begin(), parts.end(), [&](const TilePlacement& p) { return p.id == side; }),
                 qPrintable(tileDisplayName(t)));
        QVERIFY(atlas.tile(side));
    }
}

void TestTileAtlas::wallsShowTopAndFace() {
    // 東西向的牆必須高出地塊：頂面越過北側格線，立面落在格內。
    TileAtlas atlas;
    const TileAtlas::Tile* wall = atlas.tile(TileIds::StoneWall + TileIds::E + TileIds::W);
    QVERIFY(wall);
    QCOMPARE(wall->pixelsPerUnit, 2);
    const TileAtlas::Tile* upper = atlas.tile(TileIds::StoneWall + TileIds::E + TileIds::W + TileIds::LevelStep);
    QVERIFY(upper);
    QVERIFY(wall->origin.y() < 0);
    const QImage img = atlas.tileImage(TileIds::StoneWall + TileIds::E + TileIds::W).convertToFormat(QImage::Format_ARGB32);
    const int mid = img.width() / 2;
    QVERIFY(img.pixelColor(mid, 6 * wall->pixelsPerUnit).lightness() > img.pixelColor(mid, img.height() - 14 * wall->pixelsPerUnit).lightness());
}

void TestTileAtlas::wallsJoinNeighbours() {
    MapZone z;
    z.width = 5; z.height = 5;
    z.tiles.fill(TileType::Grass, 25);
    z.groundTiles.fill(TileType::Grass, 25);
    for (int x = 1; x <= 3; ++x) z.setTile(x, 2, TileType::StoneWall);
    z.setTile(2, 2, TileType::DoorClosed);
    auto standing = [&](int x, int y) {
        for (const TilePlacement& t : TileComposer::compose(z, x, y)) if (t.layer == TileLayer::Standing) return t.id;
        return -1;
    };
    QCOMPARE(standing(1, 2), int(TileIds::StoneWall + TileIds::E));
    QCOMPARE(standing(3, 2), int(TileIds::StoneWall + TileIds::W));
    QCOMPARE(standing(2, 2), static_cast<int>(TileType::DoorClosed));
}

void TestTileAtlas::unknownNeighboursDoNotLeak() {
    // 未探索鄰格無論是什麼地塊，已知格子的圖塊清單都必須相同。
    auto describe = [](const QVector<TilePlacement>& tiles) {
        QStringList out;
        for (const TilePlacement& t : tiles) {
            out << QStringLiteral("%1@%2,%3 %4,%5").arg(t.id).arg(t.clip.x()).arg(t.clip.y()).arg(t.source.x()).arg(t.source.y());
        }
        return out.join(QLatin1Char('|'));
    };
    const TileType surroundings[] = { TileType::Cobble, TileType::StoneWall, TileType::LowStoneWall };
    for (TileType around : surroundings) {
        for (int c = 0; c < static_cast<int>(TileType::Count); ++c) {
            for (int hidden = 0; hidden < 9; ++hidden) {
                if (hidden == 4) continue;
                const int hx = 1 + hidden % 3, hy = 1 + hidden / 3;
                auto known = [&](int x, int y) { return x != hx || y != hy; };
                QString first;
                for (int n = 0; n < static_cast<int>(TileType::Count); ++n) {
                    MapZone z;
                    z.width = 5; z.height = 5;
                    z.tiles.fill(around, 25);
                    z.groundTiles.fill(TileType::Cobble, 25);
                    z.setTile(2, 2, static_cast<TileType>(c));
                    z.setTile(hx, hy, static_cast<TileType>(n));
                    const QString now = describe(TileComposer::compose(z, 2, 2, known));
                    if (n == 0) first = now;
                    QVERIFY2(now == first, qPrintable(QStringLiteral("%1 reveals unexplored %2")
                        .arg(tileDisplayName(static_cast<TileType>(c)), tileDisplayName(static_cast<TileType>(n)))));
                }
            }
        }
    }
}

void TestTileAtlas::stackedSegmentsAlign() {
    // 上層的底邊必須正好接在下層的頂面上，且疊起後高過人物。
    TileAtlas atlas;
    MapZone z;
    z.width = z.height = 3;
    z.tiles.fill(TileType::Grass, 9);
    z.groundTiles.fill(TileType::Grass, 9);
    const double person = atlas.tile(TileIds::actorId(QStringLiteral("rowan"), Direction::South))->logicalSize().height();
    for (TileType t : {TileType::StoneWall, TileType::MarbleWall, TileType::EasternWall, TileType::DoorClosed,
                       TileType::Tree, TileType::BanyanTree, TileType::CoastalPalm,
                       TileType::MoonWillow, TileType::CypressTree, TileType::BambooClump,
                       TileType::SevenStarPillarOff, TileType::RoofRed, TileType::RoofDark}) {
        z.setTile(1, 1, t);
        QVector<TilePlacement> parts;
        for (const TilePlacement& p : TileComposer::compose(z, 1, 1)) if (p.layer == TileLayer::Standing) parts.append(p);
        const char* name = qPrintable(tileDisplayName(t));
        QVERIFY2(parts.size() >= 2, name);
        double top = 0, bottom = 0;
        for (int i = 0; i < parts.size(); ++i) {
            const TileAtlas::Tile* img = atlas.tile(parts[i].id);
            QVERIFY2(img, name);
            const double y0 = parts[i].offset().y() + img->origin.y(), y1 = y0 + img->logicalSize().height();
            if (i > 0) {
                QVERIFY2(parts[i].lift > parts[i - 1].lift, name);
                QVERIFY2(y1 >= top, name);      // 沒有縫隙
                QVERIFY2(y1 <= bottom, name);   // 上層不會垂到下層之下
            }
            top = y0; bottom = y1;
        }
        QVERIFY2(-top > person - 36, name);
        z.setTile(1, 1, TileType::Grass);
    }
}

void TestTileAtlas::objectsAndActorsValid() {
    TileAtlas atlas;
    for (const QString& n : TileIds::objectNames()) QVERIFY2(atlas.tile(TileIds::objectId(n)), qPrintable(n));
    QCOMPARE(TileIds::objectId(QStringLiteral("no_such_object")), -1);
    for (const QString& n : TileIds::actorNames()) {
        QVector<QImage> views;
        for (int d = 0; d < 4; ++d) {
            const QImage img = atlas.tileImage(TileIds::actorId(n, static_cast<Direction>(d)));
            QVERIFY2(!img.isNull(), qPrintable(n));
            QVERIFY2(!views.contains(img), qPrintable(n + QStringLiteral(" 有兩個方向相同")));
            views.append(img);
        }
        const int id = TileIds::actorId(n, Direction::East);
        QVERIFY2(atlas.tileImage(id, 1) != atlas.tileImage(id, 3), qPrintable(n));
    }
    for (const QString& id : atlas.knownPortraits()) {
        QCOMPARE(atlas.portraitPixmap(id).size(), QSize(TileAtlas::PORTRAIT_SIZE, TileAtlas::PORTRAIT_SIZE));
    }
}

void TestTileAtlas::commandAndItemIconsValid() {
    TileAtlas atlas;
    QCOMPARE(atlas.knownCommandIcons().size(), 10);
    for (const QString& id : atlas.knownCommandIcons()) {
        QPixmap pm = atlas.commandIcon(id);
        QVERIFY(!pm.isNull());
        QCOMPARE(pm.size(), QSize(TileAtlas::COMMAND_ICON_SIZE, TileAtlas::COMMAND_ICON_SIZE));
    }
    const QStringList itemIcons = {
        QStringLiteral("potion_red"), QStringLiteral("potion_blue"),
        QStringLiteral("elixir"), QStringLiteral("ale"),
        QStringLiteral("sword"), QStringLiteral("shield"),
        QStringLiteral("helm"), QStringLiteral("armor"),
        QStringLiteral("ring"), QStringLiteral("key"),
        QStringLiteral("torch"),
        QStringLiteral("roast_chicken"), QStringLiteral("ginseng_pill"), QStringLiteral("hairpin"),
        QStringLiteral("invitation"), QStringLiteral("broadsword"), QStringLiteral("dagger"),
        QStringLiteral("silver_sword"), QStringLiteral("fur_hat"), QStringLiteral("brass_helm"),
        QStringLiteral("buckler"), QStringLiteral("leather_armor"), QStringLiteral("silk_robe"),
        QStringLiteral("ancient_coin"),
        QStringLiteral("staff_moon"), QStringLiteral("staff_verdant"), QStringLiteral("staff_astral"),
        QStringLiteral("rapier_vance"), QStringLiteral("buckler_vance"),
        QStringLiteral("robe_moon"), QStringLiteral("armor_crimson"), QStringLiteral("robe_druid"),
        QStringLiteral("ring_moon"), QStringLiteral("ring_amber")
    };
    for (const QString& id : itemIcons) {
        QPixmap pm = atlas.itemIcon(id);
        QVERIFY(!pm.isNull());
        QCOMPARE(pm.size(), QSize(TileAtlas::ITEM_ICON_SIZE, TileAtlas::ITEM_ICON_SIZE));
    }
}

QTEST_MAIN(TestTileAtlas)
#include "tst_tileatlas.moc"
