#include <QtTest>
#include "MapViewportWidget.h"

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

private:
    static constexpr int TILE = 48;
    static constexpr int FRAME = 9;

    void setTile(int dx, int dy, TileType t);
    QImage render();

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

QTEST_MAIN(TestMapViewport)
#include "tst_mapviewport.moc"
