#include "MapViewportWidget.h"
#include <QDateTime>
#include <QImage>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QRadialGradient>
#include <algorithm>

namespace {

bool isWaterTile(TileType t) {
    return t == TileType::ShallowWater || t == TileType::DeepWater;
}

bool isLandTile(TileType t) {
    return t == TileType::Grass || t == TileType::TallGrass || t == TileType::Path ||
           t == TileType::Cobble || t == TileType::Sand || t == TileType::Bush ||
           t == TileType::Tree || t == TileType::PineTree || t == TileType::Signpost;
}

bool isGrassLike(TileType t) {
    return t == TileType::Grass || t == TileType::TallGrass;
}

bool isStructureTile(TileType t) {
    return t == TileType::StoneWall || t == TileType::WoodWall || t == TileType::DungeonWall ||
           t == TileType::LowStoneWall ||
           t == TileType::RoofRed || t == TileType::RoofBlue || t == TileType::Mountain;
}

bool isWallTile(TileType t) {
    return t == TileType::StoneWall || t == TileType::WoodWall || t == TileType::DungeonWall ||
           t == TileType::LowStoneWall;
}

bool isFlatOverlay(TileType t) {
    return t == TileType::Bridge || t == TileType::Pier || t == TileType::CarpetRed ||
           t == TileType::CarpetBlue || t == TileType::Altar || t == TileType::StairsDown ||
           t == TileType::StairsUp || t == TileType::MistBarrier || t == TileType::Portal;
}

bool isRoomFloor(TileType t) {
    return t == TileType::WoodFloor || t == TileType::StoneFloor || t == TileType::DarkFloor ||
           t == TileType::CarpetRed || t == TileType::CarpetBlue;
}

bool isRoofTile(TileType t) {
    return t == TileType::RoofRed || t == TileType::RoofBlue;
}

TileType tileOr(const MapZone& zone, int tx, int ty, TileType fallback) {
    return zone.inBounds(tx, ty) ? zone.tileAt(tx, ty) : fallback;
}

bool fountainBasin(const MapZone& zone, int tx, int ty) {
    if (zone.tileAt(tx, ty) != TileType::StoneFloor) return false;
    const int dx[4] = {0, 0, -1, 1};
    const int dy[4] = {-1, 1, 0, 0};
    for (int i = 0; i < 4; ++i) {
        if (zone.inBounds(tx + dx[i], ty + dy[i]) &&
            zone.tileAt(tx + dx[i], ty + dy[i]) == TileType::LowStoneWall) {
            return true;
        }
    }
    return false;
}

struct WallStyle {
    QColor top;
    QColor topHi;
    QColor topLo;
    QColor face;
    QColor faceHi;
    QColor mortar;
    bool wood = false;
};

WallStyle wallStyle(TileType t) {
    if (t == TileType::WoodWall) {
        return {QColor(148, 100, 52), QColor(196, 148, 84), QColor(88, 52, 24),
                QColor(186, 164, 128), QColor(214, 194, 156), QColor(56, 32, 16), true};
    }
    if (t == TileType::DungeonWall) {
        return {QColor(92, 86, 104), QColor(124, 116, 138), QColor(52, 48, 62),
                QColor(46, 42, 56), QColor(68, 62, 80), QColor(18, 16, 22), false};
    }
    return {QColor(196, 188, 168), QColor(232, 224, 204), QColor(128, 118, 100),
            QColor(68, 58, 50), QColor(104, 90, 76), QColor(32, 26, 22), false};
}

void paintWallCap(QPainter& p, const QRect& cap, const WallStyle& st, bool coping) {
    if (cap.height() <= 0 || cap.width() <= 0) return;
    p.fillRect(cap, st.top);
    p.fillRect(cap.left(), cap.top(), cap.width(), qMax(2, cap.height() / 7), st.topHi);
    p.fillRect(cap.left(), cap.bottom() - 1, cap.width(), 2, st.topLo);
    p.fillRect(cap.left(), cap.top(), 1, cap.height(), st.topHi);
    p.fillRect(cap.right(), cap.top(), 1, cap.height(), st.topLo);
    if (coping) {
        // Raised stone coping: a bright lip, not a floor grid.
        p.fillRect(cap.left() + 1, cap.top() + 2, qMax(1, cap.width() - 2), 2, st.topHi);
        if (cap.height() > 8) {
            p.fillRect(cap.left() + 2, cap.center().y(), qMax(1, cap.width() - 4), 1, st.topLo);
        }
    } else if (st.wood) {
        // Beam seen from above: one center ridge, not floorboards.
        const int mid = cap.center().x();
        p.fillRect(mid, cap.top() + 2, 2, qMax(1, cap.height() - 4), st.topHi);
        p.fillRect(cap.left() + 2, cap.top() + 2, 1, qMax(1, cap.height() - 4), st.topLo);
    } else {
        const int joint = qMax(8, cap.width() / 2);
        for (int x = cap.left() + joint; x < cap.right() - 2; x += joint) {
            p.fillRect(x, cap.top() + 3, 1, qMax(1, cap.height() - 6), st.topLo);
        }
    }
}

void paintWallSide(QPainter& p, const QRect& side, const WallStyle& st, bool west) {
    if (side.height() <= 0 || side.width() <= 0) return;
    p.fillRect(side, west ? st.face.darker(115) : st.mortar.darker(125));
    p.fillRect(side.left(), side.top(), side.width(), 2, st.topLo);
    const int course = qMax(5, side.height() / 5);
    for (int y = side.top() + course; y < side.bottom() - 1; y += course) {
        p.fillRect(side.left(), y, side.width(), 1, west ? st.mortar : st.face);
    }
    if (west) p.fillRect(side.left(), side.top(), 1, side.height(), QColor(16, 12, 8));
    else p.fillRect(side.right(), side.top(), 1, side.height(), QColor(16, 12, 8));
}

void paintWallFace(QPainter& p, const QRect& face, const WallStyle& st, bool window) {
    if (face.height() <= 0) return;
    p.fillRect(face, st.face);
    // Lower courses fall into shade so the south face reads as a vertical wall.
    const int shadeTop = face.top() + face.height() * 2 / 3;
    if (shadeTop < face.bottom()) {
        p.fillRect(face.left(), shadeTop, face.width(), face.bottom() - shadeTop,
                   QColor(st.face.red() * 3 / 4, st.face.green() * 3 / 4, st.face.blue() * 3 / 4));
    }
    const int course = qMax(4, face.height() / 4);
    for (int y = face.top() + course; y < face.bottom() - 1; y += course) {
        p.fillRect(face.left(), y, face.width(), 1, st.mortar);
    }
    if (st.wood) {
        const int post = qMax(2, face.width() / 12);
        const int xs[4] = {face.left(), face.left() + face.width() / 3,
                           face.left() + (face.width() * 2) / 3, face.right() - post + 1};
        for (int x : xs) p.fillRect(x, face.top(), post, face.height(), st.mortar);
        p.fillRect(face.left(), face.top(), face.width(), 1, st.faceHi);
        if (window && face.height() >= 12 && face.width() >= 16) {
            const int ww = qMax(6, face.width() / 4);
            const int wh = qMax(6, face.height() / 3);
            const QRect win(face.center().x() - ww / 2, face.top() + face.height() / 4, ww, wh);
            p.fillRect(win, QColor(236, 204, 96));
            p.fillRect(win.adjusted(1, 1, -1, -1), QColor(255, 232, 140));
            p.setPen(st.mortar);
            p.drawRect(win.adjusted(0, 0, -1, -1));
            p.drawLine(win.center().x(), win.top(), win.center().x(), win.bottom() - 1);
        }
    } else {
        const int brick = qMax(8, face.width() / 3);
        for (int row = 0, y = face.top(); y < face.bottom(); ++row, y += course) {
            const int off = (row & 1) ? brick / 2 : 0;
            for (int x = face.left() + off; x < face.right(); x += brick) {
                p.fillRect(x, y, 1, qMin(course, face.bottom() - y), st.mortar);
                if (x + 2 < face.right()) {
                    p.fillRect(x + 2, y + 1, qMin(3, face.right() - x - 2), 1, st.faceHi);
                }
            }
        }
    }
    p.fillRect(face.left(), face.bottom() - 1, face.width(), 2, QColor(16, 12, 8));
}

void drawObliqueWallBlock(QPainter& p, const MapZone& zone, int tx, int ty, const QRect& r, TileType t) {
    const int S = r.width();
    const bool low = t == TileType::LowStoneWall;
    const WallStyle st = wallStyle(t);
    const TileType south = tileOr(zone, tx, ty + 1, TileType::Grass);
    const TileType north = tileOr(zone, tx, ty - 1, TileType::Grass);
    const bool southWall = isWallTile(south);
    const bool southRoof = isRoofTile(south);
    const bool southInterior = isRoomFloor(south);
    const bool southOpen = !southWall && !southRoof;
    const bool westOpen = !isWallTile(tileOr(zone, tx - 1, ty, TileType::Grass));
    const bool eastOpen = !isWallTile(tileOr(zone, tx + 1, ty, TileType::Grass));
    const bool northOpen = !isWallTile(north) && !isRoofTile(north);

    const int rise = low ? S / 6 : (northOpen ? S / 3 : S / 5);
    const int capH = low ? qMax(12, S * 8 / 16) : qMax(16, S * 8 / 16);
    const int blockTop = r.top() - rise;
    const int thick = low ? qMax(5, S / 6) : qMax(7, S / 5);

    int faceBottom = r.bottom() + 1;
    if (southOpen && southInterior) {
        faceBottom = r.bottom() + (low ? S / 4 : S / 5);
    } else if (southOpen) {
        faceBottom = r.bottom() + (low ? S / 2 : S * 3 / 4);
    }
    const int blockBottom = southOpen ? faceBottom : r.bottom() + 1;

    const int topLeft = r.left() + (westOpen ? thick : 0);
    const int topRight = r.right() - (eastOpen ? thick : 0);
    const int topW = qMax(4, topRight - topLeft + 1);

    if (!southOpen) {
        // Joined to the south: the run reads as a wall top with thick sides.
        paintWallCap(p, QRect(topLeft, blockTop, topW, r.bottom() - blockTop + 1), st, low);
    } else {
        const int capBottom = blockTop + capH;
        paintWallCap(p, QRect(topLeft, blockTop, topW, capH), st, low);
        paintWallFace(p, QRect(r.left(), capBottom - 1, S, faceBottom - capBottom + 1), st,
                      st.wood && !southInterior);
        if (!southInterior) {
            p.fillRect(r.left(), faceBottom, S, qMax(4, S / 6), QColor(0, 0, 0, 130));
        } else {
            p.fillRect(r.left(), faceBottom, S, qMax(2, S / 12), QColor(0, 0, 0, 90));
        }
    }

    if (westOpen) paintWallSide(p, QRect(r.left(), blockTop, thick, blockBottom - blockTop), st, true);
    if (eastOpen) paintWallSide(p, QRect(r.right() - thick + 1, blockTop, thick, blockBottom - blockTop), st, false);
}

QRect standingRect(const QRect& tile, double scaleW, double scaleH) {
    const int w = qMax(8, static_cast<int>(tile.width() * scaleW));
    const int h = qMax(8, static_cast<int>(tile.height() * scaleH));
    return QRect(tile.center().x() - w / 2, tile.bottom() - h + 1, w, h);
}

void standingScale(TileType t, double& scaleW, double& scaleH) {
    scaleW = 1.0;
    scaleH = 1.0;
    switch (t) {
    case TileType::Tree: scaleW = 2.15; scaleH = 2.55; break;
    case TileType::PineTree: scaleW = 1.70; scaleH = 2.70; break;
    case TileType::Bush: scaleW = 0.58; scaleH = 0.48; break;
    case TileType::Mountain: scaleW = 1.55; scaleH = 2.05; break;
    case TileType::Fence: scaleW = 1.0; scaleH = 0.58; break;
    case TileType::Table: scaleW = 0.98; scaleH = 0.62; break;
    case TileType::Counter: scaleW = 1.0; scaleH = 0.68; break;
    case TileType::DoorClosed:
    case TileType::DoorOpen: scaleW = 0.86; scaleH = 1.38; break;
    case TileType::ChestClosed:
    case TileType::ChestOpen: scaleW = 0.50; scaleH = 0.44; break;
    case TileType::Campfire: scaleW = 0.56; scaleH = 0.50; break;
    case TileType::Bed: scaleW = 0.92; scaleH = 0.78; break;
    case TileType::Signpost: scaleW = 0.62; scaleH = 1.28; break;
    case TileType::Boat: scaleW = 1.20; scaleH = 0.78; break;
    case TileType::MoonStatueOff:
    case TileType::MoonStatueOn: scaleW = 0.72; scaleH = 1.35; break;
    case TileType::SevenStarPillarOff:
    case TileType::SevenStarPillarOn: scaleW = 0.58; scaleH = 1.55; break;
    case TileType::TorchWall: scaleW = 0.42; scaleH = 0.78; break;
    case TileType::LeverOff:
    case TileType::LeverOn: scaleW = 0.48; scaleH = 0.58; break;
    case TileType::PortcullisClosed:
    case TileType::PortcullisOpen: scaleW = 1.0; scaleH = 1.15; break;
    default: break;
    }
}

void objectScale(const QString& id, double& scaleW, double& scaleH) {
    scaleW = 0.62;
    scaleH = 0.70;
    if (id == QStringLiteral("candelabra") || id == QStringLiteral("table_feast") ||
        id == QStringLiteral("table_scrolls")) {
        scaleW = 0.32;
        scaleH = 0.30;
    } else if (id == QStringLiteral("flower_bed") || id == QStringLiteral("bones") ||
               id == QStringLiteral("cracked_rune")) {
        scaleW = 0.62;
        scaleH = 0.32;
    } else if (id == QStringLiteral("banner_red") || id == QStringLiteral("banner_blue") ||
               id == QStringLiteral("weapon_rack") || id == QStringLiteral("bookshelf")) {
        scaleW = 0.70;
        scaleH = 1.35;
    } else if (id == QStringLiteral("brazier") || id == QStringLiteral("potted_plant")) {
        scaleW = 0.46;
        scaleH = 0.70;
    } else if (id == QStringLiteral("barrel")) {
        scaleW = 0.48;
        scaleH = 0.66;
    } else if (id == QStringLiteral("crate") || id == QStringLiteral("sack")) {
        scaleW = 0.50;
        scaleH = 0.46;
    }
}

QColor lightColorForTile(TileType t) {
    switch (t) {
    case TileType::Campfire:
    case TileType::TorchWall:
    case TileType::Lava:
        return QColor(255, 178, 72);
    case TileType::MoonStatueOn:
    case TileType::Portal:
        return QColor(112, 224, 255);
    case TileType::SevenStarPillarOn:
        return QColor(255, 220, 96);
    case TileType::Altar:
        return QColor(246, 118, 156);
    default:
        return QColor(255, 198, 108);
    }
}

QColor scaledColor(const QColor& c, int level) {
    return QColor(c.red() * level / 255, c.green() * level / 255, c.blue() * level / 255);
}

} // namespace

MapViewportWidget::MapViewportWidget(GameEngine* engine, TileAtlas* atlas, QWidget* parent)
    : QWidget(parent), m_engine(engine), m_atlas(atlas) {
    setMouseTracking(true);
    setMinimumSize(560, 420);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    m_animTimer = new QTimer(this);
    connect(m_animTimer, &QTimer::timeout, this, [this]() {
        ++m_animTick;
        if (m_engine) m_engine->pruneVisualEffects();
        update();
    });
    m_animTimer->start(120);

    connect(m_engine, &GameEngine::stateChanged, this, QOverload<>::of(&QWidget::update));
}

MapViewportWidget::GridMetrics MapViewportWidget::computeGridMetrics() const {
    GridMetrics m;
    const int availW = qMax(100, width() - FRAME_PAD * 2);
    const int availH = qMax(100, height() - FRAME_PAD * 2);
    m.tileSize = qMax(28, qMin(availW / VIEW_COLS, availH / VIEW_ROWS));
    m.gridW = m.tileSize * VIEW_COLS;
    m.gridH = m.tileSize * VIEW_ROWS;
    m.originX = (width() - m.gridW) / 2;
    m.originY = (height() - m.gridH) / 2;
    m.startX = m_engine ? (m_engine->playerX() - VIEW_COLS / 2) : 0;
    m.startY = m_engine ? (m_engine->playerY() - VIEW_ROWS / 2) : 0;
    m.mapRect = QRect(m.originX, m.originY, m.gridW, m.gridH);
    return m;
}

QRect MapViewportWidget::tileRect(int tx, int ty, const GridMetrics& m) const {
    return QRect(m.originX + (tx - m.startX) * m.tileSize, m.originY + (ty - m.startY) * m.tileSize, m.tileSize, m.tileSize);
}

QPoint MapViewportWidget::screenToTile(const QPoint& pos) const {
    const GridMetrics m = computeGridMetrics();
    int col = (pos.x() - m.originX) / m.tileSize;
    int row = (pos.y() - m.originY) / m.tileSize;
    if (!m.mapRect.contains(pos) || col < 0 || col >= VIEW_COLS || row < 0 || row >= VIEW_ROWS) {
        return QPoint(-1, -1);
    }
    return QPoint(m.startX + col, m.startY + row);
}

void MapViewportWidget::drawTerrainBlending(QPainter& p, const MapZone& zone, int tx, int ty, const QRect& r) const {
    const TileType t = zone.groundAt(tx, ty);
    const int px = qMax(2, r.width() / 16);

    auto stamp = [&](int x, int y, const QColor& c) {
        p.fillRect(QRect(r.left() + x * px, r.top() + y * px, px, px), c);
    };

    if (isWaterTile(t)) {
        const QColor sand(204, 176, 112);
        const QColor foam(220, 236, 244);
        const QColor wet(56, 140, 212);
        auto shoreH = [&](int y0, bool inwardDown) {
            for (int x = 0; x < 16; ++x) {
                const int jag = ((x * 3 + tx + ty) & 3) == 0 ? 1 : 0;
                stamp(x, inwardDown ? y0 + jag : y0 - jag, sand);
                stamp(x, inwardDown ? y0 + 1 + jag : y0 - 1 - jag, foam);
                if ((x + tx) & 1) stamp(x, inwardDown ? y0 + 2 : y0 - 2, wet);
            }
        };
        auto shoreV = [&](int x0, bool inwardRight) {
            for (int y = 0; y < 16; ++y) {
                const int jag = ((y * 3 + tx + ty) & 3) == 0 ? 1 : 0;
                stamp(inwardRight ? x0 + jag : x0 - jag, y, sand);
                stamp(inwardRight ? x0 + 1 + jag : x0 - 1 - jag, y, foam);
            }
        };
        if (zone.inBounds(tx, ty - 1) && isLandTile(zone.groundAt(tx, ty - 1))) shoreH(0, true);
        if (zone.inBounds(tx, ty + 1) && isLandTile(zone.groundAt(tx, ty + 1))) shoreH(15, false);
        if (zone.inBounds(tx - 1, ty) && isLandTile(zone.groundAt(tx - 1, ty))) shoreV(0, true);
        if (zone.inBounds(tx + 1, ty) && isLandTile(zone.groundAt(tx + 1, ty))) shoreV(15, false);
    } else if (t == TileType::Path || t == TileType::Sand) {
        const QColor grass(56, 140, 36);
        const QColor grassD(40, 112, 28);
        auto grassEdgeH = [&](int y) {
            for (int x = 0; x < 16; ++x) {
                if (((x + tx + ty) & 1) == 0) stamp(x, y, grass);
                else stamp(x, y, grassD);
            }
        };
        auto grassEdgeV = [&](int x) {
            for (int y = 0; y < 16; ++y) {
                if (((y + tx) & 1) == 0) stamp(x, y, grass);
                else stamp(x, y, grassD);
            }
        };
        if (zone.inBounds(tx, ty - 1) && isGrassLike(zone.groundAt(tx, ty - 1))) grassEdgeH(0);
        if (zone.inBounds(tx, ty + 1) && isGrassLike(zone.groundAt(tx, ty + 1))) grassEdgeH(15);
        if (zone.inBounds(tx - 1, ty) && isGrassLike(zone.groundAt(tx - 1, ty))) grassEdgeV(0);
        if (zone.inBounds(tx + 1, ty) && isGrassLike(zone.groundAt(tx + 1, ty))) grassEdgeV(15);
    }
}

void MapViewportWidget::drawCarvedStoneFrame(QPainter& p, const QRect& mapRect) const {
    const QRect outer = mapRect.adjusted(-FRAME_PAD, -FRAME_PAD, FRAME_PAD, FRAME_PAD);
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);

    p.fillRect(outer, QColor(72, 44, 16));
    p.fillRect(outer.adjusted(2, 2, -2, -2), QColor(120, 80, 28));
    p.fillRect(outer.adjusted(4, 4, -4, -4), QColor(48, 28, 12));

    p.setPen(QColor(228, 188, 64));
    p.drawRect(outer.adjusted(1, 1, -2, -2));
    p.setPen(QColor(156, 112, 28));
    p.drawRect(mapRect.adjusted(-3, -3, 2, 2));
    p.setPen(QColor(16, 12, 8));
    p.drawRect(mapRect.adjusted(-1, -1, 0, 0));

    const QPoint corners[4] = {
        outer.topLeft() + QPoint(3, 3),
        outer.topRight() + QPoint(-5, 3),
        outer.bottomLeft() + QPoint(3, -5),
        outer.bottomRight() + QPoint(-5, -5)
    };
    for (const QPoint& c : corners) {
        p.fillRect(QRect(c, QSize(3, 3)), QColor(228, 188, 64));
        p.fillRect(QRect(c + QPoint(1, 1), QSize(1, 1)), QColor(255, 236, 168));
    }
    p.restore();
}

void MapViewportWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.setRenderHint(QPainter::Antialiasing, false);
    p.fillRect(rect(), QColor(24, 16, 8));

    if (!m_engine || !m_atlas) return;
    const MapZone& zone = m_engine->currentZone();

    const GridMetrics gm = computeGridMetrics();
    const int tileSize = gm.tileSize;
    const int originX = gm.originX;
    const int originY = gm.originY;
    const int startX = gm.startX;
    const int startY = gm.startY;
    const QRect mapRect = gm.mapRect;
    const int tileAnim = (m_animTick / 3) % 4;
    const int spriteAnim = (m_animTick / 4) % 2;

    drawCarvedStoneFrame(p, mapRect);

    p.save();
    p.setClipRect(mapRect);

    auto drawActor = [&](const QRect& tile, const QPixmap& pm, bool mirror) {
        const QRect dest = standingRect(tile, 0.78, 1.22);
        p.fillRect(QRect(dest.center().x() - dest.width() / 3, dest.bottom() - 2, dest.width() * 2 / 3, 3),
                   QColor(0, 0, 0, 110));
        if (mirror) {
            p.save();
            p.translate(dest.center());
            p.scale(-1, 1);
            p.drawPixmap(QRect(-dest.width() / 2, -dest.height() / 2, dest.width(), dest.height()), pm);
            p.restore();
        } else {
            p.drawPixmap(dest, pm);
        }
        return dest;
    };

    // Ground plane only. Standing walls, roofs, trees and furniture are drawn later,
    // north to south, so their height can overlap the tile behind them.
    for (int row = 0; row < VIEW_ROWS; ++row) {
        for (int col = 0; col < VIEW_COLS; ++col) {
            int tx = startX + col;
            int ty = startY + row;
            QRect r(originX + col * tileSize, originY + row * tileSize, tileSize, tileSize);

            if (!zone.inBounds(tx, ty)) {
                p.fillRect(r, zone.isDungeon ? QColor(12, 10, 14) : QColor(18, 48, 92));
                continue;
            }

            const TileType t = zone.tileAt(tx, ty);
            TileType ground = t;
            if (isOverlayTile(t) || isStructureTile(t)) {
                ground = zone.groundAt(tx, ty);
                if (isStructureTile(ground) || isOverlayTile(ground)) {
                    ground = zone.isDungeon ? TileType::DarkFloor : TileType::Grass;
                }
            }
            if (fountainBasin(zone, tx, ty)) {
                p.drawPixmap(r, m_atlas->tilePixmap(TileType::ShallowWater, tileAnim));
                p.fillRect(r, QColor(12, 48, 110, 50));
                p.fillRect(r.left(), r.top(), r.width(), qMax(3, r.height() / 8), QColor(8, 24, 56, 150));
            } else {
                p.drawPixmap(r, m_atlas->tilePixmap(ground, tileAnim));
            }
            drawTerrainBlending(p, zone, tx, ty, r);

            if (isFlatOverlay(t)) {
                p.drawPixmap(r, m_atlas->tilePixmap(t, tileAnim));
            }

            if (isTileWalkable(t)) {
                if (ty > 0 && castsShadow(zone.tileAt(tx, ty - 1))) {
                    const int sh = qMax(3, r.height() / 6);
                    p.fillRect(QRect(r.left(), r.top(), r.width(), sh), QColor(0, 0, 0, 96));
                }
                if (tx > 0 && castsShadow(zone.tileAt(tx - 1, ty))) {
                    const int sw = qMax(2, r.width() / 10);
                    p.fillRect(QRect(r.left(), r.top(), sw, r.height()), QColor(0, 0, 0, 56));
                }
            }
        }
    }

    QVector<const MapObject*> visibleObjects;
    visibleObjects.reserve(zone.objects.size());
    for (const MapObject& obj : zone.objects) {
        if (obj.x < startX - 1 || obj.x >= startX + VIEW_COLS + 1 || obj.y < startY - 1 || obj.y >= startY + VIEW_ROWS + 1) continue;
        if (!m_engine->isTileVisible(obj.x, obj.y) && !zone.isExplored(obj.x, obj.y)) continue;
        visibleObjects.append(&obj);
    }
    std::stable_sort(visibleObjects.begin(), visibleObjects.end(),
                     [](const MapObject* a, const MapObject* b) {
                         if (a->y != b->y) return a->y < b->y;
                         return a->zOrder < b->zOrder;
                     });

    const QVector<Character>& party = m_engine->party();
    const QVector<QPoint> trail = m_engine->partyTrail();
    QRect playerRect = standingRect(tileRect(m_engine->playerX(), m_engine->playerY(), gm), 0.78, 1.22);

    auto rowVisible = [&](int row, int col) {
        if (col < -1 || col > VIEW_COLS || row < -1 || row > VIEW_ROWS) return false;
        const bool onScreen = col >= 0 && col < VIEW_COLS && row >= 0 && row < VIEW_ROWS;
        return onScreen || row == -1 || row == VIEW_ROWS || col == -1 || col == VIEW_COLS;
    };

    auto drawRoofAt = [&](int tx, int ty) {
        if (!zone.inBounds(tx, ty) || !isRoofTile(zone.tileAt(tx, ty))) return;
        const QRect r = tileRect(tx, ty, gm);
        const int rise = tileSize / 2;
        const int drop = tileSize * 2 / 3;
        const QRect dest(r.left() - 3, r.top() - rise, r.width() + 6, r.height() + rise + drop);
        p.drawPixmap(dest, m_atlas->tilePixmap(zone.tileAt(tx, ty), tileAnim));
        const int eave = qMax(6, tileSize / 4);
        p.fillRect(QRect(dest.left(), dest.bottom() - eave, dest.width(), eave), QColor(28, 14, 8, 170));
        p.fillRect(QRect(dest.left(), dest.bottom() - eave, dest.width(), 2), QColor(232, 196, 120));
        p.fillRect(QRect(dest.left(), dest.bottom() - 2, dest.width(), 3), QColor(16, 12, 8));
        p.fillRect(QRect(dest.left(), dest.bottom(), dest.width(), qMax(4, tileSize / 7)), QColor(0, 0, 0, 110));
    };

    // Painter's order: north rows first, so southern facades and actors overlap them.
    for (int row = -1; row <= VIEW_ROWS; ++row) {
        const int ty = startY + row;
        for (int col = -1; col <= VIEW_COLS; ++col) {
            const int tx = startX + col;
            if (!zone.inBounds(tx, ty) || !rowVisible(row, col)) continue;
            const TileType wall = zone.tileAt(tx, ty);
            if (isWallTile(wall)) drawObliqueWallBlock(p, zone, tx, ty, tileRect(tx, ty, gm), wall);
        }
        // Roof of the row to the north, after this row's walls, so the eave sits on them.
        for (int col = -1; col <= VIEW_COLS; ++col) {
            if (!rowVisible(row, col)) continue;
            drawRoofAt(startX + col, ty - 1);
        }
        for (int col = -1; col <= VIEW_COLS; ++col) {
            const int tx = startX + col;
            if (!zone.inBounds(tx, ty) || !rowVisible(row, col)) continue;

            const TileType t = zone.tileAt(tx, ty);
            QRect r = tileRect(tx, ty, gm);

            if ((isStructureTile(t) && !isWallTile(t) && !isRoofTile(t)) ||
                (isOverlayTile(t) && !isFlatOverlay(t))) {
                double sw = 1.0, sh = 1.0;
                standingScale(t, sw, sh);
                const QRect dest = standingRect(r, sw, sh);
                if (t != TileType::Mountain) {
                    p.fillRect(QRect(dest.center().x() - dest.width() / 3, r.bottom() - 3,
                                     dest.width() * 2 / 3, 3),
                               QColor(0, 0, 0, 80));
                }
                p.drawPixmap(dest, m_atlas->tilePixmap(t, tileAnim));
            }

            for (const MapObject* obj : visibleObjects) {
                if (obj->x != tx || obj->y != ty) continue;
                const QPixmap pm = m_atlas->objectPixmap(obj->objectId, tileAnim);
                if (pm.isNull()) continue;
                double ow = 0.62, oh = 0.68;
                objectScale(obj->objectId, ow, oh);
                QRect dest = standingRect(r, ow, oh);
                dest.translate(0, obj->offsetY * tileSize / TileAtlas::TILE_SIZE);
                p.drawPixmap(dest, pm);
            }

            for (const MapItem& mi : zone.items) {
                if (mi.picked || mi.x != tx || mi.y != ty || !m_engine->isTileVisible(mi.x, mi.y)) continue;
                if (!m_engine->itemDb().contains(mi.itemId)) continue;
                QRect dest = standingRect(r, 0.24, 0.24);
                if (t == TileType::Table || t == TileType::Counter) dest.translate(0, -tileSize / 5);
                p.drawPixmap(dest, m_atlas->itemIcon(m_engine->itemDb().value(mi.itemId).iconId));
            }

            for (const NPC& npc : zone.npcs) {
                if (!npc.visible || npc.x != tx || npc.y != ty || !m_engine->isTileVisible(npc.x, npc.y)) continue;
                const QRect dest = drawActor(r, m_atlas->spritePixmap(npc.spriteId, spriteAnim), false);
                if (!npc.shopItemIds.isEmpty()) {
                    p.fillRect(QRect(dest.right() - 4, dest.top() + 2, 4, 4), QColor(248, 206, 82));
                } else if (!npc.specialTrigger.isEmpty()) {
                    p.fillRect(QRect(dest.right() - 4, dest.top() + 2, 4, 4), QColor(112, 226, 255));
                }
            }

            for (const Monster& m : zone.monsters) {
                if (!m.alive || m.x != tx || m.y != ty || !m_engine->isTileVisible(m.x, m.y)) continue;
                const double boss = m.bossTag.isEmpty() ? 1.0 : 1.25;
                const QRect dest = standingRect(r, 0.84 * boss, 1.24 * boss);
                p.drawPixmap(dest, m_atlas->spritePixmap(m.spriteId, spriteAnim));
                if (m.stunTurns > 0) {
                    p.setPen(QPen(QColor(126, 226, 255), 2));
                    p.setBrush(Qt::NoBrush);
                    p.drawRect(dest.adjusted(2, 2, -2, -2));
                }
                const int bw = dest.width();
                const int bx = dest.left();
                const int by = qMax(originY + 2, dest.top() - 5);
                p.fillRect(bx - 1, by - 1, bw + 2, 5, QColor(28, 18, 12));
                p.fillRect(bx, by, bw, 3, QColor(62, 16, 16));
                double ratio = (m.maxHp > 0) ? (static_cast<double>(m.hp) / m.maxHp) : 0.0;
                p.fillRect(bx, by, static_cast<int>(bw * ratio), 3, m.bossTag.isEmpty() ? QColor(222, 58, 58) : QColor(246, 186, 56));
            }

            for (int i = qMin(party.size() - 1, trail.size() - 1); i >= 1; --i) {
                if (party[i].hp <= 0) continue;
                QPoint pt = trail[i];
                if (pt.x() != tx || pt.y() != ty) continue;
                if (pt == QPoint(m_engine->playerX(), m_engine->playerY())) continue;
                drawActor(r, m_atlas->spritePixmap(party[i].spriteId, spriteAnim), false);
            }

            if (tx == m_engine->playerX() && ty == m_engine->playerY()) {
                QString leaderSprite = party.isEmpty() ? QStringLiteral("rowan") : party[0].spriteId;
                playerRect = drawActor(r, m_atlas->spritePixmap(leaderSprite, spriteAnim),
                                       m_engine->playerFacing() == Direction::West);
                if (m_engine->combatMode()) {
                    p.setPen(QPen(QColor(238, 78, 68, 215), 2));
                    p.setBrush(Qt::NoBrush);
                    p.drawRect(playerRect.adjusted(1, 1, -1, -1));
                }
            }
        }
    }

    // 7. Ambient day/night tint + multi-source warm/arcane flickering lights
    double dl = m_engine->daylightFactor();
    if (dl < 0.94) {
        int darkness = static_cast<int>((1.0 - dl) * (zone.isDungeon ? 185 : 140));
        QColor tint = zone.isDungeon ? QColor(12, 10, 24, darkness) : QColor(18, 26, 56, darkness);
        p.fillRect(mapRect, tint);

        p.setCompositionMode(QPainter::CompositionMode_Plus);
        // Player torchlight
        const QPointF pc = playerRect.center();
        const double flicker = (m_animTick % 2 == 0) ? 1.0 : 1.03;
        const double pRad = tileSize * m_engine->currentLightRadius() * 0.9 * flicker;
        QRadialGradient pGrad(pc, pRad);
        const int pAlpha = (m_engine->torchTurns() > 0) ? 74 : 36;
        pGrad.setColorAt(0.0, QColor(255, 206, 118, pAlpha));
        pGrad.setColorAt(0.55, QColor(255, 162, 64, pAlpha / 2));
        pGrad.setColorAt(1.0, QColor(255, 148, 48, 0));
        p.fillRect(mapRect, pGrad);

        // Visible world light sources (campfires, torches, statues, pillars, portals).
        // They are merged by maximum in a half-resolution light map, so that a cluster
        // of lights is never brighter than a single one.
        const double lRad = tileSize * 2.8 * flicker;
        QImage lightMap;
        QPainter lp;
        auto addLight = [&](int tx, int ty, const QColor& color) {
            if (lightMap.isNull()) {
                lightMap = QImage((mapRect.width() + 1) / 2, (mapRect.height() + 1) / 2, QImage::Format_RGB32);
                lightMap.fill(Qt::black);
                lp.begin(&lightMap);
                lp.scale(0.5, 0.5);
                lp.translate(-mapRect.topLeft());
                lp.setCompositionMode(QPainter::CompositionMode_Lighten);
            }
            const QPointF lc = tileRect(tx, ty, gm).center();
            // Opaque colours: Lighten is a plain maximum only without alpha.
            QRadialGradient lg(lc, lRad);
            lg.setColorAt(0.0, scaledColor(color, 86));
            lg.setColorAt(0.55, scaledColor(color, 34));
            lg.setColorAt(1.0, Qt::black);
            lp.fillRect(QRectF(lc.x() - lRad, lc.y() - lRad, lRad * 2, lRad * 2), lg);
        };
        for (int row = 0; row < VIEW_ROWS; ++row) {
            for (int col = 0; col < VIEW_COLS; ++col) {
                int tx = startX + col;
                int ty = startY + row;
                if (!zone.inBounds(tx, ty) || !m_engine->isTileVisible(tx, ty)) continue;
                TileType t = zone.tileAt(tx, ty);
                if (isTileLightSource(t)) {
                    addLight(tx, ty, lightColorForTile(t));
                }
            }
        }
        for (const MapObject* obj : visibleObjects) {
            if (obj->emitsLight && m_engine->isTileVisible(obj->x, obj->y)) {
                addLight(obj->x, obj->y, obj->lightColor);
            }
        }
        if (!lightMap.isNull()) {
            lp.end();
            p.drawImage(QRect(mapRect.topLeft(), lightMap.size() * 2), lightMap);
        }
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }

    // 8. LOS shadow mask. Unexplored tiles are fully covered; the soft edge is painted
    // on the visible side, so that it never shows what lies in the dark.
    const QColor shadow(8, 7, 12);
    const QColor shadowSoft(8, 7, 12, 170);
    const QColor shadowNone(8, 7, 12, 0);
    const int feather = qMax(4, tileSize / 4);
    auto isUnknown = [&](int tx, int ty) {
        return zone.inBounds(tx, ty) && !m_engine->isTileVisible(tx, ty) && !zone.isExplored(tx, ty);
    };
    auto fillFeather = [&](const QRect& er, const QPoint& from, const QPoint& to) {
        QLinearGradient g(from, to);
        g.setColorAt(0.0, shadowSoft);
        g.setColorAt(1.0, shadowNone);
        p.fillRect(er, g);
    };
    for (int row = 0; row < VIEW_ROWS; ++row) {
        for (int col = 0; col < VIEW_COLS; ++col) {
            int tx = startX + col;
            int ty = startY + row;
            if (!zone.inBounds(tx, ty)) continue;
            QRect r(originX + col * tileSize, originY + row * tileSize, tileSize, tileSize);
            if (isUnknown(tx, ty)) {
                p.fillRect(r, shadow);
                continue;
            }
            if (!m_engine->isTileVisible(tx, ty)) {
                p.fillRect(r, QColor(8, 7, 12, zone.isDungeon ? 185 : 138));
                continue;
            }
            const int right = r.left() + tileSize;
            const int bottom = r.top() + tileSize;
            if (isUnknown(tx, ty - 1))
                fillFeather(QRect(r.left(), r.top(), tileSize, feather), r.topLeft(), QPoint(r.left(), r.top() + feather));
            if (isUnknown(tx, ty + 1))
                fillFeather(QRect(r.left(), bottom - feather, tileSize, feather), QPoint(r.left(), bottom), QPoint(r.left(), bottom - feather));
            if (isUnknown(tx - 1, ty))
                fillFeather(QRect(r.left(), r.top(), feather, tileSize), r.topLeft(), QPoint(r.left() + feather, r.top()));
            if (isUnknown(tx + 1, ty))
                fillFeather(QRect(right - feather, r.top(), feather, tileSize), QPoint(right, r.top()), QPoint(right - feather, r.top()));
        }
    }

    // 9. Spell effects
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (const SpellEffect& fx : m_engine->spellEffects()) {
        double progress = static_cast<double>(now - fx.createdMs) / qMax(1, fx.durationMs);
        if (progress < 0.0 || progress > 1.0) continue;
        QRect r = tileRect(fx.tileX, fx.tileY, gm);
        QColor c = fx.color;
        c.setAlphaF(1.0 - progress);
        double rad = tileSize * (0.4 + progress * (fx.radiusTiles + 0.5));
        p.setPen(QPen(c, 3.0));
        p.setBrush(QColor(c.red(), c.green(), c.blue(), static_cast<int>(c.alpha() * 0.35)));
        p.drawEllipse(QPointF(r.center()), rad, rad);
    }

    // 10. Floating damage / notification text
    QFont ftFont(QStringLiteral("PingFang TC"), 12, QFont::Bold);
    p.setFont(ftFont);
    for (const FloatingText& ft : m_engine->floatingTexts()) {
        double progress = static_cast<double>(now - ft.createdMs) / qMax(1, ft.durationMs);
        if (progress < 0.0 || progress > 1.0) continue;
        QRect r = tileRect(ft.tileX, ft.tileY, gm);
        int dy = static_cast<int>(progress * 26);
        QColor shadow(12, 8, 6, static_cast<int>((1.0 - progress) * 230));
        QColor fg = ft.color;
        fg.setAlphaF(1.0 - progress);
        QRect tr(r.center().x() - 80, r.top() - dy - 12, 160, 22);
        p.setPen(shadow);
        p.drawText(tr.translated(1, 1), Qt::AlignCenter, ft.text);
        p.setPen(fg);
        p.drawText(tr, Qt::AlignCenter, ft.text);
    }

    // 11. Subtle contextual corner-bracket hover reticle
    if (zone.inBounds(m_hoverTile.x(), m_hoverTile.y())) {
        QRect hr = tileRect(m_hoverTile.x(), m_hoverTile.y(), gm).adjusted(1, 1, -2, -2);
        QColor rc(242, 204, 96, 230);
        if (m_engine->commandMode() == CommandMode::AttackTarget) rc = QColor(246, 78, 68, 240);
        else if (m_engine->commandMode() == CommandMode::CastTarget) rc = QColor(98, 212, 255, 240);
        else if (m_engine->commandMode() == CommandMode::TalkTarget) rc = QColor(120, 242, 162, 240);
        p.setPen(QPen(rc, 2.0));
        const int bl = qMax(6, tileSize / 5);
        p.drawLine(hr.topLeft(), hr.topLeft() + QPoint(bl, 0));
        p.drawLine(hr.topLeft(), hr.topLeft() + QPoint(0, bl));
        p.drawLine(hr.topRight(), hr.topRight() + QPoint(-bl, 0));
        p.drawLine(hr.topRight(), hr.topRight() + QPoint(0, bl));
        p.drawLine(hr.bottomLeft(), hr.bottomLeft() + QPoint(bl, 0));
        p.drawLine(hr.bottomLeft(), hr.bottomLeft() + QPoint(0, -bl));
        p.drawLine(hr.bottomRight(), hr.bottomRight() + QPoint(-bl, 0));
        p.drawLine(hr.bottomRight(), hr.bottomRight() + QPoint(0, -bl));
    }

    p.restore();
}

void MapViewportWidget::mouseMoveEvent(QMouseEvent* event) {
    QPoint t = screenToTile(event->pos());
    if (t != m_hoverTile) {
        m_hoverTile = t;
        if (m_engine && m_engine->currentZone().inBounds(t.x(), t.y())) {
            emit tileHovered(m_engine->describeTileBrief(t.x(), t.y()));
        } else {
            emit tileHovered(QString());
        }
        update();
    }
}

void MapViewportWidget::mousePressEvent(QMouseEvent* event) {
    if (!m_engine) return;
    QPoint t = screenToTile(event->pos());
    if (!m_engine->currentZone().inBounds(t.x(), t.y())) return;

    if (event->button() == Qt::RightButton) {
        m_engine->lookAtTile(t.x(), t.y());
    } else if (event->button() == Qt::LeftButton) {
        m_engine->executeCommandAtTile(t.x(), t.y());
    }
    update();
}

void MapViewportWidget::leaveEvent(QEvent*) {
    m_hoverTile = QPoint(-1, -1);
    emit tileHovered(QString());
    update();
}
