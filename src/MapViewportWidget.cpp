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
    const int edge = qMax(4, r.width() / 5);

    if (isWaterTile(t)) {
        // Soft sandy/foamy shoreline curves along edges adjacent to land
        auto drawShoreEdge = [&](const QRect& er, Qt::Orientation orient, bool flip) {
            QLinearGradient g;
            if (orient == Qt::Horizontal) {
                g = QLinearGradient(er.left(), er.top(), er.left(), er.bottom());
            } else {
                g = QLinearGradient(er.left(), er.top(), er.right(), er.top());
            }
            if (!flip) {
                g.setColorAt(0.0, QColor(232, 224, 198, 175));
                g.setColorAt(0.45, QColor(142, 214, 240, 120));
                g.setColorAt(1.0, QColor(42, 114, 168, 0));
            } else {
                g.setColorAt(0.0, QColor(42, 114, 168, 0));
                g.setColorAt(0.55, QColor(142, 214, 240, 120));
                g.setColorAt(1.0, QColor(232, 224, 198, 175));
            }
            p.fillRect(er, g);
        };
        if (zone.inBounds(tx, ty - 1) && isLandTile(zone.groundAt(tx, ty - 1)))
            drawShoreEdge(QRect(r.left(), r.top(), r.width(), edge), Qt::Horizontal, false);
        if (zone.inBounds(tx, ty + 1) && isLandTile(zone.groundAt(tx, ty + 1)))
            drawShoreEdge(QRect(r.left(), r.bottom() - edge + 1, r.width(), edge), Qt::Horizontal, true);
        if (zone.inBounds(tx - 1, ty) && isLandTile(zone.groundAt(tx - 1, ty)))
            drawShoreEdge(QRect(r.left(), r.top(), edge, r.height()), Qt::Vertical, false);
        if (zone.inBounds(tx + 1, ty) && isLandTile(zone.groundAt(tx + 1, ty)))
            drawShoreEdge(QRect(r.right() - edge + 1, r.top(), edge, r.height()), Qt::Vertical, true);
    } else if (t == TileType::Path || t == TileType::Sand) {
        // Gentle grassy overhang where paths or sand meet grass
        auto drawGrassEdge = [&](const QRect& er, Qt::Orientation orient, bool flip) {
            QLinearGradient g = (orient == Qt::Horizontal)
                ? QLinearGradient(er.left(), er.top(), er.left(), er.bottom())
                : QLinearGradient(er.left(), er.top(), er.right(), er.top());
            if (!flip) {
                g.setColorAt(0.0, QColor(58, 106, 44, 130));
                g.setColorAt(1.0, QColor(58, 106, 44, 0));
            } else {
                g.setColorAt(0.0, QColor(58, 106, 44, 0));
                g.setColorAt(1.0, QColor(58, 106, 44, 130));
            }
            p.fillRect(er, g);
        };
        const int gEdge = qMax(3, r.width() / 7);
        if (zone.inBounds(tx, ty - 1) && isGrassLike(zone.groundAt(tx, ty - 1)))
            drawGrassEdge(QRect(r.left(), r.top(), r.width(), gEdge), Qt::Horizontal, false);
        if (zone.inBounds(tx, ty + 1) && isGrassLike(zone.groundAt(tx, ty + 1)))
            drawGrassEdge(QRect(r.left(), r.bottom() - gEdge + 1, r.width(), gEdge), Qt::Horizontal, true);
        if (zone.inBounds(tx - 1, ty) && isGrassLike(zone.groundAt(tx - 1, ty)))
            drawGrassEdge(QRect(r.left(), r.top(), gEdge, r.height()), Qt::Vertical, false);
        if (zone.inBounds(tx + 1, ty) && isGrassLike(zone.groundAt(tx + 1, ty)))
            drawGrassEdge(QRect(r.right() - gEdge + 1, r.top(), gEdge, r.height()), Qt::Vertical, true);
    }
}

void MapViewportWidget::drawCarvedStoneFrame(QPainter& p, const QRect& mapRect) const {
    const QRect outer = mapRect.adjusted(-FRAME_PAD, -FRAME_PAD, FRAME_PAD, FRAME_PAD);
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);

    // Chiseled stone frame body
    QLinearGradient sg(outer.topLeft(), outer.bottomRight());
    sg.setColorAt(0.0, QColor(126, 112, 92));
    sg.setColorAt(0.5, QColor(88, 76, 62));
    sg.setColorAt(1.0, QColor(52, 44, 36));
    p.setPen(QPen(QColor(24, 18, 12), 2));
    p.setBrush(sg);
    p.drawRoundedRect(outer, 4, 4);

    // Top-left bevel highlight & bottom-right shadow
    p.setPen(QPen(QColor(178, 158, 126, 180), 1.5));
    p.drawLine(outer.topLeft() + QPoint(2, 2), outer.topRight() + QPoint(-2, 2));
    p.drawLine(outer.topLeft() + QPoint(2, 2), outer.bottomLeft() + QPoint(2, -2));

    // Inner bronze molding around map viewport
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(204, 158, 68), 2.0));
    p.drawRect(mapRect.adjusted(-2, -2, 1, 1));
    p.setPen(QPen(QColor(46, 32, 16), 1.0));
    p.drawRect(mapRect.adjusted(-4, -4, 3, 3));

    // 4 antique bronze corner rivets
    const QPoint corners[4] = {
        outer.topLeft() + QPoint(5, 5),
        outer.topRight() + QPoint(-5, 5),
        outer.bottomLeft() + QPoint(5, -5),
        outer.bottomRight() + QPoint(-5, -5)
    };
    for (const QPoint& c : corners) {
        p.setBrush(QColor(218, 174, 78));
        p.setPen(QPen(QColor(58, 38, 14), 1.0));
        p.drawEllipse(QPointF(c), 3.2, 3.2);
        p.setBrush(QColor(255, 236, 168));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(c + QPoint(-1, -1)), 1.1, 1.1);
    }
    p.restore();
}

void MapViewportWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor(14, 11, 9));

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

    // 1. Layer 0 (Ground terrain + blending), Layer 1 (Transparent overlay tiles), Layer 2 (3/4 drop shadows)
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
            const TileType ground = isOverlayTile(t) ? zone.groundAt(tx, ty) : t;
            p.drawPixmap(r, m_atlas->tilePixmap(ground, tileAnim));
            drawTerrainBlending(p, zone, tx, ty, r);

            // Layer 1: Transparent object/overlay tile composited cleanly over the ground
            if (isOverlayTile(t)) {
                p.drawPixmap(r, m_atlas->tilePixmap(t, tileAnim));
            }

            // Layer 2: Soft 3/4 directional shadow south/east of solid structures & trees.
            // It also falls on walkable overlays such as carpets, piers and open doors.
            if (isTileWalkable(t)) {
                if (ty > 0 && castsShadow(zone.tileAt(tx, ty - 1))) {
                    const int sh = qMax(6, r.height() / 4);
                    QLinearGradient sg(r.left(), r.top(), r.left(), r.top() + sh);
                    sg.setColorAt(0.0, QColor(0, 0, 0, 92));
                    sg.setColorAt(1.0, QColor(0, 0, 0, 0));
                    p.fillRect(QRect(r.left(), r.top(), r.width(), sh), sg);
                }
                if (tx > 0 && castsShadow(zone.tileAt(tx - 1, ty))) {
                    const int sw = qMax(4, r.width() / 7);
                    QLinearGradient sg(r.left(), r.top(), r.left() + sw, r.top());
                    sg.setColorAt(0.0, QColor(0, 0, 0, 56));
                    sg.setColorAt(1.0, QColor(0, 0, 0, 0));
                    p.fillRect(QRect(r.left(), r.top(), sw, r.height()), sg);
                }
            }
        }
    }

    // 1.5. Layer 3: Stacked transparent MapObjects (sorted by zOrder)
    QVector<const MapObject*> visibleObjects;
    visibleObjects.reserve(zone.objects.size());
    for (const MapObject& obj : zone.objects) {
        if (obj.x < startX || obj.x >= startX + VIEW_COLS || obj.y < startY || obj.y >= startY + VIEW_ROWS) continue;
        if (!m_engine->isTileVisible(obj.x, obj.y) && !zone.isExplored(obj.x, obj.y)) continue;
        visibleObjects.append(&obj);
    }
    std::stable_sort(visibleObjects.begin(), visibleObjects.end(),
                     [](const MapObject* a, const MapObject* b) { return a->zOrder < b->zOrder; });
    for (const MapObject* obj : visibleObjects) {
        const QPixmap pm = m_atlas->objectPixmap(obj->objectId, tileAnim);
        if (pm.isNull()) continue;
        const int oy = obj->offsetY * tileSize / TileAtlas::TILE_SIZE;
        p.drawPixmap(tileRect(obj->x, obj->y, gm).translated(0, oy), pm);
    }

    // 2. Layer 4: Ground items (or stacked neatly on tabletops/counters) with contact shadow
    for (const MapItem& mi : zone.items) {
        if (mi.picked || !m_engine->isTileVisible(mi.x, mi.y)) continue;
        QRect r = tileRect(mi.x, mi.y, gm);
        const TileType under = zone.tileAt(mi.x, mi.y);
        if (under == TileType::Table || under == TileType::Counter) {
            r.translate(0, -tileSize / 6);
        }
        if (m_engine->itemDb().contains(mi.itemId)) {
            QPixmap icon = m_atlas->itemIcon(m_engine->itemDb().value(mi.itemId).iconId);
            const int pad = tileSize / 4;
            QRect ir = r.adjusted(pad, pad, -pad, -pad);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, 88));
            p.drawEllipse(QPointF(r.center().x(), r.bottom() - pad + 1), ir.width() * 0.42, 3.0);
            p.drawPixmap(ir, icon);
        }
    }

    // 3. NPCs
    for (const NPC& npc : zone.npcs) {
        if (!npc.visible || !m_engine->isTileVisible(npc.x, npc.y)) continue;
        QRect r = tileRect(npc.x, npc.y, gm);
        p.drawPixmap(r, m_atlas->spritePixmap(npc.spriteId, spriteAnim));
        if (!npc.shopItemIds.isEmpty()) {
            p.setBrush(QColor(248, 206, 82));
            p.setPen(QPen(QColor(68, 44, 16), 1.0));
            p.drawEllipse(QPointF(r.right() - 6, r.top() + 6), 3.2, 3.2);
        } else if (!npc.specialTrigger.isEmpty()) {
            p.setBrush(QColor(112, 226, 255));
            p.setPen(QPen(QColor(24, 52, 82), 1.0));
            p.drawEllipse(QPointF(r.right() - 6, r.top() + 6), 3.2, 3.2);
        }
    }

    // 4. Monsters with bronze-framed HP bars
    for (const Monster& m : zone.monsters) {
        if (!m.alive || !m_engine->isTileVisible(m.x, m.y)) continue;
        QRect r = tileRect(m.x, m.y, gm);
        p.drawPixmap(r, m_atlas->spritePixmap(m.spriteId, spriteAnim));
        if (m.stunTurns > 0) {
            p.setPen(QPen(QColor(126, 226, 255), 2));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(r.adjusted(6, 2, -6, -tileSize + 12));
        }
        const int bw = tileSize - 8;
        const int bx = r.left() + 4;
        const int by = qMax(originY + 2, r.top() - 2);
        p.fillRect(bx - 1, by - 1, bw + 2, 6, QColor(28, 18, 12));
        p.fillRect(bx, by, bw, 4, QColor(62, 16, 16));
        double ratio = (m.maxHp > 0) ? (static_cast<double>(m.hp) / m.maxHp) : 0.0;
        p.fillRect(bx, by, static_cast<int>(bw * ratio), 4, m.bossTag.isEmpty() ? QColor(222, 58, 58) : QColor(246, 186, 56));
    }

    // 5. Party followers (Ultima trail behind leader)
    const QVector<Character>& party = m_engine->party();
    const QVector<QPoint> trail = m_engine->partyTrail();
    for (int i = qMin(party.size() - 1, trail.size() - 1); i >= 1; --i) {
        if (party[i].hp <= 0) continue;
        QPoint pt = trail[i];
        if (pt == QPoint(m_engine->playerX(), m_engine->playerY())) continue;
        QRect r = tileRect(pt.x(), pt.y(), gm);
        p.drawPixmap(r, m_atlas->spritePixmap(party[i].spriteId, spriteAnim));
    }

    // 6. Player / Party leader (mirrored via painter transform without reallocating)
    QRect playerRect = tileRect(m_engine->playerX(), m_engine->playerY(), gm);
    QString leaderSprite = party.isEmpty() ? QStringLiteral("rowan") : party[0].spriteId;
    if (m_engine->combatMode()) {
        p.setPen(QPen(QColor(238, 78, 68, 215), 2));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(playerRect.adjusted(2, 2, -2, -2), 4, 4);
    }
    const QPixmap playerPm = m_atlas->spritePixmap(leaderSprite, spriteAnim);
    if (m_engine->playerFacing() == Direction::West) {
        p.save();
        p.translate(playerRect.center());
        p.scale(-1, 1);
        p.drawPixmap(QRect(-playerRect.width() / 2, -playerRect.height() / 2, playerRect.width(), playerRect.height()), playerPm);
        p.restore();
    } else {
        p.drawPixmap(playerRect, playerPm);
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
