#include <QtTest>
#include "MapViewportWidget.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

// Renders the viewport at exactly 48 px per tile, with the player in the middle.
class TestMapViewport : public QObject {
    Q_OBJECT
public:
    static void initMain() { qputenv("QT_QPA_PLATFORM", "offscreen"); }

private slots:
    void init();
    void cleanup();
    void unexploredTilesRevealNothing();
    void clusteredLightsDoNotAddUp();
    void transparentObjectShowsUnderlyingGround();
    void stackedObjectsRenderOnTopOfTable();
    void wallsCastShadowsOnCarpets();
    void playerSpriteFollowsFacing();
    void depthFollowsGroundContact();
    void followerStaysVisibleRoundCorner();
    void tallMechanismsAreClickableAboveTheirTile();
    void bedriddenNpcKeepsQuestMarker();
    void enlargingWindowExpandsVisibleMap();
    void lookingIntoTheDarkRevealsNothing();

private:
    static constexpr int TILE = 48;
    static constexpr int FRAME = 9;

    void setTile(int dx, int dy, TileType t);
    QImage render();
    // 在 (dx, dy) 那一格左上角起算的 (x, y) 處送出滑鼠事件
    void sendMouse(QEvent::Type type, int dx, int dy, int x, int y);

    GameEngine* m_engine = nullptr;
    TileAtlas* m_atlas = nullptr;
    MapViewportWidget* m_view = nullptr;
};

void TestMapViewport::init() {
    m_engine = new GameEngine();
    m_engine->newGame();
    m_atlas = new TileAtlas();
    m_view = new MapViewportWidget(m_engine, m_atlas);
    m_view->resize(15 * TILE + 2 * FRAME, 13 * TILE + 2 * FRAME);

    // An empty, dark, unexplored room.
    MapZone& zone = m_engine->currentZoneMutable();
    zone.isDungeon = true;
    zone.npcs.clear();
    zone.monsters.clear();
    zone.items.clear();
    for (int y = 0; y < zone.height; ++y) {
        for (int x = 0; x < zone.width; ++x) zone.setTile(x, y, TileType::Cobble);
    }
    zone.explored.fill(false);
}

void TestMapViewport::cleanup() {
    delete m_view;
    delete m_atlas;
    delete m_engine;
}

void TestMapViewport::setTile(int dx, int dy, TileType t) {
    m_engine->currentZoneMutable().setTile(m_engine->playerX() + dx, m_engine->playerY() + dy, t);
}

QImage TestMapViewport::render() {
    m_engine->computeVisibility();
    return m_view->grab().toImage().convertToFormat(QImage::Format_RGB32);
}

void TestMapViewport::sendMouse(QEvent::Type type, int dx, int dy, int x, int y) {
    const QPointF pos(FRAME + (7 + dx) * TILE + x, FRAME + (6 + dy) * TILE + y);
    const Qt::MouseButton button = type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
    QMouseEvent event(type, pos, m_view->mapToGlobal(pos), button, button, Qt::NoModifier);
    QCoreApplication::sendEvent(m_view, &event);
}

void TestMapViewport::unexploredTilesRevealNothing() {
    // Walls all around the player, with one tile directly behind the eastern wall.
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx || dy) setTile(dx, dy, TileType::StoneWall);
        }
    }
    const int bx = m_engine->playerX() + 2;
    const int by = m_engine->playerY();
    const QImage plain = render();
    QVERIFY(m_engine->isTileVisible(bx - 1, by));
    QVERIFY(!m_engine->isTileVisible(bx, by));
    QVERIFY(!m_engine->currentZone().isExplored(bx, by));

    setTile(2, 0, TileType::ChestClosed);
    QCOMPARE(render(), plain);
}

void TestMapViewport::clusteredLightsDoNotAddUp() {
    const QPoint centre(FRAME + 7 * TILE + TILE / 2, FRAME + 6 * TILE + TILE / 2);
    const QColor dark = render().pixelColor(centre);
    setTile(1, 0, TileType::Altar);
    const QColor one = render().pixelColor(centre);
    QVERIFY(one.red() > dark.red());

    setTile(-1, 0, TileType::Altar);
    setTile(0, 1, TileType::Altar);
    setTile(0, -1, TileType::Altar);
    const QColor four = render().pixelColor(centre);
    QVERIFY2(qAbs(four.red() - one.red()) <= 4,
             qPrintable(QStringLiteral("one altar: %1, four altars: %2").arg(one.red()).arg(four.red())));
}

void TestMapViewport::transparentObjectShowsUnderlyingGround() {
    MapZone& zone = m_engine->currentZoneMutable();
    zone.isDungeon = false;
    zone.objects.clear();
    const int tx = m_engine->playerX() + 1;
    const int ty = m_engine->playerY();
    zone.setGround(tx, ty, TileType::Cobble);
    zone.setTile(tx, ty, TileType::Campfire);
    const QPoint corner(FRAME + 8 * TILE + 2, FRAME + 6 * TILE + 2);
    const QColor onCobble = render().pixelColor(corner);

    zone.setGround(tx, ty, TileType::Grass);
    const QColor onGrass = render().pixelColor(corner);
    QVERIFY2(onCobble != onGrass, "Campfire corner should reveal the underlying ground tile");
    QVERIFY2(onGrass.green() > onGrass.red(), "Grass corner behind campfire should look green");
}

void TestMapViewport::stackedObjectsRenderOnTopOfTable() {
    MapZone& zone = m_engine->currentZoneMutable();
    zone.isDungeon = false;
    zone.objects.clear();
    const int tx = m_engine->playerX() + 1;
    const int ty = m_engine->playerY();
    zone.setGround(tx, ty, TileType::WoodFloor);
    zone.setTile(tx, ty, TileType::Table);
    const QRect tileBox(FRAME + 8 * TILE, FRAME + 6 * TILE, TILE, TILE);
    const QImage bare = render().copy(tileBox);

    zone.objects.append({ QStringLiteral("t_candle"), QStringLiteral("candelabra"),
                          tx, ty, 2, -6, false, true, QColor(255, 198, 96), QString() });
    const QImage stacked = render().copy(tileBox);
    QVERIFY2(stacked != bare, "Stacked candelabra should visibly render on top of the table");
}

void TestMapViewport::wallsCastShadowsOnCarpets() {
    m_engine->currentZoneMutable().objects.clear();
    setTile(1, 0, TileType::CarpetRed);
    // Inside the carpet itself, past its transparent border.
    const QPoint nearWall(FRAME + 8 * TILE + TILE / 2, FRAME + 6 * TILE + 4);
    const int open = render().pixelColor(nearWall).red();
    for (int dx = 0; dx <= 2; ++dx) setTile(dx, -1, TileType::StoneWall);
    const int shaded = render().pixelColor(nearWall).red();
    QVERIFY2(shaded < open - 10, qPrintable(QStringLiteral("open: %1, below a wall: %2").arg(open).arg(shaded)));
}

void TestMapViewport::playerSpriteFollowsFacing() {
    // 被牆擋住時仍會轉身，因此位置不變、只有朝向改變。
    for (int i = -1; i <= 1; ++i) {
        for (int j = -1; j <= 1; ++j) if (i || j) setTile(i, j, TileType::LowStoneWall);
    }
    const QPoint at(m_engine->playerX(), m_engine->playerY());
    QVector<QImage> views;
    for (Direction d : {Direction::North, Direction::South, Direction::East, Direction::West}) {
        m_engine->movePlayer(d);
        QCOMPARE(QPoint(m_engine->playerX(), m_engine->playerY()), at);
        const QImage img = render();
        QVERIFY(!views.contains(img));
        views.append(img);
    }
}

void TestMapViewport::depthFollowsGroundContact() {
    m_engine->currentZoneMutable().objects.clear();
    const QRect feet(FRAME + 7 * TILE + 16, FRAME + 6 * TILE + 26, 16, 8);
    // Probe the opaque centre of Rowan's head, above the foreground wall.
    const QRect face(FRAME + 7 * TILE + 15, FRAME + 6 * TILE + 7, 4, 4);
    const QImage open = render();

    // 牆在北側：人物站在牆前，全身不受影響。
    for (int dx = -1; dx <= 1; ++dx) setTile(dx, -1, TileType::StoneWall);
    QCOMPARE(render().copy(face), open.copy(face));
    for (int dx = -1; dx <= 1; ++dx) setTile(dx, -1, TileType::Cobble);

    // 牆在南側：上層擋住腿部但會淡化，頭部仍完整可見。
    for (int dx = -1; dx <= 1; ++dx) setTile(dx, 1, TileType::StoneWall);
    const QImage behind = render();
    QCOMPARE(behind.copy(face), open.copy(face));
    QVERIFY(behind.copy(feet) != open.copy(feet));
}

void TestMapViewport::followerStaysVisibleRoundCorner() {
    // 四人走過一格寬的 L 形走廊：最後一人轉角前不在隊長視線內，仍要畫出來。
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("party.json"));
    auto turnCorner = [&](int members) {
        m_engine->newGame();
        if (!m_engine->saveToFile(path)) return QImage();
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return QImage();
        QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        f.close();
        QJsonArray party = root[QStringLiteral("party")].toArray();
        while (party.size() < members) party.append(party.first());
        root[QStringLiteral("party")] = party;
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return QImage();
        f.write(QJsonDocument(root).toJson());
        f.close();
        if (!m_engine->loadFromFile(path)) return QImage();

        MapZone& zone = m_engine->currentZoneMutable();
        zone.npcs.clear();
        zone.monsters.clear();
        zone.items.clear();
        zone.objects.clear();
        for (int y = 0; y < zone.height; ++y)
            for (int x = 0; x < zone.width; ++x) zone.setTile(x, y, TileType::StoneWall);
        for (int dx = 0; dx <= 2; ++dx) setTile(dx, 0, TileType::Cobble);
        setTile(2, 1, TileType::Cobble);
        m_engine->movePlayer(Direction::East);
        m_engine->movePlayer(Direction::East);
        m_engine->movePlayer(Direction::South);
        return render();
    };
    const QImage three = turnCorner(3);
    const QImage four = turnCorner(4);
    QCOMPARE(m_engine->party().size(), 4);
    const QPoint last = m_engine->partyTrail().at(3);
    QCOMPARE(last, QPoint(m_engine->playerX() - 2, m_engine->playerY() - 1));
    QVERIFY(!m_engine->isTileVisible(last.x(), last.y()));
    const QRect head(FRAME + 5 * TILE + 18, FRAME + 5 * TILE, 12, 14);
    QVERIFY(three.copy(head) != four.copy(head));
}

void TestMapViewport::tallMechanismsAreClickableAboveTheirTile() {
    m_engine->currentZoneMutable().objects.clear();
    QString hovered;
    connect(m_view, &MapViewportWidget::tileHovered, this, [&](const QString& s) { hovered = s; });
    auto hover = [&](int dx, int dy, int x, int y) {
        QEvent leave(QEvent::Leave);
        QCoreApplication::sendEvent(m_view, &leave);
        sendMouse(QEvent::MouseMove, dx, dy, x, y);
        return hovered;
    };
    const QString pillar = tileDisplayName(TileType::SevenStarPillarOff);
    const QString floor = tileDisplayName(TileType::Cobble);

    // 柱頂畫在北邊那一格，仍屬於柱子；柱子旁的空地不受影響
    setTile(0, -1, TileType::SevenStarPillarOff);
    m_engine->computeVisibility();
    QCOMPARE(hover(0, -1, 24, 24), pillar);
    QCOMPARE(hover(0, -2, 10, 36), pillar);
    QCOMPARE(hover(0, -2, 44, 36), floor);
    QCOMPARE(hover(0, -2, 10, 4), floor);

    // 站在柱子後方的人優先
    NPC npc;
    npc.id = QStringLiteral("t_npc");
    npc.name = QStringLiteral("測試者");
    npc.x = m_engine->playerX();
    npc.y = m_engine->playerY() - 2;
    npc.visible = true;
    m_engine->currentZoneMutable().npcs.append(npc);
    QVERIFY(hover(0, -2, 10, 36).contains(npc.name));
    m_engine->currentZoneMutable().npcs.clear();

    // 點門的上半部可以開門
    setTile(0, -1, TileType::DoorClosed);
    m_engine->computeVisibility();
    sendMouse(QEvent::MouseButtonPress, 0, -2, 20, 42);
    QCOMPARE(m_engine->currentZone().tileAt(m_engine->playerX(), m_engine->playerY() - 1), TileType::DoorOpen);
}

void TestMapViewport::bedriddenNpcKeepsQuestMarker() {
    NPC marta;
    marta.id = QStringLiteral("marta");
    marta.spriteId = QStringLiteral("marta_in_bed");
    marta.x = m_engine->playerX() + 2;
    marta.y = m_engine->playerY();
    MapZone& zone = m_engine->currentZoneMutable();
    zone.npcs.append(marta);
    const QImage plain = render();
    zone.npcs.last().specialTrigger = QStringLiteral("marta_quest");
    const QRect bed(FRAME + 9 * TILE, FRAME + 6 * TILE, TILE, TILE);
    QVERIFY(render().copy(bed) != plain.copy(bed));
}

void TestMapViewport::enlargingWindowExpandsVisibleMap() {
    QCOMPARE(m_view->visibleTileSpan(), QSize(15, 13));
    m_view->resize(1200, 900);
    const QSize enlarged = m_view->visibleTileSpan();
    QVERIFY2(enlarged.width() > 15 && enlarged.height() > 13,
             qPrintable(QStringLiteral("Expected >15x13, got %1x%2").arg(enlarged.width()).arg(enlarged.height())));
    QVERIFY(m_view->minimumSize().width() > 0 && m_view->minimumSize().height() > 0);
}

void TestMapViewport::lookingIntoTheDarkRevealsNothing() {
    m_view->resize(25 * TILE + 2 * FRAME, 21 * TILE + 2 * FRAME);
    QCOMPARE(m_view->visibleTileSpan(), QSize(25, 21));
    auto addMonster = [this](const QString& name, int dx) {
        Monster m;
        m.id = m.name = name;
        m.spriteId = QStringLiteral("wild_boar");
        m.x = m_engine->playerX() + dx;
        m.y = m_engine->playerY();
        m.hp = m.maxHp = 10;
        m_engine->currentZoneMutable().monsters.append(m);
    };
    addMonster(QStringLiteral("t_near"), 1);
    addMonster(QStringLiteral("t_far"), 12);
    m_engine->computeVisibility();
    QVERIFY(!m_engine->isTileVisible(m_engine->playerX() + 12, m_engine->playerY()));

    QString log;
    connect(m_engine, &GameEngine::logMessage, m_view, [&log](const QString& text) { log = text; });
    auto look = [&](int dx) {
        const QPointF pos(FRAME + (12 + dx) * TILE + 24, FRAME + 10 * TILE + 24);
        QMouseEvent event(QEvent::MouseButtonPress, pos, m_view->mapToGlobal(pos), Qt::RightButton, Qt::RightButton, Qt::NoModifier);
        log.clear();
        QCoreApplication::sendEvent(m_view, &event);
        return log;
    };
    // The near one also shows that clicks land on the right tile in a larger window.
    QVERIFY2(look(1).contains(QStringLiteral("t_near")), qPrintable(log));
    QVERIFY2(!look(12).contains(QStringLiteral("t_far")), qPrintable(log));
    QVERIFY2(!log.isEmpty() && !log.contains(tileDisplayName(TileType::Cobble)), qPrintable(log));
}

QTEST_MAIN(TestMapViewport)
#include "tst_mapviewport.moc"
