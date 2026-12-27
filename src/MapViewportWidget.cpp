#include "MapViewportWidget.h"
#include "TileComposer.h"
#include <QDateTime>
#include <QImage>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QRadialGradient>
#include <algorithm>

namespace {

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

QSize MapViewportWidget::visibleTileSpan() const {
    const GridMetrics m = computeGridMetrics();
    return QSize(m.viewCols, m.viewRows);
}

MapViewportWidget::GridMetrics MapViewportWidget::computeGridMetrics() const {
    GridMetrics m;
    const int availW = qMax(100, width() - FRAME_PAD * 2);
    const int availH = qMax(100, height() - FRAME_PAD * 2);
    const int minW = MIN_VIEW_COLS * TileAtlas::TILE_SIZE;
    const int minH = MIN_VIEW_ROWS * TileAtlas::TILE_SIZE;
    if (availW < minW || availH < minH) {
        const int fit = qMin(availW / MIN_VIEW_COLS, availH / MIN_VIEW_ROWS);
        m.tileSize = qBound(28, fit, TileAtlas::TILE_SIZE);
        m.viewCols = MIN_VIEW_COLS;
        m.viewRows = MIN_VIEW_ROWS;
    } else {
        // Keep tiles at native 48px and expand the visible map range as the window grows.
        m.tileSize = TileAtlas::TILE_SIZE;
        m.viewCols = qMax(MIN_VIEW_COLS, availW / m.tileSize);
        if (m.viewCols > MIN_VIEW_COLS && (m.viewCols % 2) == 0) --m.viewCols;
        m.viewRows = qMax(MIN_VIEW_ROWS, availH / m.tileSize);
        if (m.viewRows > MIN_VIEW_ROWS && (m.viewRows % 2) == 0) --m.viewRows;
    }
    m.gridW = m.tileSize * m.viewCols;
    m.gridH = m.tileSize * m.viewRows;
    m.originX = (width() - m.gridW) / 2;
    m.originY = (height() - m.gridH) / 2;
    m.startX = m_engine ? (m_engine->playerX() - m.viewCols / 2) : 0;
    m.startY = m_engine ? (m_engine->playerY() - m.viewRows / 2) : 0;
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
    if (!m.mapRect.contains(pos) || col < 0 || col >= m.viewCols || row < 0 || row >= m.viewRows) {
        return QPoint(-1, -1);
    }
    return QPoint(m.startX + col, m.startY + row);
}

QPoint MapViewportWidget::pickTile(const QPoint& pos) const {
    const QPoint base = screenToTile(pos);
    if (!m_engine || !m_atlas) return base;
    const MapZone& zone = m_engine->currentZone();
    if (!zone.inBounds(base.x(), base.y())) return base;
    auto isMechanism = [](TileType t) {
        return isTileInteractive(t) || t == TileType::PortcullisClosed || t == TileType::PortcullisOpen;
    };

    // 指到的格子本身有人、道具或機關時，以它為準
    if (base == QPoint(m_engine->playerX(), m_engine->playerY())) return base;
    if (m_engine->isTileVisible(base.x(), base.y()) &&
        (m_engine->npcAt(base.x(), base.y()) || m_engine->monsterAt(base.x(), base.y()) ||
         m_engine->mapItemAt(base.x(), base.y()) || isMechanism(zone.tileAt(base.x(), base.y())))) {
        return base;
    }

    // 高物往左上方延伸，所以只需檢查東側與南側。由前往後找第一個畫在這個像素上的圖塊。
    const GridMetrics gm = computeGridMetrics();
    const double scale = double(gm.tileSize) / TileAtlas::TILE_SIZE;
    auto isKnown = [&](int tx, int ty) {
        return zone.inBounds(tx, ty) && (m_engine->isTileVisible(tx, ty) || zone.isExplored(tx, ty));
    };
    for (int ty = base.y() + 2; ty >= base.y(); --ty) {
        for (int tx = base.x() + 1; tx >= base.x(); --tx) {
            if (!isKnown(tx, ty)) continue;
            const QPointF local = QPointF(pos - tileRect(tx, ty, gm).topLeft()) / scale;
            for (const TilePlacement& t : TileComposer::compose(zone, tx, ty, isKnown)) {
                if (t.layer < TileLayer::Standing || !m_atlas->covers(t.id, local - t.offset())) continue;
                return isMechanism(zone.tileAt(tx, ty)) ? QPoint(tx, ty) : base;
            }
        }
    }
    return base;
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
    p.setRenderHint(QPainter::SmoothPixmapTransform);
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
    const int tileAnim = (m_animTick / 2) % 4;
    const double scale = double(tileSize) / TileAtlas::TILE_SIZE;
    const int px = m_engine->playerX();
    const int py = m_engine->playerY();

    // 移動後播放一輪步行動畫，靜止時站好
    const QPoint here(px, py);
    if (here != m_lastPlayerTile) {
        if (m_lastPlayerTile.x() >= 0) m_walkUntilTick = m_animTick + 4;
        m_lastPlayerTile = here;
    }
    const int walkFrame = m_animTick < m_walkUntilTick ? (m_animTick & 3) : 0;

    drawCarvedStoneFrame(p, mapRect);

    p.save();
    p.setClipRect(mapRect);

    auto isKnown = [&](int tx, int ty) {
        return zone.inBounds(tx, ty) && (m_engine->isTileVisible(tx, ty) || zone.isExplored(tx, ty));
    };

    // 每格的「編號 + 階層」清單。高物會越過格線，所以視窗外圍多取幾格。
    struct CellTiles {
        int tx, ty;
        bool visible;
        QVector<TilePlacement> tiles;
    };
    QVector<CellTiles> cells;
    cells.reserve((gm.viewCols + 3) * (gm.viewRows + 4));
    for (int ty = startY - 1; ty < startY + gm.viewRows + 3; ++ty) {
        for (int tx = startX - 1; tx < startX + gm.viewCols + 2; ++tx) {
            if (!isKnown(tx, ty)) continue;
            cells.append({tx, ty, m_engine->isTileVisible(tx, ty), TileComposer::compose(zone, tx, ty, isKnown)});
        }
    }

    // 1. 貼地階層。未探索的格子完全不畫，只留底色。
    p.fillRect(mapRect, QColor(8, 7, 12));
    for (const CellTiles& c : cells) {
        const QRect r = tileRect(c.tx, c.ty, gm);
        for (const TilePlacement& t : c.tiles) {
            if (t.layer > TileLayer::Flat) continue;
            const int frame = t.frame < 0 ? tileAnim : t.frame;
            if (t.clip.isNull()) {
                m_atlas->draw(p, t.id, frame, r.topLeft(), scale, !c.visible);
                continue;
            }
            const QPoint a(r.left() + qRound(t.clip.left() * scale), r.top() + qRound(t.clip.top() * scale));
            const QPoint b(r.left() + qRound((t.clip.left() + t.clip.width()) * scale),
                           r.top() + qRound((t.clip.top() + t.clip.height()) * scale));
            p.save();
            p.setClipRect(QRect(a, QSize(b.x() - a.x(), b.y() - a.y())), Qt::IntersectClip);
            m_atlas->draw(p, t.id, frame, r.topLeft(), scale, !m_engine->isTileVisible(t.source.x(), t.source.y()));
            p.restore();
        }
    }

    // 2. 地面投影。先合成同一張遮罩再疊上，重疊處才不會加倍變黑。
    QImage shadowMask(mapRect.size(), QImage::Format_ARGB32_Premultiplied);
    shadowMask.fill(Qt::transparent);
    {
        QPainter sp(&shadowMask);
        sp.translate(-mapRect.topLeft());
        for (const CellTiles& c : cells) {
            for (const TilePlacement& t : c.tiles) {
                if (t.layer >= TileLayer::Standing && !t.onTable) {
                    m_atlas->draw(sp, t.id | TileIds::ShadowFlag, 0,
                                  tileRect(c.tx, c.ty, gm).topLeft() + t.shadowOffset() * scale, scale);
                }
            }
        }
        // 投影不可落在未探索的格子上
        sp.setCompositionMode(QPainter::CompositionMode_Clear);
        for (int row = 0; row < gm.viewRows; ++row) {
            for (int col = 0; col < gm.viewCols; ++col) {
                if (!isKnown(startX + col, startY + row)) sp.fillRect(tileRect(startX + col, startY + row, gm), Qt::transparent);
            }
        }
    }
    p.setOpacity(0.38);
    p.drawImage(mapRect.topLeft(), shadowMask);
    p.setOpacity(1.0);

    // 視野邊緣柔化，只畫在看得到的一側
    const int feather = qMax(4, tileSize / 4);
    for (const CellTiles& c : cells) {
        if (!c.visible) continue;
        const QRect r = tileRect(c.tx, c.ty, gm);
        const int right = r.left() + tileSize, bottom = r.top() + tileSize;
        auto fade = [&](int nx, int ny, const QRect& er, const QPoint& from, const QPoint& to) {
            if (!zone.inBounds(nx, ny) || isKnown(nx, ny)) return;
            QLinearGradient g(from, to);
            g.setColorAt(0.0, QColor(8, 7, 12, 170));
            g.setColorAt(1.0, QColor(8, 7, 12, 0));
            p.fillRect(er, g);
        };
        fade(c.tx, c.ty - 1, QRect(r.left(), r.top(), tileSize, feather), r.topLeft(), QPoint(r.left(), r.top() + feather));
        fade(c.tx, c.ty + 1, QRect(r.left(), bottom - feather, tileSize, feather), QPoint(r.left(), bottom), QPoint(r.left(), bottom - feather));
        fade(c.tx - 1, c.ty, QRect(r.left(), r.top(), feather, tileSize), r.topLeft(), QPoint(r.left() + feather, r.top()));
        fade(c.tx + 1, c.ty, QRect(right - feather, r.top(), feather, tileSize), QPoint(right, r.top()), QPoint(right - feather, r.top()));
    }

    const QVector<Character>& party = m_engine->party();
    const QVector<QPoint> trail = m_engine->partyTrail();

    auto actorBody = [&](const QRect& r) {
        return QRect(r.left() + qRound(11 * scale), r.top() - qRound(7 * scale), qRound(26 * scale), qRound(46 * scale));
    };

    // 需要保持可見的目標。order 是所在格的繪製順序，只有排在後面的高物才可能擋住它。
    struct Subject {
        QRect rect;
        int order;
    };
    QVector<Subject> subjects;
    for (int i = 0; i < cells.size(); ++i) {
        const CellTiles& c = cells[i];
        const QRect r = tileRect(c.tx, c.ty, gm);
        const QPoint at(c.tx, c.ty);
        bool actor = at == here;
        for (int k = 1; k < qMin(party.size(), trail.size()); ++k) actor |= party[k].hp > 0 && trail[k] == at;
        if (c.visible) {
            for (const NPC& n : zone.npcs) actor |= n.visible && QPoint(n.x, n.y) == at;
            for (const Monster& m : zone.monsters) actor |= m.alive && QPoint(m.x, m.y) == at;
        }
        if (actor) subjects.append({actorBody(r), i});
        if (!c.visible) continue;
        bool item = isTileInteractive(zone.tileAt(c.tx, c.ty)) && !TileComposer::isWallLike(zone.tileAt(c.tx, c.ty));
        for (const MapItem& mi : zone.items) item |= !mi.picked && QPoint(mi.x, mi.y) == at;
        if (item) {
            const int inset = qRound(12 * scale);
            subjects.append({r.adjusted(inset, inset, -inset, -inset), i});
        }
    }
    // 堆疊的上層若遮住目標三成以上就淡化；最下面一節永遠實心，保住前後關係。
    auto hidesSubject = [&](const TilePlacement& t, const QPointF& at, int order) {
        if (t.lift == 0 || t.onTable) return false;
        const TileAtlas::Tile* img = m_atlas->tile(t.id, 0);
        if (!img) return false;
        const QRect area = QRectF(at + QPointF(img->origin) * scale, img->logicalSize() * scale).toRect();
        for (const Subject& s : subjects) {
            if (s.order > order || (s.order == order && !t.front)) continue;
            const QRect hit = area & s.rect;
            if (hit.width() * hit.height() * 10 > s.rect.width() * s.rect.height() * 3) return true;
        }
        return false;
    };

    // 回傳角色身體的概略範圍，供血條與標記定位
    auto drawActor = [&](const QRect& r, const QString& sprite, Direction facing, int frame, bool dim = false) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 90));
        p.drawEllipse(QRectF(r.left() + 12 * scale, r.top() + 31 * scale, 25 * scale, 10 * scale));
        m_atlas->draw(p, TileIds::actorId(sprite, facing), frame, r.topLeft(), scale, dim);
        return actorBody(r);
    };

    // 3. 有高度的階層：由北到南、由西到東，後畫的遮住先畫的。
    // 順序只看接地的那一格：同一物件疊得再高，每一節都跟著底部排序。
    for (int order = 0; order < cells.size(); ++order) {
        const CellTiles& c = cells[order];
        const int tx = c.tx, ty = c.ty;
        const QRect r = tileRect(tx, ty, gm);
        auto drawStanding = [&](bool front) {
            for (const TilePlacement& t : c.tiles) {
                if (t.layer < TileLayer::Standing || t.front != front) continue;
                const QPointF at = QPointF(r.topLeft()) + t.offset() * scale;
                if (hidesSubject(t, at, order)) p.setOpacity(0.35);
                m_atlas->draw(p, t.id, t.frame < 0 ? tileAnim : t.frame, at, scale, !c.visible);
                p.setOpacity(1.0);
            }
        };
        // 隊員走在隊長後面，轉過牆角時可能暫時不在視線內，仍要畫出來
        auto drawFollowers = [&]() {
            for (int i = qMin(party.size() - 1, trail.size() - 1); i >= 1; --i) {
                if (party[i].hp <= 0 || trail[i] != QPoint(tx, ty) || trail[i] == here) continue;
                const QPoint ahead = trail[i - 1]; // 面向前一位隊友的位置
                drawActor(r, party[i].spriteId, directionTo(tx, ty, ahead.x(), ahead.y()), walkFrame, !c.visible);
            }
        };
        drawStanding(false);
        if (!c.visible) {
            drawFollowers();
            drawStanding(true);
            continue;
        }

        for (const MapItem& mi : zone.items) {
            if (mi.picked || mi.x != tx || mi.y != ty || !m_engine->itemDb().contains(mi.itemId)) continue;
            const QPixmap icon = m_atlas->itemIcon(m_engine->itemDb().value(mi.itemId).iconId);
            const int lift = TileComposer::liftAt(zone, tx, ty);
            const QPointF at = r.topLeft() + (QPointF(12, 16) + TileIds::heightOffset(lift)) * scale;
            const QRectF dest(at, QSizeF(icon.size()) * scale);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, 80));
            p.drawEllipse(QRectF(dest.left() + 3 * scale, dest.bottom() - 5 * scale, dest.width() - 4 * scale, 7 * scale));
            p.drawPixmap(dest, icon, QRectF(icon.rect()));
        }

        for (const NPC& npc : zone.npcs) {
            if (!npc.visible || npc.x != tx || npc.y != ty) continue;
            QRect body = r;
            if (npc.spriteId == QStringLiteral("marta_in_bed")) {
                m_atlas->draw(p, TileIds::MartaInBed, 0, r.topLeft(), scale);
            } else {
                body = drawActor(r, npc.spriteId, npc.facing, 0);
            }
            if (!npc.shopItemIds.isEmpty()) {
                p.fillRect(QRect(body.right() - 4, body.top() + 2, 4, 4), QColor(248, 206, 82));
            } else if (!npc.specialTrigger.isEmpty()) {
                p.fillRect(QRect(body.right() - 4, body.top() + 2, 4, 4), QColor(112, 226, 255));
            }
        }

        for (const Monster& m : zone.monsters) {
            if (!m.alive || m.x != tx || m.y != ty) continue;
            const QRect body = drawActor(r, m.spriteId, m.facing, tileAnim);
            if (m.stunTurns > 0) {
                p.setPen(QPen(QColor(126, 226, 255), 2));
                p.setBrush(Qt::NoBrush);
                p.drawRect(body.adjusted(2, 2, -2, -2));
            }
            const int bw = body.width();
            const int bx = body.left();
            const int by = qMax(originY + 2, body.top() - 5);
            p.fillRect(bx - 1, by - 1, bw + 2, 5, QColor(28, 18, 12));
            p.fillRect(bx, by, bw, 3, QColor(62, 16, 16));
            const double ratio = (m.maxHp > 0) ? (static_cast<double>(m.hp) / m.maxHp) : 0.0;
            p.fillRect(bx, by, static_cast<int>(bw * ratio), 3, m.bossTag.isEmpty() ? QColor(222, 58, 58) : QColor(246, 186, 56));
        }

        drawFollowers();

        if (tx == px && ty == py) {
            const QString leader = party.isEmpty() ? QStringLiteral("rowan") : party[0].spriteId;
            const QRect body = drawActor(r, leader, m_engine->playerFacing(), walkFrame);
            if (m_engine->combatMode()) {
                p.setPen(QPen(QColor(238, 78, 68, 215), 2));
                p.setBrush(Qt::NoBrush);
                p.drawRect(body.adjusted(1, 1, -1, -1));
            }
        }
        drawStanding(true); // 比人物更靠近鏡頭的門柱
    }

    // 4. 光照：以相乘套用，黑暗中的未探索區域不會被光暈染亮。
    // 光源之間取最大值，成群的燈火不會比單一光源更亮。
    const double dl = m_engine->daylightFactor();
    if (dl < 0.94) {
        const double k = (0.94 - dl) / 0.94;
        const QColor ambient = zone.isDungeon ? QColor(126, 124, 154)
                                              : QColor(qRound(255 - 165 * k), qRound(255 - 150 * k), qRound(255 - 95 * k));
        const double flicker = (m_animTick % 2 == 0) ? 1.0 : 1.03;
        QImage lightMap((mapRect.width() + 1) / 2, (mapRect.height() + 1) / 2, QImage::Format_RGB32);
        lightMap.fill(Qt::black);
        QPainter lp(&lightMap);
        lp.scale(0.5, 0.5);
        lp.translate(-mapRect.topLeft());
        auto addLight = [&](const QPointF& at, double radius, const QColor& color, int level) {
            QRadialGradient g(at, radius);
            g.setColorAt(0.0, scaledColor(color, level));
            g.setColorAt(0.55, scaledColor(color, level * 2 / 5));
            g.setColorAt(1.0, Qt::black);
            lp.fillRect(QRectF(at.x() - radius, at.y() - radius, radius * 2, radius * 2), g);
        };
        lp.setCompositionMode(QPainter::CompositionMode_Lighten);
        for (const CellTiles& c : cells) {
            if (!c.visible) continue;
            const QPointF at = tileRect(c.tx, c.ty, gm).center();
            const TileType t = zone.tileAt(c.tx, c.ty);
            if (isTileLightSource(t)) addLight(at, tileSize * 2.8 * flicker, lightColorForTile(t), 120);
        }
        for (const MapObject& obj : zone.objects) {
            if (obj.emitsLight && m_engine->isTileVisible(obj.x, obj.y)) {
                addLight(tileRect(obj.x, obj.y, gm).center(), tileSize * 2.8 * flicker, obj.lightColor, 120);
            }
        }
        lp.setCompositionMode(QPainter::CompositionMode_Plus);
        addLight(tileRect(px, py, gm).center(), tileSize * m_engine->currentLightRadius() * 0.9 * flicker,
                 QColor(255, 206, 140), m_engine->torchTurns() > 0 ? 110 : 50);
        lp.fillRect(mapRect, ambient);
        lp.end();
        p.setCompositionMode(QPainter::CompositionMode_Multiply);
        p.drawImage(QRect(mapRect.topLeft(), lightMap.size() * 2), lightMap);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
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
    QPoint t = pickTile(event->pos());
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
    QPoint t = pickTile(event->pos());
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
