#include "GameEngine.h"
#include "WorldData.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>

namespace {

int clampInt(int v, int lo, int hi) {
    return qMax(lo, qMin(hi, v));
}

// Monsters that are not part of WorldData's initial maps but added by story events.
// loadFromFile() uses the same templates to recreate them from a save.
Monster makeSeraphinaDuelMonster() {
    return { QStringLiteral("duel_seraphina"), QStringLiteral("瑟拉菲娜（比武）"), QStringLiteral("seraphina_duel"),
             13, 10, 88, 88, 16, 6, 95, 80, 5, 0, true, true, QStringLiteral("seraphina_duel"),
             QString(), QStringLiteral("手執銀鞭與長劍的鐵冠女爵，這是一場點到為止的切磋！") };
}

Monster makeMistveilAmbusher() {
    return { QStringLiteral("mv_ambush"), QStringLiteral("蝕月埋伏者"), QStringLiteral("cult_acolyte"),
             12, 13, 46, 46, 12, 3, 42, 28, 5, 0, true, true, QString(), QStringLiteral("torch"),
             QStringLiteral("企圖攔截晨星靈藥與萊拉的蝕月教徒！") };
}

// Recruits are defined at a base level. Grow them by the normal level-up rules.
void raiseToLevel(Character& c, int level) {
    while (c.level < level) c.gainXp(c.nextLevelXp - c.xp);
}

QString slotToString(EquipSlot s) {
    switch (s) {
    case EquipSlot::Weapon: return QStringLiteral("weapon");
    case EquipSlot::Shield: return QStringLiteral("shield");
    case EquipSlot::Helm: return QStringLiteral("helm");
    case EquipSlot::Armor: return QStringLiteral("armor");
    case EquipSlot::Accessory: return QStringLiteral("accessory");
    }
    return QStringLiteral("weapon");
}

EquipSlot stringToSlot(const QString& s) {
    if (s == QStringLiteral("shield")) return EquipSlot::Shield;
    if (s == QStringLiteral("helm")) return EquipSlot::Helm;
    if (s == QStringLiteral("armor")) return EquipSlot::Armor;
    if (s == QStringLiteral("accessory")) return EquipSlot::Accessory;
    return EquipSlot::Weapon;
}

} // namespace

GameEngine::GameEngine(QObject* parent) : QObject(parent) {
    m_itemDb = WorldData::createItems();
    m_spellDb = WorldData::createSpells();
    newGame();
}

void GameEngine::newGame() {
    endDialogue();
    m_zones = WorldData::createWorldMaps();
    m_party = WorldData::createInitialParty();
    m_quests = WorldData::createInitialQuests();
    m_flags.clear();
    m_inventory.clear();
    m_inventory[QStringLiteral("healing_potion")] = 3;
    m_inventory[QStringLiteral("mana_potion")] = 2;
    m_inventory[QStringLiteral("torch")] = 2;

    m_currentZoneId = QStringLiteral("harborwatch");
    m_playerX = 13;
    m_playerY = 7;
    m_facing = Direction::South;
    m_partyTrail = { QPoint(13, 7) };
    m_gold = 120;
    m_gameMinutes = 8 * 60 + 30;
    m_torchTurns = 25;
    m_combatMode = false;
    m_commandMode = CommandMode::Explore;
    m_activePartyIndex = 0;
    m_selectedSpell = SpellId::GaleStep;
    m_gameWon = false;
    m_partyDefeated = false;
    m_floatingTexts.clear();
    m_spellEffects.clear();

    computeVisibility();
    emit zoneChanged(currentZone().name, currentZone().subtitle);
    logStyled(QStringLiteral("═══ 《星劍奇譚：妖靈血脈》 ═══"), QStringLiteral("#7a2a1e"));
    logStyled(QStringLiteral("海風拂過望港村的鹽燈旅店。瑪塔姨媽昨夜突染寒疾，旅店北牆旁藏著一壺「龍焰麥酒」，廣場上的醉劍聖奧爾多斯正嗜酒如命……"), QStringLiteral("#2d1d10"));
    logStyled(QStringLiteral("提示：以 WASD / 方向鍵移動，滑鼠左鍵互動或點擊 NPC，右鍵直接觀察。"), QStringLiteral("#4c3e2a"));
    emit stateChanged();
}

const MapZone& GameEngine::currentZone() const {
    auto it = m_zones.constFind(m_currentZoneId);
    if (it != m_zones.constEnd()) return *it;
    return m_zones.first();
}

MapZone& GameEngine::currentZoneMutable() {
    return m_zones[m_currentZoneId];
}

void GameEngine::logStyled(const QString& text, const QString& colorHex) {
    emit logMessage(QStringLiteral("<span style='color:%1;'>%2</span>").arg(colorHex, text));
}

void GameEngine::spawnFloating(int tx, int ty, const QString& text, const QColor& color) {
    FloatingText ft;
    ft.tileX = tx;
    ft.tileY = ty;
    ft.text = text;
    ft.color = color;
    ft.createdMs = QDateTime::currentMSecsSinceEpoch();
    ft.durationMs = 1100;
    m_floatingTexts.append(ft);
    emit floatingTextSpawned(ft);
}

void GameEngine::spawnSpellFx(int tx, int ty, const QColor& color, int radius) {
    SpellEffect fx;
    fx.tileX = tx;
    fx.tileY = ty;
    fx.color = color;
    fx.radiusTiles = radius;
    fx.createdMs = QDateTime::currentMSecsSinceEpoch();
    fx.durationMs = 460;
    m_spellEffects.append(fx);
    emit spellEffectSpawned(fx);
}

void GameEngine::pruneVisualEffects() {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (int i = m_floatingTexts.size() - 1; i >= 0; --i) {
        if (now - m_floatingTexts[i].createdMs > m_floatingTexts[i].durationMs) {
            m_floatingTexts.removeAt(i);
        }
    }
    for (int i = m_spellEffects.size() - 1; i >= 0; --i) {
        if (now - m_spellEffects[i].createdMs > m_spellEffects[i].durationMs) {
            m_spellEffects.removeAt(i);
        }
    }
}

double GameEngine::daylightFactor() const {
    if (currentZone().isDungeon) return 0.18;
    int minuteOfDay = ((m_gameMinutes % 1440) + 1440) % 1440;
    double hour = minuteOfDay / 60.0;
    // Peak noon at 12:00, darkest midnight at 0:00
    double val = 0.5 + 0.5 * std::cos((hour - 12.0) * M_PI / 12.0);
    return 0.28 + 0.72 * val;
}

int GameEngine::currentLightRadius() const {
    const MapZone& z = currentZone();
    if (z.isDungeon) {
        return (m_torchTurns > 0) ? 6 : 3;
    }
    double dl = daylightFactor();
    if (dl > 0.65) return z.baseLightRadius;
    return (m_torchTurns > 0) ? qMax(6, z.baseLightRadius - 1) : 4;
}

QString GameEngine::timeOfDayString() const {
    int minuteOfDay = ((m_gameMinutes % 1440) + 1440) % 1440;
    int h = minuteOfDay / 60;
    int m = minuteOfDay % 60;
    QString phase;
    if (h >= 5 && h < 8) phase = QStringLiteral("黎明");
    else if (h >= 8 && h < 12) phase = QStringLiteral("上午");
    else if (h >= 12 && h < 17) phase = QStringLiteral("午後");
    else if (h >= 17 && h < 20) phase = QStringLiteral("黃昏");
    else phase = QStringLiteral("黑夜");
    return QStringLiteral("%1 %2:%3")
        .arg(phase)
        .arg(h, 2, 10, QLatin1Char('0'))
        .arg(m, 2, 10, QLatin1Char('0'));
}

bool GameEngine::hasLineOfSight(int x0, int y0, int x1, int y1) const {
    const MapZone& z = currentZone();
    int dx = qAbs(x1 - x0);
    int dy = qAbs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    int x = x0;
    int y = y0;
    while (!(x == x1 && y == y1)) {
        if (!(x == x0 && y == y0) && isTileOpaque(z.tileAt(x, y))) {
            return false;
        }
        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x += sx; }
        if (e2 < dx) { err += dx; y += sy; }
    }
    return true;
}

// Whether actions can pass between two tiles. Unlike sight, they are also stopped by
// barriers and gates that can be seen through, and by corners where two walls meet.
bool GameEngine::isPathClear(int x0, int y0, int x1, int y1) const {
    const MapZone& z = currentZone();
    auto blocks = [&z](int x, int y) {
        const TileType t = z.tileAt(x, y);
        return isTileOpaque(t) || t == TileType::MistBarrier || t == TileType::PortcullisClosed;
    };
    const int dx = qAbs(x1 - x0);
    const int dy = qAbs(y1 - y0);
    const int sx = (x0 < x1) ? 1 : -1;
    const int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;
    int x = x0;
    int y = y0;
    while (!(x == x1 && y == y1)) {
        const int fromX = x;
        const int fromY = y;
        const int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x += sx; }
        if (e2 < dx) { err += dx; y += sy; }
        if (x != fromX && y != fromY && blocks(x, fromY) && blocks(fromX, y)) return false;
        // The target itself may be a door, barrier or gate.
        if (!(x == x1 && y == y1) && blocks(x, y)) return false;
    }
    return true;
}

bool GameEngine::canPlayerReach(int tx, int ty) const {
    // The two directions may pass different tiles. One clear path is enough.
    return isPathClear(m_playerX, m_playerY, tx, ty) || isPathClear(tx, ty, m_playerX, m_playerY);
}

void GameEngine::computeVisibility() {
    MapZone& z = currentZoneMutable();
    m_visibility.fill(false, z.width * z.height);
    const int radius = currentLightRadius();

    for (int y = qMax(0, m_playerY - radius); y <= qMin(z.height - 1, m_playerY + radius); ++y) {
        for (int x = qMax(0, m_playerX - radius); x <= qMin(z.width - 1, m_playerX + radius); ++x) {
            int dx = x - m_playerX;
            int dy = y - m_playerY;
            if (dx * dx + dy * dy <= radius * radius) {
                if (hasLineOfSight(m_playerX, m_playerY, x, y)) {
                    m_visibility[y * z.width + x] = true;
                    z.setExplored(x, y, true);
                }
            }
        }
    }

    // Also allow light-source tiles and lit MapObjects within 10 tiles to softly reveal
    // adjacent tiles, but only those the player has a clear line of sight to
    auto revealAround = [&](int x, int y) {
        for (int ny = qMax(0, y - 2); ny <= qMin(z.height - 1, y + 2); ++ny) {
            for (int nx = qMax(0, x - 2); nx <= qMin(z.width - 1, x + 2); ++nx) {
                if ((nx - x) * (nx - x) + (ny - y) * (ny - y) <= 5
                    && hasLineOfSight(m_playerX, m_playerY, nx, ny)) {
                    m_visibility[ny * z.width + nx] = true;
                    z.setExplored(nx, ny, true);
                }
            }
        }
    };
    for (int y = qMax(0, m_playerY - 10); y <= qMin(z.height - 1, m_playerY + 10); ++y) {
        for (int x = qMax(0, m_playerX - 10); x <= qMin(z.width - 1, m_playerX + 10); ++x) {
            if (isTileLightSource(z.tileAt(x, y))) {
                revealAround(x, y);
            }
        }
    }
    for (const MapObject& obj : z.objects) {
        if (obj.emitsLight && qAbs(obj.x - m_playerX) <= 10 && qAbs(obj.y - m_playerY) <= 10) {
            revealAround(obj.x, obj.y);
        }
    }
}

bool GameEngine::isTileVisible(int x, int y) const {
    const MapZone& z = currentZone();
    if (!z.inBounds(x, y)) return false;
    int idx = y * z.width + x;
    return idx >= 0 && idx < m_visibility.size() && m_visibility[idx];
}

void GameEngine::setCommandMode(CommandMode mode) {
    m_commandMode = mode;
    emit stateChanged();
}

void GameEngine::setCombatMode(bool enabled) {
    m_combatMode = enabled;
    logStyled(enabled ? QStringLiteral("進入【戰鬥模式】：方向鍵撞擊敵人將直接揮劍攻擊。")
                      : QStringLiteral("切換回【自由探索模式】。"),
              enabled ? QStringLiteral("#912323") : QStringLiteral("#2c5a37"));
    emit stateChanged();
}

void GameEngine::toggleCombatMode() {
    setCombatMode(!m_combatMode);
}

void GameEngine::setActivePartyIndex(int idx) {
    if (idx >= 0 && idx < m_party.size()) {
        m_activePartyIndex = idx;
        if (!m_party[idx].spells.isEmpty() && !m_party[idx].spells.contains(m_selectedSpell)) {
            m_selectedSpell = m_party[idx].spells.first();
        }
        emit stateChanged();
    }
}

void GameEngine::cycleActivePartyMember() {
    if (m_party.isEmpty()) return;
    setActivePartyIndex((m_activePartyIndex + 1) % m_party.size());
}

void GameEngine::selectSpell(SpellId spellId) {
    m_selectedSpell = spellId;
    m_commandMode = CommandMode::CastTarget;
    if (m_spellDb.contains(spellId)) {
        logStyled(QStringLiteral("已準備施展【%1】——請點擊地圖目標（或直接點擊隊伍區域施放治療／範圍技）。")
                      .arg(m_spellDb[spellId].name), QStringLiteral("#205482"));
    }
    emit stateChanged();
}

void GameEngine::advanceTime(int minutes) {
    m_gameMinutes += minutes;
    if (currentZone().isDungeon || daylightFactor() < 0.65) {
        if (m_torchTurns > 0) {
            --m_torchTurns;
            if (m_torchTurns == 0) {
                logStyled(QStringLiteral("手中的火把熄滅了，四周變得昏暗。可於背包點燃新的松脂火把。"), QStringLiteral("#85471c"));
            }
        }
    }
}

bool GameEngine::tryPortal(int x, int y) {
    const Portal* p = portalAt(x, y);
    if (!p) return false;
    if (!p->requiredFlag.isEmpty() && !hasFlag(p->requiredFlag)) {
        logStyled(p->lockedMessage, QStringLiteral("#8f2626"));
        spawnFloating(x, y, QStringLiteral("封印未解"), QColor(255, 160, 120));
        return false;
    }
    if (!m_zones.contains(p->targetZoneId)) return false;

    m_currentZoneId = p->targetZoneId;
    m_playerX = p->targetX;
    m_playerY = p->targetY;
    m_partyTrail = { QPoint(m_playerX, m_playerY) };
    m_commandMode = CommandMode::Explore;
    if (!m_activeNpcId.isEmpty()) {
        endDialogue();
    }
    computeVisibility();
    emit zoneChanged(currentZone().name, currentZone().subtitle);
    logStyled(QStringLiteral("抵達新區域：<b>%1</b>（%2）").arg(currentZone().name, currentZone().subtitle), QStringLiteral("#25537a"));
    if (m_currentZoneId == QStringLiteral("sunken_temple") && !hasFlag(QStringLiteral("pippa_joined"))) {
        logStyled(QStringLiteral("一名翠袍德魯伊少女正在入口處向你揮手！"), QStringLiteral("#2f6b48"));
    }
    emit stateChanged();
    return true;
}

bool GameEngine::movePlayer(Direction dir) {
    if (m_partyDefeated || m_gameWon) return false;
    m_facing = dir;
    int nx = m_playerX;
    int ny = m_playerY;
    if (dir == Direction::North) --ny;
    else if (dir == Direction::South) ++ny;
    else if (dir == Direction::East) ++nx;
    else if (dir == Direction::West) --nx;

    MapZone& z = currentZoneMutable();
    if (!z.inBounds(nx, ny)) return false;

    // Attack monster on bump if combat mode or hostile adjacent bump
    for (Monster& m : z.monsters) {
        if (m.alive && m.x == nx && m.y == ny) {
            if (m_combatMode || m.hostile) {
                attackAtTile(nx, ny);
                return true;
            }
            return false;
        }
    }

    // Talk to NPC on bump when not in combat mode
    if (const NPC* npc = npcAt(nx, ny)) {
        if (!m_combatMode) {
            talkToNpc(npc->id);
            return false;
        }
        logStyled(QStringLiteral("前方站著 %1。").arg(npc->name), QStringLiteral("#5b4631"));
        return false;
    }

    TileType t = z.tileAt(nx, ny);
    // Auto-open closed door on bump
    if (t == TileType::DoorClosed) {
        z.setTile(nx, ny, TileType::DoorOpen);
        logStyled(QStringLiteral("推開了木門。"), QStringLiteral("#4c3e2a"));
        computeVisibility();
        emit stateChanged();
        return true;
    }

    // Portal check even if tile itself is portal or boat-portal
    if (portalAt(nx, ny) && (isTileWalkable(t) || t == TileType::Portal)) {
        return tryPortal(nx, ny);
    }

    if (!isTileWalkable(t)) {
        if (t == TileType::MistBarrier) {
            logStyled(QStringLiteral("濃厚的月霧結界擋住了去路。試著點亮附近的所有月石雕像或七星封印柱！"), QStringLiteral("#3a5f82"));
        } else if (t == TileType::PortcullisClosed) {
            logStyled(QStringLiteral("沉重的鐵閘封鎖了通道，必須扳開洞窟中的機關拉桿。"), QStringLiteral("#6b5239"));
        }
        return false;
    }
    for (const MapObject& obj : z.objects) {
        if (obj.blocksMovement && obj.x == nx && obj.y == ny) {
            return false;
        }
    }

    m_playerX = nx;
    m_playerY = ny;
    m_partyTrail.prepend(QPoint(m_playerX, m_playerY));
    while (m_partyTrail.size() > 5) m_partyTrail.removeLast();

    advanceTime(3);
    computeVisibility();
    processMonsterTurns();
    emit stateChanged();
    return true;
}

void GameEngine::executeCommandAtTile(int tx, int ty) {
    if (m_partyDefeated || m_gameWon) return;
    const MapZone& z = currentZone();
    if (!z.inBounds(tx, ty)) return;

    switch (m_commandMode) {
    case CommandMode::AttackTarget:
        attackAtTile(tx, ty);
        m_commandMode = CommandMode::Explore;
        break;
    case CommandMode::CastTarget:
        castSpellAt(tx, ty);
        m_commandMode = CommandMode::Explore;
        break;
    case CommandMode::TalkTarget:
        talkAtTile(tx, ty);
        m_commandMode = CommandMode::Explore;
        break;
    case CommandMode::LookTarget:
        lookAtTile(tx, ty);
        m_commandMode = CommandMode::Explore;
        break;
    case CommandMode::GetTarget:
        getItemAt(tx, ty);
        m_commandMode = CommandMode::Explore;
        break;
    case CommandMode::UseTarget:
        useTile(tx, ty);
        m_commandMode = CommandMode::Explore;
        break;
    case CommandMode::Explore: {
        int dist = manhattan(m_playerX, m_playerY, tx, ty);
        if (dist <= 1) {
            if (monsterAt(tx, ty)) {
                attackAtTile(tx, ty);
                return;
            }
            if (npcAt(tx, ty)) {
                talkAtTile(tx, ty);
                return;
            }
            if (mapItemAt(tx, ty)) {
                getItemAt(tx, ty);
                return;
            }
            TileType t = z.tileAt(tx, ty);
            if (isTileInteractive(t) || chestAt(tx, ty)) {
                useTile(tx, ty);
                return;
            }
        }
        // Step one tile toward clicked location
        int dx = tx - m_playerX;
        int dy = ty - m_playerY;
        if (dx == 0 && dy == 0) return;
        if (qAbs(dx) >= qAbs(dy)) {
            movePlayer(dx > 0 ? Direction::East : Direction::West);
        } else {
            movePlayer(dy > 0 ? Direction::South : Direction::North);
        }
        return;
    }
    }
    emit stateChanged();
}

void GameEngine::lookAtTile(int tx, int ty) {
    const MapZone& z = currentZone();
    if (!z.inBounds(tx, ty)) return;
    if (const Monster* m = monsterAt(tx, ty)) {
        logStyled(QStringLiteral("【觀察】<b>%1</b>（HP %2/%3）— %4")
                      .arg(m->name).arg(m->hp).arg(m->maxHp).arg(m->lookDescription), QStringLiteral("#8f2626"));
        return;
    }
    if (const NPC* npc = npcAt(tx, ty)) {
        logStyled(QStringLiteral("【觀察】<b>%1</b>（%2）— %3")
                      .arg(npc->name, npc->role, npc->lookDescription), QStringLiteral("#275b80"));
        return;
    }
    if (const MapItem* mi = mapItemAt(tx, ty)) {
        if (m_itemDb.contains(mi->itemId)) {
            const Item& it = m_itemDb[mi->itemId];
            logStyled(QStringLiteral("【觀察】地上放著 <b>%1</b>×%2 — %3")
                          .arg(it.name).arg(mi->quantity).arg(it.description), QStringLiteral("#6a4e1c"));
            return;
        }
    }
    if (const ChestData* ch = chestAt(tx, ty)) {
        logStyled(QStringLiteral("【觀察】%1%2").arg(ch->description, ch->opened ? QStringLiteral("（已空）") : QStringLiteral("（可互動開啟）")), QStringLiteral("#6a4e1c"));
        return;
    }
    for (const SignData& s : z.signs) {
        if (s.x == tx && s.y == ty) {
            logStyled(QStringLiteral("【告示牌】「%1」").arg(s.text), QStringLiteral("#4f381b"));
            return;
        }
    }
    if (const Portal* p = portalAt(tx, ty)) {
        logStyled(QStringLiteral("【觀察】%1").arg(p->description), QStringLiteral("#25537a"));
        return;
    }
    QStringList objDescs;
    for (const MapObject& obj : z.objects) {
        if (obj.x == tx && obj.y == ty && !obj.lookDescription.isEmpty()) {
            objDescs << obj.lookDescription;
        }
    }
    if (!objDescs.isEmpty()) {
        logStyled(QStringLiteral("【觀察】%1 — %2").arg(tileDisplayName(z.tileAt(tx, ty)), objDescs.join(QStringLiteral(" "))), QStringLiteral("#5b4631"));
        return;
    }
    logStyled(QStringLiteral("【觀察】%1").arg(tileDisplayName(z.tileAt(tx, ty))), QStringLiteral("#5b4631"));
}

void GameEngine::getItemAt(int tx, int ty) {
    MapZone& z = currentZoneMutable();
    if (manhattan(m_playerX, m_playerY, tx, ty) > 2) {
        logStyled(QStringLiteral("距離太遠了，走近一點再拾取。"), QStringLiteral("#6b5239"));
        return;
    }
    if (!canPlayerReach(tx, ty)) {
        logStyled(QStringLiteral("中間有東西擋住，拿不到那裡的物品。"), QStringLiteral("#6b5239"));
        return;
    }
    for (MapItem& mi : z.items) {
        if (!mi.picked && mi.x == tx && mi.y == ty) {
            mi.picked = true;
            addItem(mi.itemId, mi.quantity);
            QString name = m_itemDb.value(mi.itemId).name;
            logStyled(QStringLiteral("拾取了 <b>%1</b> ×%2。").arg(name).arg(mi.quantity), QStringLiteral("#2f6b48"));
            spawnFloating(tx, ty, QStringLiteral("+%1").arg(name), QColor(120, 240, 150));
            emit stateChanged();
            return;
        }
    }
    if (chestAt(tx, ty)) {
        openChest(tx, ty);
        return;
    }
    logStyled(QStringLiteral("那裡沒有可以拾取的物品。"), QStringLiteral("#5b4631"));
}

void GameEngine::openChest(int x, int y) {
    MapZone& z = currentZoneMutable();
    for (ChestData& ch : z.chests) {
        if (ch.x == x && ch.y == y) {
            if (ch.opened) {
                logStyled(QStringLiteral("寶箱已經空了。"), QStringLiteral("#5b4631"));
                return;
            }
            ch.opened = true;
            z.setTile(x, y, TileType::ChestOpen);
            QStringList gotNames;
            for (const QString& itemId : ch.itemIds) {
                addItem(itemId, 1);
                gotNames << m_itemDb.value(itemId).name;
            }
            if (ch.gold > 0) {
                m_gold += ch.gold;
                gotNames << QStringLiteral("%1 金幣").arg(ch.gold);
            }
            logStyled(QStringLiteral("打開寶箱獲得：<b>%1</b>！").arg(gotNames.join(QStringLiteral("、"))), QStringLiteral("#875d12"));
            spawnFloating(x, y, QStringLiteral("獲得寶物!"), QColor(255, 224, 96));
            emit stateChanged();
            return;
        }
    }
}

void GameEngine::toggleLever(int x, int y) {
    MapZone& z = currentZoneMutable();
    TileType cur = z.tileAt(x, y);
    if (cur == TileType::LeverOff) {
        z.setTile(x, y, TileType::LeverOn);
        logStyled(QStringLiteral("你拉下了生鏽的機關拉桿，洞窟深處傳來鐵鍊絞動的巨響！"), QStringLiteral("#25537a"));
        spawnFloating(x, y, QStringLiteral("咔啦!"), QColor(120, 236, 158));
    } else {
        logStyled(QStringLiteral("這支拉桿已經處於啟動狀態。"), QStringLiteral("#5b4631"));
        return;
    }

    int offCount = 0;
    for (TileType t : z.tiles) {
        if (t == TileType::LeverOff) ++offCount;
    }
    if (offCount == 0) {
        for (int i = 0; i < z.tiles.size(); ++i) {
            if (z.tiles[i] == TileType::PortcullisClosed) {
                z.tiles[i] = TileType::PortcullisOpen;
            }
        }
        setFlag(QStringLiteral("cavern_portcullis_open"));
        logStyled(QStringLiteral("★ 兩支機關拉桿全數啟動！月井洞窟的鐵閘轟然升起！"), QStringLiteral("#2f6b48"));
    }
    computeVisibility();
    emit stateChanged();
}

void GameEngine::activateMoonStatue(int x, int y) {
    MapZone& z = currentZoneMutable();
    if (z.tileAt(x, y) == TileType::MoonStatueOn) {
        logStyled(QStringLiteral("這座月石雕像已散發柔和的月輝。"), QStringLiteral("#3a5f82"));
        return;
    }
    z.setTile(x, y, TileType::MoonStatueOn);
    int remaining = 0;
    for (TileType t : z.tiles) {
        if (t == TileType::MoonStatueOff) ++remaining;
    }
    spawnSpellFx(x, y, QColor(120, 228, 255), 1);
    spawnFloating(x, y, QStringLiteral("月輝共鳴"), QColor(150, 240, 255));
    if (remaining == 0) {
        for (int i = 0; i < z.tiles.size(); ++i) {
            if (z.tiles[i] == TileType::MistBarrier) {
                z.tiles[i] = TileType::Path;
            }
        }
        setFlag(QStringLiteral("mistveil_barrier_down"));
        logStyled(QStringLiteral("★ 四座月石雕像全數點亮！通往蓮華聖殿的迷霧結界消散了！"), QStringLiteral("#2f6b48"));
    } else {
        logStyled(QStringLiteral("月石雕像亮起了微光，聖島尚有 %1 座雕像等待喚醒。").arg(remaining), QStringLiteral("#275b80"));
    }
    computeVisibility();
    emit stateChanged();
}

void GameEngine::activateSevenStarPillar(int x, int y) {
    MapZone& z = currentZoneMutable();
    if (z.tileAt(x, y) == TileType::SevenStarPillarOn) {
        logStyled(QStringLiteral("這座七星封印柱已在共鳴中。"), QStringLiteral("#875d12"));
        return;
    }
    z.setTile(x, y, TileType::SevenStarPillarOn);
    int remaining = 0;
    for (TileType t : z.tiles) {
        if (t == TileType::SevenStarPillarOff) ++remaining;
    }
    spawnSpellFx(x, y, QColor(255, 214, 92), 1);
    spawnFloating(x, y, QStringLiteral("星柱啟動"), QColor(255, 232, 128));
    if (remaining == 0) {
        for (int i = 0; i < z.tiles.size(); ++i) {
            if (z.tiles[i] == TileType::MistBarrier) {
                z.tiles[i] = TileType::DarkFloor;
            }
        }
        setFlag(QStringLiteral("spire_barrier_down"));
        logStyled(QStringLiteral("★ 三座七星封印柱共振完畢！北方通往蝕月大執事的封鎖解除了！"), QStringLiteral("#2f6b48"));
    } else {
        logStyled(QStringLiteral("七星封印柱發出金鳴，尚餘 %1 座等待啟動。").arg(remaining), QStringLiteral("#875d12"));
    }
    computeVisibility();
    emit stateChanged();
}

void GameEngine::useTile(int tx, int ty) {
    MapZone& z = currentZoneMutable();
    if (manhattan(m_playerX, m_playerY, tx, ty) > 2) {
        logStyled(QStringLiteral("距離太遠了，走近些再互動。"), QStringLiteral("#6b5239"));
        return;
    }
    if (!canPlayerReach(tx, ty)) {
        logStyled(QStringLiteral("中間有東西擋住，無法互動。"), QStringLiteral("#6b5239"));
        return;
    }
    TileType t = z.tileAt(tx, ty);
    if (t == TileType::DoorClosed) {
        z.setTile(tx, ty, TileType::DoorOpen);
        logStyled(QStringLiteral("打開了木門。"), QStringLiteral("#4c3e2a"));
    } else if (t == TileType::DoorOpen) {
        z.setTile(tx, ty, TileType::DoorClosed);
        logStyled(QStringLiteral("關上了木門。"), QStringLiteral("#4c3e2a"));
    } else if (t == TileType::ChestClosed) {
        openChest(tx, ty);
    } else if (t == TileType::LeverOff || t == TileType::LeverOn) {
        toggleLever(tx, ty);
    } else if (t == TileType::MoonStatueOff || t == TileType::MoonStatueOn) {
        activateMoonStatue(tx, ty);
    } else if (t == TileType::SevenStarPillarOff || t == TileType::SevenStarPillarOn) {
        activateSevenStarPillar(tx, ty);
    } else if (t == TileType::Bed) {
        restParty();
    } else if (t == TileType::Signpost) {
        lookAtTile(tx, ty);
    } else if (t == TileType::Boat || t == TileType::Portal || t == TileType::StairsDown || t == TileType::StairsUp) {
        if (portalAt(tx, ty)) tryPortal(tx, ty);
        else logStyled(QStringLiteral("請踏上渡輪或傳送光陣中央即可移動區域。"), QStringLiteral("#25537a"));
    } else if (mapItemAt(tx, ty)) {
        getItemAt(tx, ty);
    } else {
        logStyled(QStringLiteral("這裡似乎沒有可以操作的機關。"), QStringLiteral("#5b4631"));
    }
    computeVisibility();
    emit stateChanged();
}

void GameEngine::damageMonster(Monster& monster, int damage, const QString& sourceLabel) {
    int actual = qMax(1, damage);
    monster.hp = qMax(0, monster.hp - actual);
    spawnFloating(monster.x, monster.y, QStringLiteral("-%1").arg(actual), QColor(255, 110, 96));
    logStyled(QStringLiteral("%1對 <b>%2</b> 造成 <b>%3</b> 點傷害！").arg(sourceLabel, monster.name).arg(actual), QStringLiteral("#8f2626"));
    if (monster.hp <= 0) {
        handleMonsterDefeat(monster);
    }
}

void GameEngine::handleMonsterDefeat(Monster& monster) {
    monster.alive = false;
    logStyled(QStringLiteral("★ 擊敗了 <b>%1</b>！（獲得 %2 XP、%3 金幣）")
                  .arg(monster.name).arg(monster.xpReward).arg(monster.goldReward), QStringLiteral("#875d12"));
    awardPartyXpAndGold(monster.xpReward, monster.goldReward);

    if (!monster.dropItemId.isEmpty()) {
        addItem(monster.dropItemId, 1);
        logStyled(QStringLiteral("獲得戰利品：<b>%1</b>！").arg(m_itemDb.value(monster.dropItemId).name), QStringLiteral("#2f6b48"));
    }

    if (monster.bossTag == QStringLiteral("seraphina_duel")) {
        setFlag(QStringLiteral("seraphina_duel_won"));
        recruitSeraphina();
    } else if (monster.bossTag == QStringLiteral("serpent_warden")) {
        setFlag(QStringLiteral("serpent_defeated"));
        completeQuest(QStringLiteral("q_woods"));
        logStyled(QStringLiteral("蛇妖守衛倒下了，南側的鎮魔高塔石階封印已然解除！"), QStringLiteral("#2f6b48"));
    } else if (monster.bossTag == QStringLiteral("inquisitor_archon")) {
        setFlag(QStringLiteral("archon_defeated"));
        completeQuest(QStringLiteral("q_spire"));
        logStyled(QStringLiteral("蝕月大執事敗亡！北方傳送陣已開啟，終點「蝕月古神殿」就在眼前！"), QStringLiteral("#2f6b48"));
    } else if (monster.bossTag == QStringLiteral("malakor")) {
        setFlag(QStringLiteral("malakor_defeated"));
        logStyled(QStringLiteral("★ 大審判官馬拉科爾跪倒於祭壇前！"), QStringLiteral("#7a2a1e"));
    } else if (monster.bossTag == QStringLiteral("leviathan")) {
        setFlag(QStringLiteral("leviathan_defeated"));
        logStyled(QStringLiteral("★ 深淵海獸發出悲鳴，沉回無盡黑海！"), QStringLiteral("#25537a"));
    }

    if (hasFlag(QStringLiteral("malakor_defeated")) && hasFlag(QStringLiteral("leviathan_defeated")) && !m_gameWon) {
        m_gameWon = true;
        completeQuest(QStringLiteral("q_eclipse"));
        logStyled(QStringLiteral("═══ 雙月重輝！艾瑟蘭大陸得救了！ ═══"), QStringLiteral("#875d12"));
        emit victoryAchieved();
    }
}

void GameEngine::attackAtTile(int tx, int ty) {
    if (m_party.isEmpty()) return;
    MapZone& z = currentZoneMutable();
    if (manhattan(m_playerX, m_playerY, tx, ty) > 2) {
        logStyled(QStringLiteral("目標超出近戰距離！請走近或使用遠程法術。"), QStringLiteral("#6b5239"));
        return;
    }
    if (!canPlayerReach(tx, ty)) {
        logStyled(QStringLiteral("中間有東西擋住，攻擊不到目標。"), QStringLiteral("#6b5239"));
        return;
    }

    Character& attacker = m_party[clampInt(m_activePartyIndex, 0, m_party.size() - 1)];
    if (attacker.hp <= 0) {
        logStyled(QStringLiteral("%1已昏迷，請切換其他隊員或使用治療。").arg(attacker.name), QStringLiteral("#8f2626"));
        return;
    }

    for (Monster& m : z.monsters) {
        if (m.alive && m.x == tx && m.y == ty) {
            int variance = QRandomGenerator::global()->bounded(-2, 5);
            int dmg = attacker.totalAtk(m_itemDb) - m.def / 2 + variance;
            spawnSpellFx(tx, ty, QColor(255, 224, 152), 1);
            damageMonster(m, dmg, attacker.name);
            advanceTime(2);
            processMonsterTurns();
            emit stateChanged();
            return;
        }
    }
    logStyled(QStringLiteral("揮劍劃破空氣，那裡沒有敵人。"), QStringLiteral("#5b4631"));
}

void GameEngine::castSpellAt(int tx, int ty) {
    if (m_party.isEmpty() || !m_spellDb.contains(m_selectedSpell)) return;
    Character& caster = m_party[clampInt(m_activePartyIndex, 0, m_party.size() - 1)];
    if (caster.hp <= 0) {
        logStyled(QStringLiteral("%1已昏迷，無法施法。").arg(caster.name), QStringLiteral("#8f2626"));
        return;
    }
    if (!caster.spells.contains(m_selectedSpell)) {
        if (!caster.spells.isEmpty()) m_selectedSpell = caster.spells.first();
        else {
            logStyled(QStringLiteral("%1尚未學會任何法術。").arg(caster.name), QStringLiteral("#5b4631"));
            return;
        }
    }

    const Spell& sp = m_spellDb[m_selectedSpell];
    if (caster.mp < sp.mpCost) {
        logStyled(QStringLiteral("魔力不足！施放【%1】需要 %2 MP。").arg(sp.name).arg(sp.mpCost), QStringLiteral("#25537a"));
        return;
    }
    if (sp.goldCost > 0 && m_gold < sp.goldCost) {
        logStyled(QStringLiteral("金幣不足！施放【%1】需要 %2 金幣。").arg(sp.name).arg(sp.goldCost), QStringLiteral("#875d12"));
        return;
    }

    caster.mp -= sp.mpCost;
    m_gold -= sp.goldCost;
    const int intBonus = caster.totalInt(m_itemDb);

    if (sp.targetType == SpellTargetType::AllyOrParty) {
        int healAmount = sp.power + intBonus * 2;
        for (Character& ally : m_party) {
            if (ally.hp > 0) {
                ally.hp = qMin(ally.maxHp, ally.hp + healAmount);
            }
        }
        spawnSpellFx(m_playerX, m_playerY, sp.effectColor, 2);
        spawnFloating(m_playerX, m_playerY, QStringLiteral("+%1 HP").arg(healAmount), QColor(110, 248, 158));
        logStyled(QStringLiteral("%1施展【%2】，全隊回復 %3 點生命！").arg(caster.name, sp.name).arg(healAmount), QStringLiteral("#2f6b48"));
    } else if (sp.targetType == SpellTargetType::AllEnemies) {
        spawnSpellFx(m_playerX, m_playerY, sp.effectColor, 3);
        int hitCount = 0;
        MapZone& z = currentZoneMutable();
        for (Monster& m : z.monsters) {
            if (m.alive && manhattan(m_playerX, m_playerY, m.x, m.y) <= sp.range + 2 && canPlayerReach(m.x, m.y)) {
                int dmg = sp.power + intBonus - m.def / 3 + QRandomGenerator::global()->bounded(0, 6);
                damageMonster(m, dmg, QStringLiteral("%1的【%2】").arg(caster.name, sp.name));
                if (m.alive && sp.stuns) {
                    m.stunTurns = 2;
                    logStyled(QStringLiteral("%1被定身震懾！").arg(m.name), QStringLiteral("#275b80"));
                }
                ++hitCount;
            }
        }
        if (hitCount == 0) {
            logStyled(QStringLiteral("%1施展【%2】，但周圍沒有敵人。").arg(caster.name, sp.name), QStringLiteral("#5b4631"));
        }
    } else {
        if (manhattan(m_playerX, m_playerY, tx, ty) > sp.range + 1) {
            logStyled(QStringLiteral("目標超出法術射程，改為消耗中止。"), QStringLiteral("#6b5239"));
            caster.mp += sp.mpCost;
            m_gold += sp.goldCost;
            return;
        }
        if (!canPlayerReach(tx, ty)) {
            logStyled(QStringLiteral("中間有東西擋住，法術無法命中目標，施法中止。"), QStringLiteral("#6b5239"));
            caster.mp += sp.mpCost;
            m_gold += sp.goldCost;
            return;
        }
        spawnSpellFx(tx, ty, sp.effectColor, 1);
        MapZone& z = currentZoneMutable();
        bool hit = false;
        for (Monster& m : z.monsters) {
            if (m.alive && m.x == tx && m.y == ty) {
                int dmg = sp.power + intBonus - m.def / 3 + QRandomGenerator::global()->bounded(-1, 6);
                damageMonster(m, dmg, QStringLiteral("%1的【%2】").arg(caster.name, sp.name));
                if (m.alive && sp.stuns) {
                    m.stunTurns = 2;
                    spawnFloating(m.x, m.y, QStringLiteral("定身!"), QColor(140, 232, 255));
                }
                hit = true;
                break;
            }
        }
        if (!hit) {
            logStyled(QStringLiteral("%1朝空地施展了【%2】。").arg(caster.name, sp.name), QStringLiteral("#5b4631"));
        }
    }

    advanceTime(2);
    processMonsterTurns();
    emit stateChanged();
}

void GameEngine::processMonsterTurns() {
    if (m_gameWon || m_partyDefeated) return;
    MapZone& z = currentZoneMutable();
    for (Monster& m : z.monsters) {
        if (!m.alive || !m.hostile) continue;
        if (m.stunTurns > 0) {
            --m.stunTurns;
            continue;
        }
        int dist = manhattan(m.x, m.y, m_playerX, m_playerY);
        if (dist > m.aggroRange) continue;
        m.facing = directionTo(m.x, m.y, m_playerX, m_playerY);

        if (dist == 1) {
            damageRandomPartyMember(m.atk, m.name);
            if (m_partyDefeated) return;
            continue;
        }

        // Greedy 1-tile pursuit
        int dx = m_playerX - m.x;
        int dy = m_playerY - m.y;
        QVector<QPoint> candidates;
        if (qAbs(dx) >= qAbs(dy)) {
            candidates << QPoint(m.x + (dx > 0 ? 1 : -1), m.y);
            if (dy != 0) candidates << QPoint(m.x, m.y + (dy > 0 ? 1 : -1));
        } else {
            candidates << QPoint(m.x, m.y + (dy > 0 ? 1 : -1));
            if (dx != 0) candidates << QPoint(m.x + (dx > 0 ? 1 : -1), m.y);
        }
        for (const QPoint& c : candidates) {
            if (!z.inBounds(c.x(), c.y())) continue;
            if (c.x() == m_playerX && c.y() == m_playerY) continue;
            if (!isTileWalkable(z.tileAt(c.x(), c.y()))) continue;
            bool blockedByObj = false;
            for (const MapObject& obj : z.objects) {
                if (obj.blocksMovement && obj.x == c.x() && obj.y == c.y()) { blockedByObj = true; break; }
            }
            if (blockedByObj) continue;
            if (npcAt(c.x(), c.y()) || monsterAt(c.x(), c.y())) continue;
            m.facing = directionTo(m.x, m.y, c.x(), c.y());
            m.x = c.x();
            m.y = c.y();
            break;
        }
    }
}

void GameEngine::damageRandomPartyMember(int damage, const QString& attackerName) {
    QVector<int> living;
    for (int i = 0; i < m_party.size(); ++i) {
        if (m_party[i].hp > 0) living.append(i);
    }
    if (living.isEmpty()) {
        checkPartyDefeat();
        return;
    }
    int idx = living[QRandomGenerator::global()->bounded(living.size())];
    Character& target = m_party[idx];
    int variance = QRandomGenerator::global()->bounded(-1, 4);
    int actual = qMax(1, damage - target.totalDef(m_itemDb) / 2 + variance);
    target.hp = qMax(0, target.hp - actual);
    spawnFloating(m_playerX, m_playerY, QStringLiteral("-%1").arg(actual), QColor(255, 86, 86));
    logStyled(QStringLiteral("%1 攻擊 <b>%2</b>，造成 <b>%3</b> 點傷害。").arg(attackerName, target.name).arg(actual), QStringLiteral("#9e2626"));
    if (target.hp == 0) {
        logStyled(QStringLiteral("<b>%1</b> 力竭倒下了！").arg(target.name), QStringLiteral("#7a1c1c"));
    }
    checkPartyDefeat();
}

void GameEngine::checkPartyDefeat() {
    for (const Character& c : m_party) {
        if (c.hp > 0) return;
    }
    m_partyDefeated = true;
    logStyled(QStringLiteral("全隊皆已失去意識……可在鹽燈旅店甦醒或讀取存檔。"), QStringLiteral("#7a1c1c"));
    emit partyDefeated();
}

void GameEngine::awardPartyXpAndGold(int xp, int goldAmount) {
    m_gold += goldAmount;
    for (Character& c : m_party) {
        if (c.hp > 0 && c.gainXp(xp)) {
            logStyled(QStringLiteral("★ <b>%1</b> 升到了 Lv.%2！生命與魔力全數回復！").arg(c.name).arg(c.level), QStringLiteral("#875d12"));
            spawnFloating(m_playerX, m_playerY, QStringLiteral("LV UP!"), QColor(255, 232, 92));
        }
    }
}

void GameEngine::reviveAtInn() {
    m_partyDefeated = false;
    m_gold /= 2;
    m_currentZoneId = QStringLiteral("harborwatch");
    m_playerX = 6;
    m_playerY = 4;
    m_partyTrail = { QPoint(6, 4) };
    for (Character& c : m_party) {
        c.hp = c.maxHp;
        c.mp = c.maxMp;
    }
    computeVisibility();
    emit zoneChanged(currentZone().name, currentZone().subtitle);
    logStyled(QStringLiteral("你在望港村的鹽燈旅店甦醒，隊伍狀態已回復（損失一半金幣）。"), QStringLiteral("#25537a"));
    emit stateChanged();
}

NPC* GameEngine::findNpcByIdMutable(const QString& npcId) {
    MapZone& z = currentZoneMutable();
    for (NPC& npc : z.npcs) {
        if (npc.id == npcId) return &npc;
    }
    return nullptr;
}

void GameEngine::standMartaBesideBed(MapZone& zone, NPC& marta) {
    const QPoint bed(marta.x, marta.y);
    const QPoint player(m_playerX, m_playerY);
    const bool playerInZone = zone.id == m_currentZoneId;
    for (const QPoint offset : { QPoint(1, 0), QPoint(0, -1), QPoint(0, 1) }) {
        const QPoint at = bed + offset;
        if ((playerInZone && at == player) || !isTileWalkable(zone.tileAt(at.x(), at.y()))) continue;
        marta.x = at.x();
        marta.y = at.y();
        break;
    }
    marta.spriteId = QStringLiteral("innkeeper");
    marta.facing = playerInZone ? directionTo(marta.x, marta.y, player.x(), player.y()) : Direction::South;
    marta.greeting = QStringLiteral("「羅溫，你回來啦！多虧你帶回靈藥，我已經好多了。」");
    marta.lookDescription = QStringLiteral("瑪塔已經康復，神采奕奕地站在床旁。");
}

void GameEngine::talkAtTile(int tx, int ty) {
    if (const NPC* npc = npcAt(tx, ty)) {
        if (manhattan(m_playerX, m_playerY, tx, ty) > 3) {
            logStyled(QStringLiteral("距離 %1 太遠了，走近些再交談。").arg(npc->name), QStringLiteral("#6b5239"));
            return;
        }
        if (!canPlayerReach(tx, ty)) {
            logStyled(QStringLiteral("中間有東西擋住，無法與 %1 交談。").arg(npc->name), QStringLiteral("#6b5239"));
            return;
        }
        talkToNpc(npc->id);
        return;
    }
    logStyled(QStringLiteral("那裡沒有可以交談的對象。"), QStringLiteral("#5b4631"));
}

void GameEngine::talkToNpc(const QString& npcId) {
    NPC* npc = findNpcByIdMutable(npcId);
    if (!npc || !npc->visible) return;
    m_activeNpcId = npcId;
    npc->facing = directionTo(npc->x, npc->y, m_playerX, m_playerY); // 轉身面向玩家
    logStyled(QStringLiteral("與 <b>%1</b>（%2）交談：").arg(npc->name, npc->role), QStringLiteral("#25537a"));
    logStyled(npc->greeting, QStringLiteral("#2d1d10"));
    emit dialogueStarted(*npc, npc->greeting);
    emit stateChanged();
}

void GameEngine::submitDialogueKeyword(const QString& rawKeyword) {
    NPC* npc = findNpcByIdMutable(m_activeNpcId);
    if (!npc) return;

    QString key = rawKeyword.trimmed();
    if (key.isEmpty()) return;

    QString lower = key.toLower();
    if (npc->aliases.contains(lower)) {
        key = npc->aliases.value(lower);
    }

    if (key == QStringLiteral("告辭")) {
        QString byeText = npc->keywords.value(QStringLiteral("告辭"), QStringLiteral("「後會有期。」"));
        logStyled(QStringLiteral("<b>%1</b>：%2").arg(npc->name, byeText), QStringLiteral("#4c3e2a"));
        endDialogue();
        return;
    }

    QString reply;

    // Special quest triggers
    if (npc->specialTrigger == QStringLiteral("aldous") && key == QStringLiteral("麥酒")) {
        if (hasFlag(QStringLiteral("aldous_taught"))) {
            reply = QStringLiteral("「哈哈，那招『星落斬』可別拿去砍菜瓜啊！好好替雙月守住和平！」");
        } else if (hasItem(QStringLiteral("dragonfire_ale"))) {
            removeItem(QStringLiteral("dragonfire_ale"), 1);
            setFlag(QStringLiteral("aldous_taught"));
            completeQuest(QStringLiteral("q_ale"));
            if (!m_party.isEmpty() && !m_party[0].spells.contains(SpellId::AstralSlash)) {
                m_party[0].spells.prepend(SpellId::AstralSlash);
                m_selectedSpell = SpellId::AstralSlash;
            }
            spawnFloating(m_playerX, m_playerY, QStringLiteral("習得:星落斬"), QColor(126, 224, 255));
            reply = QStringLiteral("「咕咚咕咚……痛快！！真不愧是望港的龍焰麥酒！看好了小子，這就是星劍修會不傳絕學——『星落斬』！」（羅溫習得【星落斬】！）");
        } else {
            reply = npc->keywords.value(key);
        }
    } else if (npc->specialTrigger == QStringLiteral("evelyn") && key == QStringLiteral("靈藥")) {
        if (!hasFlag(QStringLiteral("got_elixir"))) {
            setFlag(QStringLiteral("got_elixir"));
            addItem(QStringLiteral("dawnstar_elixir"), 1);
            recruitLyra();
            spawnMistveilAmbush();
            reply = QStringLiteral("「接下這瓶『晨星靈藥』吧！萊拉已決意與你同行，快回望港救治瑪塔——小心，蝕月教徒已在南路設下伏兵！」");
        } else {
            reply = QStringLiteral("「晨星靈藥已交給你了，快帶萊拉返回望港村吧。」");
        }
    } else if (npc->specialTrigger == QStringLiteral("lyra") && key == QStringLiteral("同行")) {
        if (!hasFlag(QStringLiteral("lyra_joined"))) {
            recruitLyra();
            reply = QStringLiteral("「羅溫，從今以後無論風雨我都陪著你！別忘了也向艾芙琳大祭司領取『晨星靈藥』喔。」");
        } else {
            reply = QStringLiteral("「我已經在你的隊伍中囉！」");
        }
    } else if (npc->specialTrigger == QStringLiteral("marta") && key == QStringLiteral("靈藥")) {
        if (hasFlag(QStringLiteral("marta_cured"))) {
            reply = QStringLiteral("「托你的福，我已完全康復！東門外通往鐵冠城的道路已經開放了，多加小心。」");
        } else if (hasItem(QStringLiteral("dawnstar_elixir"))) {
            removeItem(QStringLiteral("dawnstar_elixir"), 1);
            setFlag(QStringLiteral("marta_cured"));
            standMartaBesideBed(currentZoneMutable(), *npc);
            completeQuest(QStringLiteral("q_marta"));
            for (Character& c : m_party) { c.hp = c.maxHp; c.mp = c.maxMp; }
            spawnFloating(m_playerX, m_playerY, QStringLiteral("瑪塔康復!"), QColor(120, 246, 178));
            reply = QStringLiteral("「哇……喝下『晨星靈藥』後渾身暖洋洋的！羅溫、萊拉，謝謝你們！東往鐵冠城的道路現在暢通了，去追查蝕月教團的陰謀吧！」");
        } else {
            reply = npc->keywords.value(key);
        }
    } else if (npc->specialTrigger == QStringLiteral("seraphina_duel") && key == QStringLiteral("比武")) {
        if (!hasFlag(QStringLiteral("seraphina_duel_won"))) {
            reply = QStringLiteral("「很好！這場擂台切磋點到為止——看招！」");
            logStyled(QStringLiteral("<b>%1</b>：%2").arg(npc->name, reply), QStringLiteral("#8f2626"));
            emit dialogueUpdated(*npc, reply);
            endDialogue();
            startSeraphinaDuel();
            return;
        }
    } else if (npc->specialTrigger == QStringLiteral("pippa") && key == QStringLiteral("同行")) {
        if (!hasFlag(QStringLiteral("pippa_joined"))) {
            recruitPippa();
            reply = QStringLiteral("「太好啦！我用翠藤之力把大家全補滿了！北橋彼端就是馬拉科爾與深淵海獸，我們上吧！」");
        }
    } else if (npc->keywords.contains(key)) {
        reply = npc->keywords.value(key);
    } else {
        reply = QStringLiteral("「關於『%1』……我不太清楚，你可以試試問我其他話題。」").arg(key);
    }

    logStyled(QStringLiteral("你詢問【%1】 → <b>%2</b>：%3").arg(key, npc->name, reply), QStringLiteral("#2d1d10"));
    emit dialogueUpdated(*npc, reply);
    emit stateChanged();
}

void GameEngine::endDialogue() {
    if (m_activeNpcId.isEmpty()) return;
    m_activeNpcId.clear();
    emit dialogueEnded();
    emit stateChanged();
}

void GameEngine::recruitLyra() {
    if (hasFlag(QStringLiteral("lyra_joined"))) return;
    setFlag(QStringLiteral("lyra_joined"));

    Character lyra;
    lyra.id = QStringLiteral("lyra");
    lyra.name = QStringLiteral("萊拉·希爾瓦尼斯");
    lyra.title = QStringLiteral("月裔聖女 / 妖靈血脈");
    lyra.spriteId = QStringLiteral("lyra");
    lyra.portraitId = QStringLiteral("lyra");
    lyra.level = 2;
    lyra.xp = 0; lyra.nextLevelXp = 130;
    lyra.hp = 105; lyra.maxHp = 105;
    lyra.mp = 75; lyra.maxMp = 75;
    lyra.baseAtk = 12; lyra.baseDef = 8; lyra.baseInt = 19;
    lyra.spells = { SpellId::AegisHeal, SpellId::FrostNova, SpellId::SeraphicWrath };
    raiseToLevel(lyra, m_party[0].level);
    m_party.append(lyra);

    if (m_zones.contains(QStringLiteral("mistveil"))) {
        for (NPC& n : m_zones[QStringLiteral("mistveil")].npcs) {
            if (n.id == QStringLiteral("lyra")) n.visible = false;
        }
    }
    logStyled(QStringLiteral("★ <b>萊拉·希爾瓦尼斯</b> 加入了隊伍！（擅長【晨曦聖療】【霜華新星】）"), QStringLiteral("#25537a"));
    spawnFloating(m_playerX, m_playerY, QStringLiteral("萊拉入隊!"), QColor(126, 226, 255));
}

void GameEngine::recruitSeraphina() {
    if (hasFlag(QStringLiteral("seraphina_joined"))) return;
    setFlag(QStringLiteral("seraphina_joined"));
    completeQuest(QStringLiteral("q_ironcrest"));

    Character sera;
    sera.id = QStringLiteral("seraphina");
    sera.name = QStringLiteral("瑟拉菲娜·范斯");
    sera.title = QStringLiteral("鐵冠城劍爵千金");
    sera.spriteId = QStringLiteral("seraphina");
    sera.portraitId = QStringLiteral("seraphina");
    sera.level = 3;
    sera.xp = 0; sera.nextLevelXp = 160;
    sera.hp = 135; sera.maxHp = 135;
    sera.mp = 55; sera.maxMp = 55;
    sera.baseAtk = 20; sera.baseDef = 12; sera.baseInt = 12;
    sera.spells = { SpellId::SilverLash, SpellId::GildedBarrage };
    sera.equipped[EquipSlot::Weapon] = QStringLiteral("knight_longsword");
    raiseToLevel(sera, m_party[0].level);
    m_party.append(sera);

    logStyled(QStringLiteral("★ 「哼，算你贏了！本小姐就陪你們走一趟！」<b>瑟拉菲娜·范斯</b> 加入了隊伍！"), QStringLiteral("#8f2626"));
    spawnFloating(m_playerX, m_playerY, QStringLiteral("瑟拉菲娜入隊!"), QColor(255, 198, 96));
}

void GameEngine::recruitPippa() {
    if (hasFlag(QStringLiteral("pippa_joined"))) return;
    setFlag(QStringLiteral("pippa_joined"));

    Character pippa;
    pippa.id = QStringLiteral("pippa");
    pippa.name = QStringLiteral("皮帕·布萊爾");
    pippa.title = QStringLiteral("林野德魯伊");
    pippa.spriteId = QStringLiteral("pippa");
    pippa.portraitId = QStringLiteral("pippa");
    pippa.level = 4;
    pippa.xp = 0; pippa.nextLevelXp = 190;
    pippa.hp = 125; pippa.maxHp = 125;
    pippa.mp = 85; pippa.maxMp = 85;
    pippa.baseAtk = 15; pippa.baseDef = 10; pippa.baseInt = 22;
    pippa.spells = { SpellId::VerdantMend, SpellId::ThornSnare, SpellId::CrimsonTempest };
    raiseToLevel(pippa, m_party[0].level);
    m_party.append(pippa);

    for (Character& c : m_party) { c.hp = c.maxHp; c.mp = c.maxMp; }
    if (m_zones.contains(QStringLiteral("sunken_temple"))) {
        for (NPC& n : m_zones[QStringLiteral("sunken_temple")].npcs) {
            if (n.id == QStringLiteral("pippa")) n.visible = false;
        }
    }
    logStyled(QStringLiteral("★ <b>皮帕·布萊爾</b> 加入了隊伍，並為全隊完全恢復了生命與魔力！"), QStringLiteral("#2f6b48"));
    spawnFloating(m_playerX, m_playerY, QStringLiteral("皮帕入隊!"), QColor(112, 244, 138));
}

void GameEngine::startSeraphinaDuel() {
    MapZone& z = currentZoneMutable();
    Monster duel = makeSeraphinaDuelMonster();
    for (NPC& n : z.npcs) {
        if (n.id != QStringLiteral("seraphina_npc")) continue;
        n.visible = false;
        // Fight from her own tile: any other tile might be taken, even by the player.
        duel.x = n.x;
        duel.y = n.y;
    }
    bool alreadySpawned = false;
    for (const Monster& m : z.monsters) {
        if (m.bossTag == QStringLiteral("seraphina_duel")) alreadySpawned = true;
    }
    if (!alreadySpawned) {
        z.monsters.append(duel);
    }
    setCombatMode(true);
    emit stateChanged();
}

void GameEngine::spawnMistveilAmbush() {
    if (hasFlag(QStringLiteral("mistveil_ambush"))) return;
    setFlag(QStringLiteral("mistveil_ambush"));
    if (!m_zones.contains(QStringLiteral("mistveil"))) return;
    MapZone& z = m_zones[QStringLiteral("mistveil")];
    z.monsters.append(makeMistveilAmbusher());
}

bool GameEngine::equipItem(const QString& itemId) {
    if (!hasItem(itemId) || !m_itemDb.contains(itemId) || m_party.isEmpty()) return false;
    const Item& item = m_itemDb[itemId];
    if (item.type != ItemType::Weapon && item.type != ItemType::Shield &&
        item.type != ItemType::Helm && item.type != ItemType::Armor && item.type != ItemType::Accessory) {
        return useInventoryItem(itemId);
    }

    Character& ch = m_party[clampInt(m_activePartyIndex, 0, m_party.size() - 1)];
    if (ch.equipped.contains(item.slot)) {
        addItem(ch.equipped.value(item.slot), 1);
    }
    removeItem(itemId, 1);
    ch.equipped[item.slot] = itemId;
    logStyled(QStringLiteral("%1 裝備了 <b>%2</b>。").arg(ch.name, item.name), QStringLiteral("#25537a"));
    emit stateChanged();
    return true;
}

bool GameEngine::unequipSlot(EquipSlot slot) {
    if (m_party.isEmpty()) return false;
    Character& ch = m_party[clampInt(m_activePartyIndex, 0, m_party.size() - 1)];
    if (!ch.equipped.contains(slot)) return false;
    QString itemId = ch.equipped.take(slot);
    addItem(itemId, 1);
    logStyled(QStringLiteral("%1 卸下了 <b>%2</b>。").arg(ch.name, m_itemDb.value(itemId).name), QStringLiteral("#5b4631"));
    emit stateChanged();
    return true;
}

bool GameEngine::useInventoryItem(const QString& itemId) {
    if (!hasItem(itemId) || !m_itemDb.contains(itemId) || m_party.isEmpty()) return false;
    const Item& item = m_itemDb[itemId];

    if (item.type == ItemType::Weapon || item.type == ItemType::Shield ||
        item.type == ItemType::Helm || item.type == ItemType::Armor || item.type == ItemType::Accessory) {
        return equipItem(itemId);
    }
    if (item.type == ItemType::Torch) {
        removeItem(itemId, 1);
        m_torchTurns += 40;
        computeVisibility();
        logStyled(QStringLiteral("點燃了【松脂火把】，明亮的火光驅散了周圍黑暗（+40 回合）。"), QStringLiteral("#a85814"));
        emit stateChanged();
        return true;
    }
    if (item.type == ItemType::Consumable) {
        Character& ch = m_party[clampInt(m_activePartyIndex, 0, m_party.size() - 1)];
        removeItem(itemId, 1);
        if (item.healHp > 0) ch.hp = qMin(ch.maxHp, ch.hp + item.healHp);
        if (item.healMp > 0) ch.mp = qMin(ch.maxMp, ch.mp + item.healMp);
        logStyled(QStringLiteral("%1 使用了 <b>%2</b>，狀態已回復！").arg(ch.name, item.name), QStringLiteral("#2f6b48"));
        spawnFloating(m_playerX, m_playerY, QStringLiteral("回復!"), QColor(120, 246, 178));
        emit stateChanged();
        return true;
    }
    logStyled(QStringLiteral("【%1】為重要劇情物品，請於對應事件或對話中使用。").arg(item.name), QStringLiteral("#6a4e1c"));
    return false;
}

bool GameEngine::buyShopItem(const QString& itemId) {
    if (!m_itemDb.contains(itemId)) return false;
    const Item& item = m_itemDb[itemId];
    if (m_gold < item.price) {
        logStyled(QStringLiteral("金幣不足！購買【%1】需要 %2 G。").arg(item.name).arg(item.price), QStringLiteral("#8f2626"));
        return false;
    }
    m_gold -= item.price;
    addItem(itemId, 1);
    logStyled(QStringLiteral("花費 %1 G 購買了 <b>%2</b>。").arg(item.price).arg(item.name), QStringLiteral("#2f6b48"));
    emit stateChanged();
    return true;
}

void GameEngine::restParty() {
    if (m_partyDefeated) return;
    for (const Monster& m : currentZone().monsters) {
        if (m.alive && m.hostile && manhattan(m.x, m.y, m_playerX, m_playerY) <= m.aggroRange) {
            logStyled(QStringLiteral("<b>%1</b> 就在附近，無法安心紮營！先擊敗或遠離敵人吧。").arg(m.name), QStringLiteral("#8f2626"));
            return;
        }
    }
    advanceTime(240);
    for (Character& c : m_party) {
        c.hp = qMin(c.maxHp, c.hp + qMax(30, c.maxHp / 2));
        c.mp = qMin(c.maxMp, c.mp + qMax(20, c.maxMp / 2));
    }
    computeVisibility();
    logStyled(QStringLiteral("隊伍原地紮營休息了四個小時，恢復了大量生命與魔力。"), QStringLiteral("#2f6b48"));
    spawnFloating(m_playerX, m_playerY, QStringLiteral("紮營休息"), QColor(246, 218, 112));
    emit stateChanged();
}

const NPC* GameEngine::npcAt(int x, int y) const {
    const MapZone& z = currentZone();
    for (const NPC& n : z.npcs) {
        if (n.visible && n.x == x && n.y == y) return &n;
    }
    return nullptr;
}

const Monster* GameEngine::monsterAt(int x, int y) const {
    const MapZone& z = currentZone();
    for (const Monster& m : z.monsters) {
        if (m.alive && m.x == x && m.y == y) return &m;
    }
    return nullptr;
}

const MapItem* GameEngine::mapItemAt(int x, int y) const {
    const MapZone& z = currentZone();
    for (const MapItem& mi : z.items) {
        if (!mi.picked && mi.x == x && mi.y == y) return &mi;
    }
    return nullptr;
}

const ChestData* GameEngine::chestAt(int x, int y) const {
    const MapZone& z = currentZone();
    for (const ChestData& c : z.chests) {
        if (c.x == x && c.y == y) return &c;
    }
    return nullptr;
}

const Portal* GameEngine::portalAt(int x, int y) const {
    const MapZone& z = currentZone();
    for (const Portal& p : z.portals) {
        if (p.x == x && p.y == y) return &p;
    }
    return nullptr;
}

QString GameEngine::describeTileBrief(int x, int y) const {
    if (!currentZone().inBounds(x, y)) return QString();
    if (!isTileVisible(x, y)) return QStringLiteral("未知陰影");
    if (const Monster* m = monsterAt(x, y)) return QStringLiteral("%1 (HP %2/%3)").arg(m->name).arg(m->hp).arg(m->maxHp);
    if (const NPC* n = npcAt(x, y)) return QStringLiteral("%1（%2）").arg(n->name, n->role);
    if (const MapItem* mi = mapItemAt(x, y)) return m_itemDb.value(mi->itemId).name;
    if (const Portal* p = portalAt(x, y)) return p->description;
    for (const MapObject& obj : currentZone().objects) {
        if (obj.x == x && obj.y == y && !obj.lookDescription.isEmpty()) {
            return QStringLiteral("%1（%2）").arg(tileDisplayName(currentZone().tileAt(x, y)), obj.lookDescription);
        }
    }
    return tileDisplayName(currentZone().tileAt(x, y));
}

bool GameEngine::hasItem(const QString& itemId) const {
    return m_inventory.value(itemId, 0) > 0;
}

void GameEngine::addItem(const QString& itemId, int qty) {
    if (qty <= 0) return;
    m_inventory[itemId] = m_inventory.value(itemId, 0) + qty;
}

bool GameEngine::removeItem(const QString& itemId, int qty) {
    int cur = m_inventory.value(itemId, 0);
    if (cur < qty) return false;
    cur -= qty;
    if (cur == 0) m_inventory.remove(itemId);
    else m_inventory[itemId] = cur;
    return true;
}

void GameEngine::completeQuest(const QString& questId) {
    for (QuestEntry& q : m_quests) {
        if (q.id == questId && !q.completed) {
            q.completed = true;
            logStyled(QStringLiteral("✓ 任務完成：<b>%1</b>！").arg(q.title), QStringLiteral("#2f6b48"));
        }
    }
}

void GameEngine::setFlag(const QString& flag) {
    m_flags.insert(flag);
}

bool GameEngine::hasFlag(const QString& flag) const {
    return m_flags.contains(flag);
}

QString GameEngine::defaultSavePath() {
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty()) dir = QDir::homePath() + QStringLiteral("/.qtultimarpg");
    QDir().mkpath(dir);
    return dir + QStringLiteral("/savegame.json");
}

bool GameEngine::saveToFile(const QString& filePath) const {
    if (m_partyDefeated) return false;
    QJsonObject root;
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("currentZoneId")] = m_currentZoneId;
    root[QStringLiteral("playerX")] = m_playerX;
    root[QStringLiteral("playerY")] = m_playerY;
    root[QStringLiteral("facing")] = static_cast<int>(m_facing);
    root[QStringLiteral("gold")] = m_gold;
    root[QStringLiteral("gameMinutes")] = m_gameMinutes;
    root[QStringLiteral("torchTurns")] = m_torchTurns;
    root[QStringLiteral("combatMode")] = m_combatMode;
    root[QStringLiteral("activePartyIndex")] = m_activePartyIndex;
    root[QStringLiteral("gameWon")] = m_gameWon;

    // Flags
    QJsonArray flagArr;
    for (const QString& f : m_flags) flagArr.append(f);
    root[QStringLiteral("flags")] = flagArr;

    // Inventory
    QJsonObject invObj;
    for (auto it = m_inventory.constBegin(); it != m_inventory.constEnd(); ++it) {
        invObj[it.key()] = it.value();
    }
    root[QStringLiteral("inventory")] = invObj;

    // Quests
    QJsonObject questObj;
    for (const QuestEntry& q : m_quests) questObj[q.id] = q.completed;
    root[QStringLiteral("quests")] = questObj;

    // Party
    QJsonArray partyArr;
    for (const Character& c : m_party) {
        QJsonObject co;
        co[QStringLiteral("id")] = c.id;
        co[QStringLiteral("name")] = c.name;
        co[QStringLiteral("title")] = c.title;
        co[QStringLiteral("spriteId")] = c.spriteId;
        co[QStringLiteral("portraitId")] = c.portraitId;
        co[QStringLiteral("level")] = c.level;
        co[QStringLiteral("xp")] = c.xp;
        co[QStringLiteral("nextLevelXp")] = c.nextLevelXp;
        co[QStringLiteral("hp")] = c.hp;
        co[QStringLiteral("maxHp")] = c.maxHp;
        co[QStringLiteral("mp")] = c.mp;
        co[QStringLiteral("maxMp")] = c.maxMp;
        co[QStringLiteral("baseAtk")] = c.baseAtk;
        co[QStringLiteral("baseDef")] = c.baseDef;
        co[QStringLiteral("baseInt")] = c.baseInt;
        QJsonArray spArr;
        for (SpellId sp : c.spells) spArr.append(static_cast<int>(sp));
        co[QStringLiteral("spells")] = spArr;
        QJsonObject eqObj;
        for (auto it = c.equipped.constBegin(); it != c.equipped.constEnd(); ++it) {
            eqObj[slotToString(it.key())] = it.value();
        }
        co[QStringLiteral("equipped")] = eqObj;
        partyArr.append(co);
    }
    root[QStringLiteral("party")] = partyArr;

    // Mutated zone data
    QJsonObject zonesObj;
    for (auto it = m_zones.constBegin(); it != m_zones.constEnd(); ++it) {
        const MapZone& z = it.value();
        QJsonObject zo;
        QJsonArray tileArr;
        for (TileType t : z.tiles) tileArr.append(static_cast<int>(t));
        zo[QStringLiteral("tiles")] = tileArr;
        QJsonArray groundArr;
        for (TileType gt : z.groundTiles) groundArr.append(static_cast<int>(gt));
        zo[QStringLiteral("groundTiles")] = groundArr;

        QString expStr;
        expStr.reserve(z.explored.size());
        for (bool b : z.explored) expStr.append(b ? QLatin1Char('1') : QLatin1Char('0'));
        zo[QStringLiteral("explored")] = expStr;

        QJsonArray chestArr;
        for (const ChestData& ch : z.chests) chestArr.append(ch.opened);
        zo[QStringLiteral("chests")] = chestArr;

        QJsonArray itemArr;
        for (const MapItem& mi : z.items) itemArr.append(mi.picked);
        zo[QStringLiteral("items")] = itemArr;

        QJsonArray npcVisObj;
        for (const NPC& n : z.npcs) npcVisObj.append(n.visible);
        zo[QStringLiteral("npcVisible")] = npcVisObj;

        QJsonArray monArr;
        for (const Monster& m : z.monsters) {
            QJsonObject mo;
            mo[QStringLiteral("id")] = m.id;
            mo[QStringLiteral("x")] = m.x;
            mo[QStringLiteral("y")] = m.y;
            mo[QStringLiteral("hp")] = m.hp;
            mo[QStringLiteral("alive")] = m.alive;
            mo[QStringLiteral("stunTurns")] = m.stunTurns;
            mo[QStringLiteral("bossTag")] = m.bossTag;
            monArr.append(mo);
        }
        zo[QStringLiteral("monsters")] = monArr;

        zonesObj[it.key()] = zo;
    }
    root[QStringLiteral("zones")] = zonesObj;

    // QSaveFile replaces the previous save only once everything has been written.
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return false;
    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Compact);
    if (file.write(payload) != payload.size()) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}

// 舊存檔的玩家可能站在如今已封閉的水池內，移到最近的空地。
void GameEngine::movePlayerOutOfBasin() {
    const MapZone& z = currentZone();
    if (!z.isBasin(m_playerX, m_playerY) && z.tileAt(m_playerX, m_playerY) != TileType::LowStoneWall) return;
    QPoint best(-1, -1);
    int bestDist = z.width + z.height;
    for (int y = 0; y < z.height; ++y) {
        for (int x = 0; x < z.width; ++x) {
            const int dist = manhattan(x, y, m_playerX, m_playerY);
            if (dist >= bestDist || !isTileWalkable(z.tileAt(x, y)) || z.isBasin(x, y)) continue;
            if (npcAt(x, y) || monsterAt(x, y) || portalAt(x, y)) continue;
            const bool blocked = std::any_of(z.objects.begin(), z.objects.end(), [&](const MapObject& o) {
                return o.blocksMovement && o.x == x && o.y == y;
            });
            if (blocked) continue;
            best = QPoint(x, y);
            bestDist = dist;
        }
    }
    if (best.x() < 0) return;
    m_playerX = best.x();
    m_playerY = best.y();
}

bool GameEngine::loadFromFile(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) return false;
    QJsonObject root = doc.object();

    endDialogue();
    m_zones = WorldData::createWorldMaps();
    m_quests = WorldData::createInitialQuests();
    m_flags.clear();
    m_inventory.clear();
    m_party.clear();

    m_currentZoneId = root[QStringLiteral("currentZoneId")].toString(QStringLiteral("harborwatch"));
    if (!m_zones.contains(m_currentZoneId)) m_currentZoneId = QStringLiteral("harborwatch");
    m_playerX = root[QStringLiteral("playerX")].toInt(13);
    m_playerY = root[QStringLiteral("playerY")].toInt(7);
    m_facing = static_cast<Direction>(root[QStringLiteral("facing")].toInt(1));
    m_gold = root[QStringLiteral("gold")].toInt(120);
    m_gameMinutes = root[QStringLiteral("gameMinutes")].toInt(8 * 60 + 30);
    m_torchTurns = root[QStringLiteral("torchTurns")].toInt(25);
    m_combatMode = root[QStringLiteral("combatMode")].toBool(false);
    m_activePartyIndex = root[QStringLiteral("activePartyIndex")].toInt(0);
    m_gameWon = root[QStringLiteral("gameWon")].toBool(false);
    m_partyDefeated = false;

    for (const QJsonValue& v : root[QStringLiteral("flags")].toArray()) {
        m_flags.insert(v.toString());
    }
    QJsonObject invObj = root[QStringLiteral("inventory")].toObject();
    for (auto it = invObj.constBegin(); it != invObj.constEnd(); ++it) {
        m_inventory[it.key()] = it.value().toInt();
    }
    QJsonObject questObj = root[QStringLiteral("quests")].toObject();
    for (QuestEntry& q : m_quests) {
        if (questObj.contains(q.id)) q.completed = questObj[q.id].toBool();
    }

    for (const QJsonValue& v : root[QStringLiteral("party")].toArray()) {
        QJsonObject co = v.toObject();
        Character c;
        c.id = co[QStringLiteral("id")].toString();
        c.name = co[QStringLiteral("name")].toString();
        c.title = co[QStringLiteral("title")].toString();
        c.spriteId = co[QStringLiteral("spriteId")].toString();
        c.portraitId = co[QStringLiteral("portraitId")].toString();
        c.level = co[QStringLiteral("level")].toInt(1);
        c.xp = co[QStringLiteral("xp")].toInt(0);
        c.nextLevelXp = co[QStringLiteral("nextLevelXp")].toInt(100);
        c.hp = co[QStringLiteral("hp")].toInt(100);
        c.maxHp = co[QStringLiteral("maxHp")].toInt(100);
        c.mp = co[QStringLiteral("mp")].toInt(40);
        c.maxMp = co[QStringLiteral("maxMp")].toInt(40);
        c.baseAtk = co[QStringLiteral("baseAtk")].toInt(12);
        c.baseDef = co[QStringLiteral("baseDef")].toInt(8);
        c.baseInt = co[QStringLiteral("baseInt")].toInt(10);
        for (const QJsonValue& sv : co[QStringLiteral("spells")].toArray()) {
            c.spells.append(static_cast<SpellId>(sv.toInt()));
        }
        QJsonObject eqObj = co[QStringLiteral("equipped")].toObject();
        for (auto it = eqObj.constBegin(); it != eqObj.constEnd(); ++it) {
            c.equipped[stringToSlot(it.key())] = it.value().toString();
        }
        m_party.append(c);
    }
    if (m_party.isEmpty()) m_party = WorldData::createInitialParty();
    m_activePartyIndex = clampInt(m_activePartyIndex, 0, m_party.size() - 1);

    QJsonObject zonesObj = root[QStringLiteral("zones")].toObject();
    for (auto it = zonesObj.constBegin(); it != zonesObj.constEnd(); ++it) {
        if (!m_zones.contains(it.key())) continue;
        MapZone& z = m_zones[it.key()];
        QJsonObject zo = it.value().toObject();
        QString expStr = zo[QStringLiteral("explored")].toString();
        // A zone that was never visited has no changes to restore. Keep its current map,
        // so that map fixes also reach older saves.
        QJsonArray tileArr = zo[QStringLiteral("tiles")].toArray();
        QJsonArray groundArr = zo[QStringLiteral("groundTiles")].toArray();
        if (tileArr.size() == z.tiles.size() && expStr.contains(QLatin1Char('1'))) {
            const bool hasGround = (groundArr.size() == z.groundTiles.size());
            for (int i = 0; i < tileArr.size(); ++i) {
                // 池緣不會在遊戲中改變。舊存檔在這裡是可通行的石板路，保留目前地圖的池緣。
                if (z.tiles[i] == TileType::LowStoneWall) continue;
                const TileType t = static_cast<TileType>(tileArr[i].toInt());
                z.tiles[i] = t;
                if (hasGround) {
                    z.groundTiles[i] = static_cast<TileType>(groundArr[i].toInt());
                } else if (!isOverlayTile(t)) {
                    z.groundTiles[i] = t;
                }
            }
        }
        if (expStr.size() == z.explored.size()) {
            for (int i = 0; i < expStr.size(); ++i) {
                z.explored[i] = (expStr[i] == QLatin1Char('1'));
            }
        }
        QJsonArray chestArr = zo[QStringLiteral("chests")].toArray();
        for (int i = 0; i < qMin(chestArr.size(), z.chests.size()); ++i) {
            ChestData& ch = z.chests[i];
            ch.opened = chestArr[i].toBool();
            // Older saves have plain floor where some closed chests should be.
            z.setTile(ch.x, ch.y, ch.opened ? TileType::ChestOpen : TileType::ChestClosed);
        }
        QJsonArray itemArr = zo[QStringLiteral("items")].toArray();
        for (int i = 0; i < qMin(itemArr.size(), z.items.size()); ++i) {
            z.items[i].picked = itemArr[i].toBool();
        }
        QJsonArray npcVis = zo[QStringLiteral("npcVisible")].toArray();
        for (int i = 0; i < qMin(npcVis.size(), z.npcs.size()); ++i) {
            z.npcs[i].visible = npcVis[i].toBool();
        }
        QJsonArray monArr = zo[QStringLiteral("monsters")].toArray();
        for (const QJsonValue& mv : monArr) {
            QJsonObject mo = mv.toObject();
            QString mid = mo[QStringLiteral("id")].toString();
            for (const Monster& spawned : { makeSeraphinaDuelMonster(), makeMistveilAmbusher() }) {
                if (spawned.id == mid) z.monsters.append(spawned);
            }
            for (Monster& m : z.monsters) {
                if (m.id == mid) {
                    m.x = mo[QStringLiteral("x")].toInt(m.x);
                    m.y = mo[QStringLiteral("y")].toInt(m.y);
                    m.hp = mo[QStringLiteral("hp")].toInt(m.hp);
                    m.alive = mo[QStringLiteral("alive")].toBool(m.alive);
                    m.stunTurns = mo[QStringLiteral("stunTurns")].toInt(0);
                    break;
                }
            }
        }
    }

    // Saved games record the quest flag while NPC positions come from the map template.
    if (hasFlag(QStringLiteral("marta_cured"))) {
        MapZone& harbor = m_zones[QStringLiteral("harborwatch")];
        for (NPC& npc : harbor.npcs) {
            if (npc.id == QStringLiteral("marta")) {
                standMartaBesideBed(harbor, npc);
                break;
            }
        }
    }
    movePlayerOutOfBasin();
    m_partyTrail = { QPoint(m_playerX, m_playerY) };
    computeVisibility();
    emit zoneChanged(currentZone().name, currentZone().subtitle);
    logStyled(QStringLiteral("成功讀取冒險進度！"), QStringLiteral("#25537a"));
    emit stateChanged();
    return true;
}
