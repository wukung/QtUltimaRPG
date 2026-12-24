#include "MapViewportWidget.h"
#include <QDateTime>
#include <QMouseEvent>
#include <QPainter>
#include <QRadialGradient>

MapViewportWidget::MapViewportWidget(GameEngine* engine, TileAtlas* atlas, QWidget* parent)
    : QWidget(parent), m_engine(engine), m_atlas(atlas) {
    setMouseTracking(true);
    setMinimumSize(520, 440);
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

QRect MapViewportWidget::tileRect(int tx, int ty) const {
    const int tileSize = qMax(24, qMin(width() / VIEW_COLS, height() / VIEW_ROWS));
    const int gridW = tileSize * VIEW_COLS;
    const int gridH = tileSize * VIEW_ROWS;
    const int originX = (width() - gridW) / 2;
    const int originY = (height() - gridH) / 2;

    const int startX = m_engine->playerX() - VIEW_COLS / 2;
    const int startY = m_engine->playerY() - VIEW_ROWS / 2;
    const int col = tx - startX;
    const int row = ty - startY;
    return QRect(originX + col * tileSize, originY + row * tileSize, tileSize, tileSize);
}

QPoint MapViewportWidget::screenToTile(const QPoint& pos) const {
    const int tileSize = qMax(24, qMin(width() / VIEW_COLS, height() / VIEW_ROWS));
    const int gridW = tileSize * VIEW_COLS;
    const int gridH = tileSize * VIEW_ROWS;
    const int originX = (width() - gridW) / 2;
    const int originY = (height() - gridH) / 2;

    int col = (pos.x() - originX) / tileSize;
    int row = (pos.y() - originY) / tileSize;
    if (pos.x() < originX || pos.y() < originY || col < 0 || col >= VIEW_COLS || row < 0 || row >= VIEW_ROWS) {
        return QPoint(-1, -1);
    }
    int tx = m_engine->playerX() - VIEW_COLS / 2 + col;
    int ty = m_engine->playerY() - VIEW_ROWS / 2 + row;
    return QPoint(tx, ty);
}

void MapViewportWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.fillRect(rect(), QColor(14, 11, 9));

    if (!m_engine || !m_atlas) return;
    const MapZone& zone = m_engine->currentZone();

    const int tileSize = qMax(24, qMin(width() / VIEW_COLS, height() / VIEW_ROWS));
    const int gridW = tileSize * VIEW_COLS;
    const int gridH = tileSize * VIEW_ROWS;
    const int originX = (width() - gridW) / 2;
    const int originY = (height() - gridH) / 2;

    const int startX = m_engine->playerX() - VIEW_COLS / 2;
    const int startY = m_engine->playerY() - VIEW_ROWS / 2;
    const int tileAnim = (m_animTick / 3) % 4;
    const int spriteAnim = (m_animTick / 4) % 2;

    // Frame border
    p.setPen(QPen(QColor(186, 140, 56), 3));
    p.drawRect(originX - 2, originY - 2, gridW + 3, gridH + 3);

    p.save();
    p.setClipRect(originX, originY, gridW, gridH);

    // 1. Base tiles + oblique shadows
    for (int row = 0; row < VIEW_ROWS; ++row) {
        for (int col = 0; col < VIEW_COLS; ++col) {
            int tx = startX + col;
            int ty = startY + row;
            QRect r(originX + col * tileSize, originY + row * tileSize, tileSize, tileSize);

            if (!zone.inBounds(tx, ty)) {
                p.fillRect(r, zone.isDungeon ? QColor(12, 10, 14) : QColor(16, 44, 88));
                continue;
            }

            TileType t = zone.tileAt(tx, ty);
            p.drawPixmap(r, m_atlas->tilePixmap(t, tileAnim));

            // 3/4 oblique ground shadow south of walls/trees/statues
            if (isTileWalkable(t) && ty > 0 && castsShadow(zone.tileAt(tx, ty - 1))) {
                p.fillRect(QRect(r.left(), r.top(), r.width(), qMax(4, r.height() / 5)), QColor(0, 0, 0, 68));
            }
        }
    }

    // 2. Ground items
    for (const MapItem& mi : zone.items) {
        if (mi.picked || !m_engine->isTileVisible(mi.x, mi.y)) continue;
        QRect r = tileRect(mi.x, mi.y);
        if (m_engine->itemDb().contains(mi.itemId)) {
            QPixmap icon = m_atlas->itemIcon(m_engine->itemDb().value(mi.itemId).iconId);
            QRect ir = r.adjusted(tileSize / 5, tileSize / 5, -tileSize / 5, -tileSize / 5);
            p.drawPixmap(ir, icon);
        }
    }

    // 3. NPCs
    for (const NPC& npc : zone.npcs) {
        if (!npc.visible || !m_engine->isTileVisible(npc.x, npc.y)) continue;
        QRect r = tileRect(npc.x, npc.y);
        p.drawPixmap(r, m_atlas->spritePixmap(npc.spriteId, spriteAnim));
        // Subtle indicator dot if merchant or quest npc
        if (!npc.shopItemIds.isEmpty()) {
            p.setBrush(QColor(246, 206, 86));
            p.setPen(QColor(68, 44, 16));
            p.drawEllipse(r.right() - 9, r.top() + 2, 7, 7);
        } else if (!npc.specialTrigger.isEmpty()) {
            p.setBrush(QColor(112, 226, 255));
            p.setPen(QColor(24, 52, 82));
            p.drawEllipse(r.right() - 9, r.top() + 2, 7, 7);
        }
    }

    // 4. Monsters with miniature HP bars
    for (const Monster& m : zone.monsters) {
        if (!m.alive || !m_engine->isTileVisible(m.x, m.y)) continue;
        QRect r = tileRect(m.x, m.y);
        p.drawPixmap(r, m_atlas->spritePixmap(m.spriteId, spriteAnim));
        if (m.stunTurns > 0) {
            p.setPen(QPen(QColor(126, 226, 255), 2));
            p.drawEllipse(r.adjusted(4, 2, -4, -tileSize + 10));
        }
        // HP bar
        int bw = tileSize - 6;
        int bx = r.left() + 3;
        int by = r.top() - 1;
        if (by < originY + 2) by = r.top() + 2;
        p.fillRect(bx, by, bw, 4, QColor(32, 12, 12));
        double ratio = (m.maxHp > 0) ? (static_cast<double>(m.hp) / m.maxHp) : 0.0;
        p.fillRect(bx, by, static_cast<int>(bw * ratio), 4, m.bossTag.isEmpty() ? QColor(218, 56, 56) : QColor(246, 178, 52));
    }

    // 5. Party followers (subtle Ultima trail behind leader)
    const QVector<Character>& party = m_engine->party();
    const QVector<QPoint> trail = m_engine->partyTrail();
    for (int i = qMin(party.size() - 1, trail.size() - 1); i >= 1; --i) {
        if (party[i].hp <= 0) continue;
        QPoint pt = trail[i];
        if (pt == QPoint(m_engine->playerX(), m_engine->playerY())) continue;
        QRect r = tileRect(pt.x(), pt.y());
        p.drawPixmap(r, m_atlas->spritePixmap(party[i].spriteId, spriteAnim));
    }

    // 6. Player / Party leader
    QRect playerRect = tileRect(m_engine->playerX(), m_engine->playerY());
    QString leaderSprite = party.isEmpty() ? QStringLiteral("rowan") : party[0].spriteId;
    if (m_engine->combatMode()) {
        p.setPen(QPen(QColor(238, 78, 68, 210), 2));
        p.setBrush(Qt::NoBrush);
        p.drawRect(playerRect.adjusted(2, 2, -2, -2));
    }
    p.drawPixmap(playerRect, m_atlas->spritePixmap(leaderSprite, spriteAnim));

    // 7. Ambient day/night tint + warm torchlight glow
    double dl = m_engine->daylightFactor();
    if (dl < 0.92) {
        int darkness = static_cast<int>((1.0 - dl) * (zone.isDungeon ? 190 : 145));
        QColor tint = zone.isDungeon ? QColor(12, 10, 22, darkness) : QColor(18, 24, 52, darkness);
        p.fillRect(originX, originY, gridW, gridH, tint);

        // Warm radial torch glow on player
        QPointF pc = playerRect.center();
        double rad = tileSize * m_engine->currentLightRadius() * 0.95;
        QRadialGradient grad(pc, rad);
        int warmAlpha = (m_engine->torchTurns() > 0) ? 72 : 34;
        grad.setColorAt(0.0, QColor(255, 200, 108, warmAlpha));
        grad.setColorAt(0.55, QColor(255, 162, 64, warmAlpha / 2));
        grad.setColorAt(1.0, QColor(255, 162, 64, 0));
        p.setCompositionMode(QPainter::CompositionMode_Plus);
        p.fillRect(originX, originY, gridW, gridH, grad);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }

    // 8. LOS Darkness mask (true Ultima VI shadowcasting feel)
    for (int row = 0; row < VIEW_ROWS; ++row) {
        for (int col = 0; col < VIEW_COLS; ++col) {
            int tx = startX + col;
            int ty = startY + row;
            if (!zone.inBounds(tx, ty)) continue;
            if (!m_engine->isTileVisible(tx, ty)) {
                QRect r(originX + col * tileSize, originY + row * tileSize, tileSize, tileSize);
                if (zone.isExplored(tx, ty)) {
                    p.fillRect(r, QColor(8, 7, 10, zone.isDungeon ? 195 : 155));
                } else {
                    p.fillRect(r, QColor(5, 4, 6, 248));
                }
            }
        }
    }

    // 9. Spell effects
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (const SpellEffect& fx : m_engine->spellEffects()) {
        double progress = static_cast<double>(now - fx.createdMs) / qMax(1, fx.durationMs);
        if (progress < 0.0 || progress > 1.0) continue;
        QRect r = tileRect(fx.tileX, fx.tileY);
        QColor c = fx.color;
        c.setAlphaF(1.0 - progress);
        double rad = tileSize * (0.4 + progress * (fx.radiusTiles + 0.5));
        p.setPen(QPen(c, 3.0));
        p.setBrush(QColor(c.red(), c.green(), c.blue(), static_cast<int>(c.alpha() * 0.35)));
        p.drawEllipse(QPointF(r.center()), rad, rad);
    }

    // 10. Floating damage / notification text
    QFont ftFont(QStringLiteral("PingFang TC"), 11, QFont::Bold);
    p.setFont(ftFont);
    for (const FloatingText& ft : m_engine->floatingTexts()) {
        double progress = static_cast<double>(now - ft.createdMs) / qMax(1, ft.durationMs);
        if (progress < 0.0 || progress > 1.0) continue;
        QRect r = tileRect(ft.tileX, ft.tileY);
        int dy = static_cast<int>(progress * 26);
        QColor shadow(12, 8, 6, static_cast<int>((1.0 - progress) * 230));
        QColor fg = ft.color;
        fg.setAlphaF(1.0 - progress);
        QRect tr(r.center().x() - 80, r.top() - dy - 10, 160, 22);
        p.setPen(shadow);
        p.drawText(tr.translated(1, 1), Qt::AlignCenter, ft.text);
        p.setPen(fg);
        p.drawText(tr, Qt::AlignCenter, ft.text);
    }

    // 11. Hover reticle
    if (zone.inBounds(m_hoverTile.x(), m_hoverTile.y())) {
        QRect hr = tileRect(m_hoverTile.x(), m_hoverTile.y());
        QColor rc(238, 198, 92, 220);
        if (m_engine->commandMode() == CommandMode::AttackTarget) rc = QColor(246, 78, 68, 240);
        else if (m_engine->commandMode() == CommandMode::CastTarget) rc = QColor(98, 212, 255, 240);
        else if (m_engine->commandMode() == CommandMode::TalkTarget) rc = QColor(120, 242, 162, 240);
        p.setPen(QPen(rc, 2));
        p.setBrush(Qt::NoBrush);
        p.drawRect(hr.adjusted(1, 1, -2, -2));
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
