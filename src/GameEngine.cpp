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
#include <QSize>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>

namespace {

int clampInt(int v, int lo, int hi) {
    return qMax(lo, qMin(hi, v));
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
    m_locale = WorldData::defaultLocale();
    m_story = WorldData::loadStoryData(m_locale);
    m_itemDb = WorldData::createItems(m_locale);
    m_spellDb = WorldData::createSpells(m_locale);
    newGame();
}

void GameEngine::newGame() {
    endDialogue();
    m_knownZoneIds = WorldData::listZoneIds();
    m_zones.clear();
    m_party = WorldData::createInitialParty(m_locale);
    m_quests = WorldData::createInitialQuests(m_locale);
    m_flags.clear();
    m_inventory = m_story.start.inventory;

    m_currentZoneId = m_story.start.zoneId;
    m_playerX = m_story.start.x;
    m_playerY = m_story.start.y;
    m_facing = m_story.start.facing;
    m_partyTrail = { QPoint(m_playerX, m_playerY) };
    m_gold = m_story.start.gold;
    m_gameMinutes = m_story.start.gameMinutes;
    m_torchTurns = m_story.start.torchTurns;
    m_combatMode = false;
    m_commandMode = CommandMode::Explore;
    m_activePartyIndex = 0;
    m_selectedSpell = m_story.start.selectedSpell;
    m_gameWon = false;
    m_partyDefeated = false;
    m_floatingTexts.clear();
    m_spellEffects.clear();

    ensureZoneLoaded(m_currentZoneId);
    currentZoneMutable().updateActiveChunks(m_playerX, m_playerY, 1);
    computeVisibility();
    emit zoneChanged(currentZone().name, currentZone().subtitle);
    for (const OpeningLogLine& line : m_story.openingLogLines) {
        logStyled(line.text, line.color);
    }
    emit stateChanged();
}

MapZone* GameEngine::ensureZoneLoaded(const QString& zoneId) {
    auto it = m_zones.find(zoneId);
    if (it != m_zones.end()) return &it.value();
    if (!m_knownZoneIds.contains(zoneId)) return nullptr;
    MapZone z = WorldData::loadZone(zoneId, m_locale, true);
    if (z.id.isEmpty() || z.tiles.isEmpty()) return nullptr;
    // Catch up with whatever happened before entering this zone.
    applyStoryProgress(z);
    applyStateHooksForZone(z, true);
    // QMap nodes are stable, so references to other zones survive this.
    return &m_zones.insert(zoneId, z).value();
}

void GameEngine::applyStoryProgress(MapZone& zone) {
    for (const RecruitSpec& spec : m_story.recruits) {
        if (spec.flag.isEmpty() || !hasFlag(spec.flag) || spec.hideNpcZone != zone.id) continue;
        for (NPC& n : zone.npcs) {
            if (n.id == spec.hideNpcId) n.visible = false;
        }
    }
    for (const PuzzleRule& rule : m_story.puzzles) {
        if (rule.setFlag.isEmpty() || !hasFlag(rule.setFlag)) continue;
        zone.ensureAllChunksLoaded();
        // Two puzzles open the same kind of barrier, so only touch the zone that holds the switches.
        if (!zone.tiles.contains(rule.offTile) && !zone.tiles.contains(rule.onTile)) continue;
        for (int y = 0; y < zone.height; ++y) {
            for (int x = 0; x < zone.width; ++x) {
                if (zone.tileAt(x, y) == rule.offTile) zone.setTile(x, y, rule.onTile);
                else if (zone.tileAt(x, y) == rule.replaceTile) zone.setTile(x, y, rule.withTile);
            }
        }
    }
}

void GameEngine::setLocale(const QString& locale) {
    if (locale.isEmpty() || locale == m_locale) return;
    endDialogue();
    m_locale = locale;
    WorldData::applyLocaleToWorld(m_locale, m_zones, m_party, m_quests, m_itemDb, m_spellDb, m_story);
    for (MapZone& zone : m_zones) applyStateHooksForZone(zone, false);
    emit localeChanged(m_locale);
    emit zoneChanged(currentZone().name, currentZone().subtitle);
    emit stateChanged();
}

CinematicSpec GameEngine::cinematic(const QString& id) const {
    return m_story.cinematics.value(id);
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
    if (dl > 0.65) return qMax(z.baseLightRadius, 14);
    return (m_torchTurns > 0) ? qMax(7, z.baseLightRadius - 1) : 5;
}

QString GameEngine::timeOfDayString() const {
    int minuteOfDay = ((m_gameMinutes % 1440) + 1440) % 1440;
    int h = minuteOfDay / 60;
    int m = minuteOfDay % 60;
    QString phase;
    if (h >= 5 && h < 8) phase = sysText(QStringLiteral("phase_dawn"));
    else if (h >= 8 && h < 12) phase = sysText(QStringLiteral("phase_morning"));
    else if (h >= 12 && h < 17) phase = sysText(QStringLiteral("phase_afternoon"));
    else if (h >= 17 && h < 20) phase = sysText(QStringLiteral("phase_dusk"));
    else phase = sysText(QStringLiteral("phase_night"));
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
    logStyled(enabled ? sysText(QStringLiteral("mode_combat_on"))
                      : sysText(QStringLiteral("mode_combat_off")),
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
        logStyled(sysText(QStringLiteral("spell_prepared")).arg(m_spellDb[spellId].name), QStringLiteral("#205482"));
    }
    emit stateChanged();
}

void GameEngine::advanceTime(int minutes) {
    m_gameMinutes += minutes;
    if (currentZone().isDungeon || daylightFactor() < 0.65) {
        if (m_torchTurns > 0) {
            --m_torchTurns;
            if (m_torchTurns == 0) {
                logStyled(sysText(QStringLiteral("torch_out")), QStringLiteral("#85471c"));
            }
        }
    }
}

bool GameEngine::tryPortal(int x, int y) {
    const Portal* p = portalAt(x, y);
    if (!p) return false;
    if (!p->requiredFlag.isEmpty() && !hasFlag(p->requiredFlag)) {
        logStyled(p->lockedMessage, QStringLiteral("#8f2626"));
        spawnFloating(x, y, sysText(QStringLiteral("portal_locked_floating")), QColor(255, 160, 120));
        return false;
    }
    // Load the target before changing anything, so that a missing map leaves the player where they are.
    MapZone* target = ensureZoneLoaded(p->targetZoneId);
    if (!target) return false;

    m_currentZoneId = p->targetZoneId;
    m_playerX = p->targetX;
    m_playerY = p->targetY;
    m_partyTrail = { QPoint(m_playerX, m_playerY) };
    m_commandMode = CommandMode::Explore;
    if (!m_activeNpcId.isEmpty()) {
        endDialogue();
    }
    target->updateActiveChunks(m_playerX, m_playerY, 1);
    computeVisibility();
    emit zoneChanged(currentZone().name, currentZone().subtitle);
    logStyled(sysText(QStringLiteral("zone_arrived")).arg(currentZone().name, currentZone().subtitle), QStringLiteral("#25537a"));
    for (const ZoneEnterRule& rule : m_story.zoneEnterEvents) {
        if (rule.zoneId != m_currentZoneId) continue;
        if (!rule.forbidFlag.isEmpty() && hasFlag(rule.forbidFlag)) continue;
        if (!rule.requireFlag.isEmpty() && !hasFlag(rule.requireFlag)) continue;
        executeStoryActions(rule.actions);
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
        logStyled(sysText(QStringLiteral("bump_npc")).arg(npc->name), QStringLiteral("#5b4631"));
        return false;
    }

    TileType t = z.tileAt(nx, ny);
    // Auto-open closed door on bump
    if (t == TileType::DoorClosed) {
        z.setTile(nx, ny, TileType::DoorOpen);
        logStyled(sysText(QStringLiteral("door_push_open")), QStringLiteral("#4c3e2a"));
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
            logStyled(sysText(QStringLiteral("barrier_blocked")), QStringLiteral("#3a5f82"));
        } else if (t == TileType::PortcullisClosed) {
            logStyled(sysText(QStringLiteral("portcullis_blocked")), QStringLiteral("#6b5239"));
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

    z.updateActiveChunks(m_playerX, m_playerY, 1);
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
    // Out of sight there may be a hidden monster, or a chunk that still holds placeholder tiles.
    if (!isTileVisible(tx, ty)) {
        logStyled(sysText(QStringLiteral("look_tile")).arg(sysText(QStringLiteral("unknown_shadow"))), QStringLiteral("#5b4631"));
        return;
    }
    if (const Monster* m = monsterAt(tx, ty)) {
        logStyled(sysText(QStringLiteral("look_monster"))
                      .arg(m->name).arg(m->hp).arg(m->maxHp).arg(m->lookDescription), QStringLiteral("#8f2626"));
        return;
    }
    if (const NPC* npc = npcAt(tx, ty)) {
        logStyled(sysText(QStringLiteral("look_npc"))
                      .arg(npc->name, npc->role, npc->lookDescription), QStringLiteral("#275b80"));
        return;
    }
    if (const MapItem* mi = mapItemAt(tx, ty)) {
        if (m_itemDb.contains(mi->itemId)) {
            const Item& it = m_itemDb[mi->itemId];
            logStyled(sysText(QStringLiteral("look_item"))
                          .arg(it.name).arg(mi->quantity).arg(it.description), QStringLiteral("#6a4e1c"));
            return;
        }
    }
    if (const ChestData* ch = chestAt(tx, ty)) {
        logStyled(sysText(QStringLiteral("look_chest"))
                      .arg(ch->description, ch->opened ? sysText(QStringLiteral("chest_empty_suffix")) : sysText(QStringLiteral("chest_closed_suffix"))),
                  QStringLiteral("#6a4e1c"));
        return;
    }
    for (const SignData& s : z.signs) {
        if (s.x == tx && s.y == ty) {
            logStyled(sysText(QStringLiteral("look_sign")).arg(s.text), QStringLiteral("#4f381b"));
            return;
        }
    }
    if (const Portal* p = portalAt(tx, ty)) {
        logStyled(sysText(QStringLiteral("look_portal")).arg(p->description), QStringLiteral("#25537a"));
        return;
    }
    QStringList objDescs;
    for (const MapObject& obj : z.objects) {
        if (obj.x == tx && obj.y == ty && !obj.lookDescription.isEmpty()) {
            objDescs << obj.lookDescription;
        }
    }
    if (!objDescs.isEmpty()) {
        logStyled(sysText(QStringLiteral("look_tile_with_objs")).arg(tileName(z.tileAt(tx, ty)), objDescs.join(QStringLiteral(" "))), QStringLiteral("#5b4631"));
        return;
    }
    logStyled(sysText(QStringLiteral("look_tile")).arg(tileName(z.tileAt(tx, ty))), QStringLiteral("#5b4631"));
}

void GameEngine::getItemAt(int tx, int ty) {
    MapZone& z = currentZoneMutable();
    if (manhattan(m_playerX, m_playerY, tx, ty) > 2) {
        logStyled(sysText(QStringLiteral("get_too_far")), QStringLiteral("#6b5239"));
        return;
    }
    if (!canPlayerReach(tx, ty)) {
        logStyled(sysText(QStringLiteral("get_blocked")), QStringLiteral("#6b5239"));
        return;
    }
    for (MapItem& mi : z.items) {
        if (!mi.picked && mi.x == tx && mi.y == ty) {
            mi.picked = true;
            addItem(mi.itemId, mi.quantity);
            QString name = m_itemDb.value(mi.itemId).name;
            logStyled(sysText(QStringLiteral("get_picked")).arg(name).arg(mi.quantity), QStringLiteral("#2f6b48"));
            spawnFloating(tx, ty, QStringLiteral("+%1").arg(name), QColor(120, 240, 150));
            emit stateChanged();
            return;
        }
    }
    if (chestAt(tx, ty)) {
        openChest(tx, ty);
        return;
    }
    logStyled(sysText(QStringLiteral("get_none")), QStringLiteral("#5b4631"));
}

void GameEngine::openChest(int x, int y) {
    MapZone& z = currentZoneMutable();
    for (ChestData& ch : z.chests) {
        if (ch.x == x && ch.y == y) {
            if (ch.opened) {
                logStyled(sysText(QStringLiteral("chest_already_empty")), QStringLiteral("#5b4631"));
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
                gotNames << sysText(QStringLiteral("gold_amount")).arg(ch.gold);
            }
            logStyled(sysText(QStringLiteral("chest_opened")).arg(gotNames.join(sysText(QStringLiteral("list_sep")))), QStringLiteral("#875d12"));
            spawnFloating(x, y, sysText(QStringLiteral("chest_floating")), QColor(255, 224, 96));
            emit stateChanged();
            return;
        }
    }
}

void GameEngine::toggleLever(int x, int y) {
    activatePuzzleTile(x, y, QStringLiteral("lever"));
}

void GameEngine::activateMoonStatue(int x, int y) {
    activatePuzzleTile(x, y, QStringLiteral("moon_statue"));
}

void GameEngine::activateSevenStarPillar(int x, int y) {
    activatePuzzleTile(x, y, QStringLiteral("seven_star_pillar"));
}

void GameEngine::activatePuzzleTile(int x, int y, const QString& puzzleId) {
    const PuzzleRule* rule = nullptr;
    for (const PuzzleRule& p : m_story.puzzles) {
        if (p.id == puzzleId) { rule = &p; break; }
    }
    if (!rule) return;

    MapZone& z = currentZoneMutable();
    z.ensureAllChunksLoaded(); // the other switches and the gate may be far away
    if (z.tileAt(x, y) == rule->onTile) {
        logStyled(m_story.message(rule->logAlreadyKey), rule->logAlreadyColor);
        return;
    }
    z.setTile(x, y, rule->onTile);
    int remaining = 0;
    for (TileType t : z.tiles) {
        if (t == rule->offTile) ++remaining;
    }
    if (rule->fxColor.isValid()) spawnSpellFx(x, y, rule->fxColor, 1);
    if (!rule->floatingKey.isEmpty()) {
        spawnFloating(x, y, m_story.message(rule->floatingKey), rule->floatingColor);
    }
    if (remaining == 0) {
        for (int i = 0; i < z.tiles.size(); ++i) {
            if (z.tiles[i] == rule->replaceTile) {
                z.tiles[i] = rule->withTile;
            }
        }
        if (!rule->setFlag.isEmpty()) setFlag(rule->setFlag);
        logStyled(m_story.message(rule->logDoneKey), rule->logDoneColor);
    } else {
        QString stepMsg = m_story.message(rule->logStepKey);
        if (stepMsg.contains(QStringLiteral("%1"))) stepMsg = stepMsg.arg(remaining);
        logStyled(stepMsg, rule->logStepColor);
    }
    computeVisibility();
    emit stateChanged();
}

void GameEngine::useTile(int tx, int ty) {
    MapZone& z = currentZoneMutable();
    if (manhattan(m_playerX, m_playerY, tx, ty) > 2) {
        logStyled(sysText(QStringLiteral("use_too_far")), QStringLiteral("#6b5239"));
        return;
    }
    if (!canPlayerReach(tx, ty)) {
        logStyled(sysText(QStringLiteral("use_blocked")), QStringLiteral("#6b5239"));
        return;
    }
    TileType t = z.tileAt(tx, ty);
    if (t == TileType::DoorClosed) {
        z.setTile(tx, ty, TileType::DoorOpen);
        logStyled(sysText(QStringLiteral("door_opened")), QStringLiteral("#4c3e2a"));
    } else if (t == TileType::DoorOpen) {
        z.setTile(tx, ty, TileType::DoorClosed);
        logStyled(sysText(QStringLiteral("door_closed")), QStringLiteral("#4c3e2a"));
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
        else logStyled(sysText(QStringLiteral("use_portal_hint")), QStringLiteral("#25537a"));
    } else if (mapItemAt(tx, ty)) {
        getItemAt(tx, ty);
    } else {
        logStyled(sysText(QStringLiteral("use_nothing")), QStringLiteral("#5b4631"));
    }
    computeVisibility();
    emit stateChanged();
}

void GameEngine::damageMonster(Monster& monster, int damage, const QString& sourceLabel) {
    int actual = qMax(1, damage);
    monster.hp = qMax(0, monster.hp - actual);
    spawnFloating(monster.x, monster.y, QStringLiteral("-%1").arg(actual), QColor(255, 110, 96));
    logStyled(sysText(QStringLiteral("damage_monster")).arg(sourceLabel, monster.name).arg(actual), QStringLiteral("#8f2626"));
    if (monster.hp <= 0) {
        handleMonsterDefeat(monster);
    }
}

void GameEngine::handleMonsterDefeat(Monster& monster) {
    monster.alive = false;
    logStyled(sysText(QStringLiteral("defeat_monster"))
                  .arg(monster.name).arg(monster.xpReward).arg(monster.goldReward), QStringLiteral("#875d12"));
    awardPartyXpAndGold(monster.xpReward, monster.goldReward);

    if (!monster.dropItemId.isEmpty()) {
        addItem(monster.dropItemId, 1);
        logStyled(sysText(QStringLiteral("loot_obtained")).arg(m_itemDb.value(monster.dropItemId).name), QStringLiteral("#2f6b48"));
    }

    m_defeatedBossTags.append(monster.bossTag);
}

// Story events may add monsters and party members. Run them only once the attack or spell no
// longer holds references into those lists.
void GameEngine::resolveDefeatEvents() {
    if (m_defeatedBossTags.isEmpty()) return;
    const QStringList defeated = m_defeatedBossTags;
    m_defeatedBossTags.clear();
    for (const QString& bossTag : defeated) {
        for (const BossDefeatRule& rule : m_story.bossDefeatEvents) {
            if (rule.bossTag == bossTag) executeStoryActions(rule.actions);
        }
    }

    if (!m_gameWon && !m_story.victory.requiredFlags.isEmpty()) {
        bool allMet = true;
        for (const QString& flag : m_story.victory.requiredFlags) {
            if (!hasFlag(flag)) { allMet = false; break; }
        }
        if (allMet) {
            m_gameWon = true;
            if (!m_story.victory.completeQuest.isEmpty()) completeQuest(m_story.victory.completeQuest);
            logStyled(m_story.message(m_story.victory.logKey), m_story.victory.logColor);
            emit victoryAchieved();
        }
    }
}

void GameEngine::attackAtTile(int tx, int ty) {
    if (m_party.isEmpty()) return;
    MapZone& z = currentZoneMutable();
    if (manhattan(m_playerX, m_playerY, tx, ty) > 2) {
        logStyled(sysText(QStringLiteral("attack_too_far")), QStringLiteral("#6b5239"));
        return;
    }
    if (!canPlayerReach(tx, ty)) {
        logStyled(sysText(QStringLiteral("attack_blocked")), QStringLiteral("#6b5239"));
        return;
    }

    Character& attacker = m_party[clampInt(m_activePartyIndex, 0, m_party.size() - 1)];
    if (attacker.hp <= 0) {
        logStyled(sysText(QStringLiteral("member_ko_attack")).arg(attacker.name), QStringLiteral("#8f2626"));
        return;
    }

    for (Monster& m : z.monsters) {
        if (m.alive && m.x == tx && m.y == ty) {
            int variance = QRandomGenerator::global()->bounded(-2, 5);
            int dmg = attacker.totalAtk(m_itemDb) - m.def / 2 + variance;
            spawnSpellFx(tx, ty, QColor(255, 224, 152), 1);
            damageMonster(m, dmg, attacker.name);
            resolveDefeatEvents();
            advanceTime(2);
            processMonsterTurns();
            emit stateChanged();
            return;
        }
    }
    logStyled(sysText(QStringLiteral("attack_miss")), QStringLiteral("#5b4631"));
}

void GameEngine::castSpellAt(int tx, int ty) {
    if (m_party.isEmpty() || !m_spellDb.contains(m_selectedSpell)) return;
    Character& caster = m_party[clampInt(m_activePartyIndex, 0, m_party.size() - 1)];
    if (caster.hp <= 0) {
        logStyled(sysText(QStringLiteral("member_ko_cast")).arg(caster.name), QStringLiteral("#8f2626"));
        return;
    }
    if (!caster.spells.contains(m_selectedSpell)) {
        if (!caster.spells.isEmpty()) m_selectedSpell = caster.spells.first();
        else {
            logStyled(sysText(QStringLiteral("no_spells")).arg(caster.name), QStringLiteral("#5b4631"));
            return;
        }
    }

    const Spell& sp = m_spellDb[m_selectedSpell];
    if (caster.mp < sp.mpCost) {
        logStyled(sysText(QStringLiteral("not_enough_mp")).arg(sp.name).arg(sp.mpCost), QStringLiteral("#25537a"));
        return;
    }
    if (sp.goldCost > 0 && m_gold < sp.goldCost) {
        logStyled(sysText(QStringLiteral("not_enough_gold")).arg(sp.name).arg(sp.goldCost), QStringLiteral("#875d12"));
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
        logStyled(sysText(QStringLiteral("spell_heal_party")).arg(caster.name, sp.name).arg(healAmount), QStringLiteral("#2f6b48"));
    } else if (sp.targetType == SpellTargetType::AllEnemies) {
        spawnSpellFx(m_playerX, m_playerY, sp.effectColor, 3);
        int hitCount = 0;
        MapZone& z = currentZoneMutable();
        for (Monster& m : z.monsters) {
            if (m.alive && manhattan(m_playerX, m_playerY, m.x, m.y) <= sp.range + 2 && canPlayerReach(m.x, m.y)) {
                int dmg = sp.power + intBonus - m.def / 3 + QRandomGenerator::global()->bounded(0, 6);
                damageMonster(m, dmg, sysText(QStringLiteral("spell_source_fmt")).arg(caster.name, sp.name));
                if (m.alive && sp.stuns) {
                    m.stunTurns = 2;
                    logStyled(sysText(QStringLiteral("monster_stunned")).arg(m.name), QStringLiteral("#275b80"));
                }
                ++hitCount;
            }
        }
        if (hitCount == 0) {
            logStyled(sysText(QStringLiteral("spell_no_enemies")).arg(caster.name, sp.name), QStringLiteral("#5b4631"));
        }
    } else {
        if (manhattan(m_playerX, m_playerY, tx, ty) > sp.range + 1) {
            logStyled(sysText(QStringLiteral("spell_out_of_range")), QStringLiteral("#6b5239"));
            caster.mp += sp.mpCost;
            m_gold += sp.goldCost;
            return;
        }
        if (!canPlayerReach(tx, ty)) {
            logStyled(sysText(QStringLiteral("spell_blocked")), QStringLiteral("#6b5239"));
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
                damageMonster(m, dmg, sysText(QStringLiteral("spell_source_fmt")).arg(caster.name, sp.name));
                if (m.alive && sp.stuns) {
                    m.stunTurns = 2;
                    spawnFloating(m.x, m.y, sysText(QStringLiteral("stun_floating")), QColor(140, 232, 255));
                }
                hit = true;
                break;
            }
        }
        if (!hit) {
            logStyled(sysText(QStringLiteral("spell_empty_tile")).arg(caster.name, sp.name), QStringLiteral("#5b4631"));
        }
    }

    resolveDefeatEvents();
    advanceTime(2);
    processMonsterTurns();
    emit stateChanged();
}

void GameEngine::tickMonsterRespawns() {
    MapZone& z = currentZoneMutable();
    for (Monster& m : z.monsters) {
        if (m.alive || m.respawnTurns <= 0 || !m.bossTag.isEmpty()) continue;
        if (m.spawnX < 0 || m.spawnY < 0) continue;
        ++m.deadTurns;
        if (m.deadTurns < m.respawnTurns) continue;
        if (manhattan(m.spawnX, m.spawnY, m_playerX, m_playerY) < 8) continue;
        if (!z.inBounds(m.spawnX, m.spawnY)) continue;
        if (!isTileWalkable(z.tileAt(m.spawnX, m.spawnY))) continue;
        bool occupied = (m_playerX == m.spawnX && m_playerY == m.spawnY) ||
                        npcAt(m.spawnX, m.spawnY) != nullptr ||
                        monsterAt(m.spawnX, m.spawnY) != nullptr;
        if (!occupied) {
            for (const MapObject& obj : z.objects) {
                if (obj.blocksMovement && obj.x == m.spawnX && obj.y == m.spawnY) { occupied = true; break; }
            }
        }
        if (occupied) continue;
        m.x = m.spawnX;
        m.y = m.spawnY;
        m.hp = m.maxHp;
        m.stunTurns = 0;
        m.deadTurns = 0;
        m.alive = true;
    }
}

void GameEngine::processMonsterTurns() {
    if (m_gameWon || m_partyDefeated) return;
    tickMonsterRespawns();
    MapZone& z = currentZoneMutable();
    for (Monster& m : z.monsters) {
        if (!m.alive || !m.hostile) continue;
        if (!z.isTileInActiveChunk(m.x, m.y)) continue;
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
    logStyled(sysText(QStringLiteral("monster_attack")).arg(attackerName, target.name).arg(actual), QStringLiteral("#9e2626"));
    if (target.hp == 0) {
        logStyled(sysText(QStringLiteral("member_ko")).arg(target.name), QStringLiteral("#7a1c1c"));
    }
    checkPartyDefeat();
}

void GameEngine::checkPartyDefeat() {
    for (const Character& c : m_party) {
        if (c.hp > 0) return;
    }
    m_partyDefeated = true;
    logStyled(sysText(QStringLiteral("party_defeated")), QStringLiteral("#7a1c1c"));
    emit partyDefeated();
}

void GameEngine::awardPartyXpAndGold(int xp, int goldAmount) {
    m_gold += goldAmount;
    for (Character& c : m_party) {
        if (c.hp > 0 && c.gainXp(xp)) {
            logStyled(sysText(QStringLiteral("level_up")).arg(c.name).arg(c.level), QStringLiteral("#875d12"));
            spawnFloating(m_playerX, m_playerY, QStringLiteral("LV UP!"), QColor(255, 232, 92));
        }
    }
}

void GameEngine::reviveAtInn() {
    m_partyDefeated = false;
    m_gold /= 2;
    if (ensureZoneLoaded(m_story.start.reviveZoneId)) {
        m_currentZoneId = m_story.start.reviveZoneId;
        m_playerX = m_story.start.reviveX;
        m_playerY = m_story.start.reviveY;
    }
    m_partyTrail = { QPoint(m_playerX, m_playerY) };
    for (Character& c : m_party) {
        c.hp = c.maxHp;
        c.mp = c.maxMp;
    }
    currentZoneMutable().updateActiveChunks(m_playerX, m_playerY, 1);
    computeVisibility();
    emit zoneChanged(currentZone().name, currentZone().subtitle);
    logStyled(sysText(QStringLiteral("revived_at_inn")), QStringLiteral("#25537a"));
    emit stateChanged();
}

NPC* GameEngine::findNpcByIdMutable(const QString& npcId) {
    MapZone& z = currentZoneMutable();
    for (NPC& npc : z.npcs) {
        if (npc.id == npcId) return &npc;
    }
    return nullptr;
}

void GameEngine::moveNpcBesideTile(MapZone& zone, NPC& npc, const QVector<QPoint>& offsets,
                                   const QString& newSpriteId, const QString& npcState) {
    zone.ensureAllChunksLoaded();
    const QPoint origin(npc.x, npc.y);
    const QPoint player(m_playerX, m_playerY);
    const bool playerInZone = zone.id == m_currentZoneId;
    for (const QPoint offset : offsets) {
        const QPoint at = origin + offset;
        if ((playerInZone && at == player) || !isTileWalkable(zone.tileAt(at.x(), at.y()))) continue;
        npc.x = at.x();
        npc.y = at.y();
        break;
    }
    if (!newSpriteId.isEmpty()) npc.spriteId = newSpriteId;
    npc.facing = playerInZone ? directionTo(npc.x, npc.y, player.x(), player.y()) : Direction::South;
    if (!npcState.isEmpty() && npc.states.contains(npcState)) {
        const NpcStateText& st = npc.states.value(npcState);
        if (!st.greeting.isEmpty()) npc.greeting = st.greeting;
        if (!st.lookDescription.isEmpty()) npc.lookDescription = st.lookDescription;
    }
}

void GameEngine::applyStateHooksForZone(MapZone& zone, bool movePositions) {
    for (const NpcStateHook& hook : m_story.stateHooks) {
        if (!hasFlag(hook.requiredFlag) || hook.zoneId != zone.id) continue;
        for (NPC& npc : zone.npcs) {
            if (npc.id != hook.npcId) continue;
            if (movePositions) {
                moveNpcBesideTile(zone, npc, hook.besideOffsets, hook.spriteId, hook.npcState);
            } else {
                if (!hook.spriteId.isEmpty()) npc.spriteId = hook.spriteId;
                if (!hook.npcState.isEmpty() && npc.states.contains(hook.npcState)) {
                    const NpcStateText& st = npc.states.value(hook.npcState);
                    if (!st.greeting.isEmpty()) npc.greeting = st.greeting;
                    if (!st.lookDescription.isEmpty()) npc.lookDescription = st.lookDescription;
                }
            }
            break;
        }
    }
}

void GameEngine::talkAtTile(int tx, int ty) {
    if (const NPC* npc = npcAt(tx, ty)) {
        if (manhattan(m_playerX, m_playerY, tx, ty) > 3) {
            logStyled(sysText(QStringLiteral("talk_too_far")).arg(npc->name), QStringLiteral("#6b5239"));
            return;
        }
        if (!canPlayerReach(tx, ty)) {
            logStyled(sysText(QStringLiteral("talk_blocked")).arg(npc->name), QStringLiteral("#6b5239"));
            return;
        }
        talkToNpc(npc->id);
        return;
    }
    logStyled(sysText(QStringLiteral("talk_none")), QStringLiteral("#5b4631"));
}

void GameEngine::talkToNpc(const QString& npcId) {
    NPC* npc = findNpcByIdMutable(npcId);
    if (!npc || !npc->visible) return;
    m_activeNpcId = npcId;
    npc->facing = directionTo(npc->x, npc->y, m_playerX, m_playerY); // 轉身面向玩家
    const QString startTpl = m_story.message(QStringLiteral("dialogue_start_log"),
                                             QStringLiteral("<b>%1</b> (%2):"));
    logStyled(startTpl.arg(npc->name, npc->role), QStringLiteral("#25537a"));
    logStyled(npc->greeting, QStringLiteral("#2d1d10"));
    emit dialogueStarted(*npc, npc->greeting);
    emit stateChanged();
}

void GameEngine::submitDialogueKeyword(const QString& rawKeyword) {
    NPC* npc = findNpcByIdMutable(m_activeNpcId);
    if (!npc) return;

    const QString trimmed = rawKeyword.trimmed();
    if (trimmed.isEmpty()) return;

    const QString lower = trimmed.toLower();
    const QString topicId = npc->aliases.value(lower, trimmed);

    if (topicId == QStringLiteral("bye")) {
        const QString byeText = npc->keywords.value(QStringLiteral("bye"), m_story.defaultFarewell);
        const QString byeTpl = m_story.message(QStringLiteral("dialogue_bye_log"),
                                               QStringLiteral("<b>%1</b>: %2"));
        logStyled(byeTpl.arg(npc->name, byeText), QStringLiteral("#4c3e2a"));
        endDialogue();
        return;
    }

    QString reply;
    bool handled = false;
    for (const DialogueEventRule& rule : m_story.dialogueEvents) {
        if ((rule.trigger != npc->specialTrigger && rule.trigger != npc->id) || rule.topic != topicId) {
            continue;
        }
        for (const DialogueEventBranch& br : rule.branches) {
            if (!br.requireFlag.isEmpty() && !hasFlag(br.requireFlag)) continue;
            if (!br.forbidFlag.isEmpty() && hasFlag(br.forbidFlag)) continue;
            if (!br.requireItem.isEmpty() && !hasItem(br.requireItem)) continue;

            if (br.endDialogue) {
                reply = npc->eventReplies.value(br.replyKey);
                const QString byeTpl = m_story.message(QStringLiteral("dialogue_bye_log"),
                                                       QStringLiteral("<b>%1</b>: %2"));
                logStyled(byeTpl.arg(npc->name, reply),
                          br.logColor.isEmpty() ? QStringLiteral("#8f2626") : br.logColor);
                emit dialogueUpdated(*npc, reply);
                endDialogue();
                executeStoryActions(br.actions, npc);
                return;
            }
            executeStoryActions(br.actions, npc);
            reply = npc->eventReplies.value(br.replyKey);
            handled = true;
            break;
        }
        if (handled) break;
    }

    if (!handled) {
        if (npc->keywords.contains(topicId)) {
            reply = npc->keywords.value(topicId);
        } else {
            const QString tpl = m_story.unknownTopicTemplate.isEmpty()
                ? QStringLiteral("%1?")
                : m_story.unknownTopicTemplate;
            reply = tpl.arg(trimmed);
        }
    }

    const QString label = npc->topicLabels.value(topicId, trimmed);
    const QString askTpl = m_story.message(QStringLiteral("dialogue_ask_log"),
                                           QStringLiteral("[%1] → <b>%2</b>: %3"));
    logStyled(askTpl.arg(label, npc->name, reply), QStringLiteral("#2d1d10"));
    emit dialogueUpdated(*npc, reply);
    emit stateChanged();
}

void GameEngine::endDialogue() {
    if (m_activeNpcId.isEmpty()) return;
    m_activeNpcId.clear();
    emit dialogueEnded();
    emit stateChanged();
}

void GameEngine::executeStoryActions(const QVector<StoryAction>& actions, NPC* contextNpc) {
    for (const StoryAction& a : actions) {
        if (a.type == QStringLiteral("removeItem")) {
            removeItem(a.targetId, a.qty);
        } else if (a.type == QStringLiteral("addItem")) {
            addItem(a.targetId, a.qty);
        } else if (a.type == QStringLiteral("setFlag")) {
            setFlag(a.targetId);
        } else if (a.type == QStringLiteral("completeQuest")) {
            completeQuest(a.targetId);
        } else if (a.type == QStringLiteral("learnSpell")) {
            SpellId sid = SpellId::GaleStep;
            if (spellIdFromName(a.targetId, &sid) && a.partyIndex >= 0 && a.partyIndex < m_party.size()) {
                if (!m_party[a.partyIndex].spells.contains(sid)) {
                    m_party[a.partyIndex].spells.prepend(sid);
                }
                if (a.selectSpell) m_selectedSpell = sid;
            }
        } else if (a.type == QStringLiteral("recruit")) {
            recruitCharacter(a.targetId);
        } else if (a.type == QStringLiteral("spawnMonster")) {
            if (!a.onceFlag.isEmpty() && hasFlag(a.onceFlag)) continue;
            MapZone* zone = ensureZoneLoaded(a.zoneId.isEmpty() ? m_currentZoneId : a.zoneId);
            if (!zone || !m_story.spawnedMonsters.contains(a.targetId)) continue;
            if (!a.onceFlag.isEmpty()) setFlag(a.onceFlag);
            MapZone& z = *zone;
            bool exists = false;
            for (const Monster& m : z.monsters) {
                if (m.id == a.targetId) { exists = true; break; }
            }
            if (!exists) z.monsters.append(m_story.spawnedMonsters.value(a.targetId));
        } else if (a.type == QStringLiteral("spawnMonsterAtNpc")) {
            if (!m_story.spawnedMonsters.contains(a.targetId)) continue;
            MapZone& z = currentZoneMutable();
            Monster spawned = m_story.spawnedMonsters.value(a.targetId);
            if (contextNpc) {
                if (a.hideNpc) contextNpc->visible = false;
                // Fight from her own tile: any other tile might be taken, even by the player.
                spawned.x = contextNpc->x;
                spawned.y = contextNpc->y;
            }
            bool exists = false;
            for (const Monster& m : z.monsters) {
                if (m.id == spawned.id || (!spawned.bossTag.isEmpty() && m.bossTag == spawned.bossTag)) {
                    exists = true;
                    break;
                }
            }
            if (!exists) z.monsters.append(spawned);
        } else if (a.type == QStringLiteral("moveNpcBesideTile")) {
            if (contextNpc) {
                moveNpcBesideTile(currentZoneMutable(), *contextNpc, a.offsets, a.spriteId, a.npcState);
            }
        } else if (a.type == QStringLiteral("fullHealParty")) {
            for (Character& c : m_party) { c.hp = c.maxHp; c.mp = c.maxMp; }
        } else if (a.type == QStringLiteral("setCombatMode")) {
            setCombatMode(a.enabled);
        } else if (a.type == QStringLiteral("floating")) {
            spawnFloating(m_playerX, m_playerY, m_story.message(a.textKey, a.textKey), QColor(a.color));
        } else if (a.type == QStringLiteral("log")) {
            logStyled(m_story.message(a.textKey, a.textKey),
                      a.color.isEmpty() ? QStringLiteral("#2d1d10") : a.color);
        } else if (a.type == QStringLiteral("endDialogue")) {
            endDialogue();
        }
    }
}

void GameEngine::recruitCharacter(const QString& recruitId) {
    auto it = m_story.recruits.constFind(recruitId);
    if (it == m_story.recruits.constEnd()) return;
    const RecruitSpec& spec = it.value();
    if (!spec.flag.isEmpty() && hasFlag(spec.flag)) return;
    if (!spec.flag.isEmpty()) setFlag(spec.flag);
    if (!spec.completeQuest.isEmpty()) completeQuest(spec.completeQuest);

    Character c = spec.templateChar;
    if (!m_party.isEmpty()) raiseToLevel(c, m_party[0].level);
    m_party.append(c);

    if (spec.fullHealParty) {
        for (Character& m : m_party) { m.hp = m.maxHp; m.mp = m.maxMp; }
    }
    if (!spec.hideNpcZone.isEmpty() && !spec.hideNpcId.isEmpty() && m_zones.contains(spec.hideNpcZone)) {
        for (NPC& n : m_zones[spec.hideNpcZone].npcs) {
            if (n.id == spec.hideNpcId) n.visible = false;
        }
    }
    if (!spec.logKey.isEmpty()) logStyled(m_story.message(spec.logKey), spec.logColor);
    if (!spec.floatingKey.isEmpty()) spawnFloating(m_playerX, m_playerY, m_story.message(spec.floatingKey), spec.floatingColor);
}

bool GameEngine::canEquipItem(const Character& ch, const QString& itemId) const {
    auto it = m_itemDb.constFind(itemId);
    if (it == m_itemDb.constEnd()) return false;
    return equipBlock(ch, *it, m_itemDb) == EquipBlock::None;
}

bool GameEngine::equipItem(const QString& itemId) {
    if (!hasItem(itemId) || !m_itemDb.contains(itemId) || m_party.isEmpty()) return false;
    const Item& item = m_itemDb[itemId];
    if (item.type != ItemType::Weapon && item.type != ItemType::Shield &&
        item.type != ItemType::Helm && item.type != ItemType::Armor && item.type != ItemType::Accessory) {
        return useInventoryItem(itemId);
    }

    Character& ch = m_party[clampInt(m_activePartyIndex, 0, m_party.size() - 1)];
    QString refusal;
    switch (equipBlock(ch, item, m_itemDb)) {
    case EquipBlock::None: break;
    case EquipBlock::CasterShield: refusal = sysText(QStringLiteral("equip_no_shield_caster")).arg(ch.name); break;
    case EquipBlock::TwoHandedWeapon: refusal = sysText(QStringLiteral("equip_shield_twohanded")).arg(ch.name); break;
    case EquipBlock::WrongWeapon: refusal = sysText(QStringLiteral("equip_incompatible")).arg(ch.name, item.name); break;
    }
    if (!refusal.isEmpty()) {
        logStyled(refusal, QStringLiteral("#8f2626"));
        return false;
    }
    if (item.twoHanded && ch.equipped.contains(EquipSlot::Shield)) {
        addItem(ch.equipped.take(EquipSlot::Shield), 1);
    }
    if (ch.equipped.contains(item.slot)) {
        addItem(ch.equipped.value(item.slot), 1);
    }
    removeItem(itemId, 1);
    ch.equipped[item.slot] = itemId;
    logStyled(sysText(QStringLiteral("equip_item")).arg(ch.name, item.name), QStringLiteral("#25537a"));
    emit stateChanged();
    return true;
}

bool GameEngine::unequipSlot(EquipSlot slot) {
    if (m_party.isEmpty()) return false;
    Character& ch = m_party[clampInt(m_activePartyIndex, 0, m_party.size() - 1)];
    if (!ch.equipped.contains(slot)) return false;
    QString itemId = ch.equipped.take(slot);
    addItem(itemId, 1);
    logStyled(sysText(QStringLiteral("unequip_item")).arg(ch.name, m_itemDb.value(itemId).name), QStringLiteral("#5b4631"));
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
        logStyled(sysText(QStringLiteral("torch_lit")), QStringLiteral("#a85814"));
        emit stateChanged();
        return true;
    }
    if (item.type == ItemType::Consumable) {
        Character& ch = m_party[clampInt(m_activePartyIndex, 0, m_party.size() - 1)];
        removeItem(itemId, 1);
        if (item.healHp > 0) ch.hp = qMin(ch.maxHp, ch.hp + item.healHp);
        if (item.healMp > 0) ch.mp = qMin(ch.maxMp, ch.mp + item.healMp);
        logStyled(sysText(QStringLiteral("use_consumable")).arg(ch.name, item.name), QStringLiteral("#2f6b48"));
        spawnFloating(m_playerX, m_playerY, sysText(QStringLiteral("heal_floating")), QColor(120, 246, 178));
        emit stateChanged();
        return true;
    }
    logStyled(sysText(QStringLiteral("key_item_hint")).arg(item.name), QStringLiteral("#6a4e1c"));
    return false;
}

bool GameEngine::buyShopItem(const QString& itemId) {
    if (!m_itemDb.contains(itemId)) return false;
    const Item& item = m_itemDb[itemId];
    if (m_gold < item.price) {
        logStyled(sysText(QStringLiteral("shop_no_gold")).arg(item.name).arg(item.price), QStringLiteral("#8f2626"));
        return false;
    }
    m_gold -= item.price;
    addItem(itemId, 1);
    logStyled(sysText(QStringLiteral("shop_bought")).arg(item.price).arg(item.name), QStringLiteral("#2f6b48"));
    emit stateChanged();
    return true;
}

void GameEngine::restParty() {
    if (m_partyDefeated) return;
    for (const Monster& m : currentZone().monsters) {
        if (m.alive && m.hostile && manhattan(m.x, m.y, m_playerX, m_playerY) <= m.aggroRange) {
            logStyled(sysText(QStringLiteral("camp_enemies_near")).arg(m.name), QStringLiteral("#8f2626"));
            return;
        }
    }
    advanceTime(240);
    for (Character& c : m_party) {
        c.hp = qMin(c.maxHp, c.hp + qMax(30, c.maxHp / 2));
        c.mp = qMin(c.maxMp, c.mp + qMax(20, c.maxMp / 2));
    }
    computeVisibility();
    logStyled(sysText(QStringLiteral("camp_rested")), QStringLiteral("#2f6b48"));
    spawnFloating(m_playerX, m_playerY, sysText(QStringLiteral("camp_floating")), QColor(246, 218, 112));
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
    if (!isTileVisible(x, y)) return sysText(QStringLiteral("unknown_shadow"));
    if (const Monster* m = monsterAt(x, y)) return QStringLiteral("%1 (HP %2/%3)").arg(m->name).arg(m->hp).arg(m->maxHp);
    if (const NPC* n = npcAt(x, y)) return sysText(QStringLiteral("brief_tile_with_obj")).arg(n->name, n->role);
    if (const MapItem* mi = mapItemAt(x, y)) return m_itemDb.value(mi->itemId).name;
    if (const Portal* p = portalAt(x, y)) return p->description;
    for (const MapObject& obj : currentZone().objects) {
        if (obj.x == x && obj.y == y && !obj.lookDescription.isEmpty()) {
            return sysText(QStringLiteral("brief_tile_with_obj")).arg(tileName(currentZone().tileAt(x, y)), obj.lookDescription);
        }
    }
    return tileName(currentZone().tileAt(x, y));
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
            logStyled(sysText(QStringLiteral("quest_completed")).arg(q.title), QStringLiteral("#2f6b48"));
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
        co[QStringLiteral("isCaster")] = c.isCaster;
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

    // Mutated zone data (only zones hydrated during this session)
    QJsonObject zonesObj;
    for (auto it = m_zones.constBegin(); it != m_zones.constEnd(); ++it) {
        MapZone z = it.value();
        z.ensureAllChunksLoaded();
        QJsonObject zo;
        zo[QStringLiteral("width")] = z.width;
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
            mo[QStringLiteral("deadTurns")] = m.deadTurns;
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

// Older saves may have the player in the pool that is now closed, or where a signpost now stands.
// Move them to the nearest free tile.
void GameEngine::movePlayerOffBlockedTile() {
    MapZone& z = currentZoneMutable();
    z.ensureAllChunksLoaded();
    const TileType standing = z.tileAt(m_playerX, m_playerY);
    if (!z.isBasin(m_playerX, m_playerY) && standing != TileType::LowStoneWall && standing != TileType::Signpost) return;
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

// Saves made before the caster rules may have casters holding swords or shields. Those go back to the
// shared bag, and the caster gets the staff that new recruits start with, as few others are sold.
void GameEngine::returnUnusableGear(Character& ch, bool beforeCasterRules) {
    bool needsStaff = beforeCasterRules && ch.isCaster;
    for (const EquipSlot slot : ch.equipped.keys()) {
        const auto item = m_itemDb.constFind(ch.equipped.value(slot));
        if (item == m_itemDb.constEnd() || equipBlock(ch, *item, m_itemDb) == EquipBlock::None) continue;
        m_inventory[ch.equipped.take(slot)] += 1;
        if (slot == EquipSlot::Weapon && ch.isCaster) needsStaff = true;
    }
    if (!needsStaff || ch.equipped.contains(EquipSlot::Weapon)) return;
    const QString staff = m_story.recruits.value(ch.id).templateChar.equipped.value(EquipSlot::Weapon);
    if (canEquipItem(ch, staff)) {
        ch.equipped[EquipSlot::Weapon] = staff;
    }
}

namespace {

// Saves record the map width since the maps grew after v1.0.6. Before that every map had one fixed size.
int widthWithoutRecord(const MapZone& z, int tileCount) {
    if (tileCount == z.tiles.size()) return z.width;
    static const QMap<QString, QSize> oldSizes = {
        { QStringLiteral("harborwatch"), QSize(28, 22) },
        { QStringLiteral("ironcrest"), QSize(28, 22) },
        { QStringLiteral("mistveil"), QSize(26, 20) },
        { QStringLiteral("snow_town"), QSize(32, 24) },
        { QStringLiteral("spire_of_seals"), QSize(28, 22) },
        { QStringLiteral("sunken_temple"), QSize(28, 22) },
        { QStringLiteral("whispering_woods"), QSize(30, 22) },
    };
    const QSize old = oldSizes.value(z.id);
    return old.width() * old.height() == tileCount ? old.width() : 0;
}

// Maps grow to the east and south, so saved coordinates stay valid. Take over what the player explored and
// changed (doors, switches and the gates they open), and nothing else: the old outer walls would close off
// the new areas.
void restoreResizedZone(MapZone& z, int savedWidth, const QJsonArray& tiles, const QString& explored,
                        const QVector<PuzzleRule>& puzzles) {
    if (savedWidth <= 0) return;
    z.ensureAllChunksLoaded();
    auto isPlayerChange = [&puzzles](TileType from, TileType to) {
        if (from == TileType::DoorClosed && to == TileType::DoorOpen) return true;
        if (from == TileType::DoorOpen && to == TileType::DoorClosed) return true;
        return std::any_of(puzzles.begin(), puzzles.end(), [&](const PuzzleRule& p) {
            return (from == p.offTile && to == p.onTile) || (from == p.replaceTile && to == p.withTile);
        });
    };
    for (int i = 0; i < tiles.size(); ++i) {
        const int x = i % savedWidth, y = i / savedWidth;
        if (!z.inBounds(x, y)) continue;
        const TileType saved = static_cast<TileType>(tiles[i].toInt());
        if (isPlayerChange(z.tileAt(x, y), saved)) z.setTile(x, y, saved);
        if (i < explored.size() && explored[i] == QLatin1Char('1')) z.explored[y * z.width + x] = true;
    }
}

} // namespace

bool GameEngine::loadFromFile(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) return false;
    QJsonObject root = doc.object();

    // Custom data may lack the saved zone, or have a smaller map there. Use the campaign start
    // instead, and give up before changing anything if that does not exist either.
    const QStringList knownIds = WorldData::listZoneIds();
    QString zoneId = root[QStringLiteral("currentZoneId")].toString(m_story.start.zoneId);
    QPoint position(root[QStringLiteral("playerX")].toInt(m_story.start.x),
                    root[QStringLiteral("playerY")].toInt(m_story.start.y));
    MapZone startZone = knownIds.contains(zoneId) ? WorldData::loadZone(zoneId, m_locale, true) : MapZone{};
    if (startZone.id.isEmpty() || !startZone.inBounds(position.x(), position.y())) {
        zoneId = m_story.start.zoneId;
        position = QPoint(m_story.start.x, m_story.start.y);
        startZone = knownIds.contains(zoneId) ? WorldData::loadZone(zoneId, m_locale, true) : MapZone{};
        if (startZone.id.isEmpty() || !startZone.inBounds(position.x(), position.y())) return false;
    }

    endDialogue();
    m_knownZoneIds = knownIds;
    m_zones.clear();
    m_zones.insert(zoneId, startZone);
    m_quests = WorldData::createInitialQuests(m_locale);
    m_flags.clear();
    m_inventory.clear();
    m_party.clear();

    m_currentZoneId = zoneId;
    m_playerX = position.x();
    m_playerY = position.y();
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
        if (co.contains(QStringLiteral("isCaster"))) {
            c.isCaster = co[QStringLiteral("isCaster")].toBool(false);
        } else {
            c.isCaster = m_story.recruits.value(c.id).templateChar.isCaster;
        }
        for (const QJsonValue& sv : co[QStringLiteral("spells")].toArray()) {
            c.spells.append(static_cast<SpellId>(sv.toInt()));
        }
        QJsonObject eqObj = co[QStringLiteral("equipped")].toObject();
        for (auto it = eqObj.constBegin(); it != eqObj.constEnd(); ++it) {
            c.equipped[stringToSlot(it.key())] = it.value().toString();
        }
        returnUnusableGear(c, !co.contains(QStringLiteral("isCaster")));
        m_party.append(c);
    }
    if (m_party.isEmpty()) m_party = WorldData::createInitialParty(m_locale);
    // The save has the names in the language it was made in.
    WorldData::applyLocaleToParty(m_locale, m_party);
    m_activePartyIndex = clampInt(m_activePartyIndex, 0, m_party.size() - 1);

    QJsonObject zonesObj = root[QStringLiteral("zones")].toObject();
    for (auto it = zonesObj.constBegin(); it != zonesObj.constEnd(); ++it) {
        QJsonObject zo = it.value().toObject();
        QString expStr = zo[QStringLiteral("explored")].toString();
        const bool visited = expStr.contains(QLatin1Char('1'));
        MapZone* zone = ensureZoneLoaded(it.key());
        if (!zone) continue;
        MapZone& z = *zone;
        // Without exploration keep the current map, so that map fixes also reach older saves. Everything else
        // is still restored: events may have changed the zone from afar, and early builds of the larger maps
        // saved zones whose exploration they had lost.
        QJsonArray tileArr = zo[QStringLiteral("tiles")].toArray();
        QJsonArray groundArr = zo[QStringLiteral("groundTiles")].toArray();
        const int savedWidth = zo[QStringLiteral("width")].toInt(widthWithoutRecord(z, tileArr.size()));
        const bool sameSize = savedWidth == z.width && tileArr.size() == z.tiles.size();
        if (!sameSize && visited) {
            restoreResizedZone(z, savedWidth, tileArr, expStr, m_story.puzzles);
        }
        if (sameSize && visited) {
            z.ensureAllChunksLoaded();
            const bool hasGround = (groundArr.size() == z.groundTiles.size());
            for (int i = 0; i < tileArr.size(); ++i) {
                // Older saves have walkable cobble at the pool rim, and a wall where a new passage was opened.
                if (isStaticFixture(z.tiles[i])) continue;
                const TileType t = static_cast<TileType>(tileArr[i].toInt());
                z.tiles[i] = t;
                if (hasGround) {
                    z.groundTiles[i] = static_cast<TileType>(groundArr[i].toInt());
                } else if (!isOverlayTile(t)) {
                    z.groundTiles[i] = t;
                }
            }
        }
        if (sameSize && expStr.size() == z.explored.size()) {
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
            if (m_story.spawnedMonsters.contains(mid)) {
                z.monsters.append(m_story.spawnedMonsters.value(mid));
            }
            for (Monster& m : z.monsters) {
                if (m.id == mid) {
                    m.x = mo[QStringLiteral("x")].toInt(m.x);
                    m.y = mo[QStringLiteral("y")].toInt(m.y);
                    m.hp = mo[QStringLiteral("hp")].toInt(m.hp);
                    m.alive = mo[QStringLiteral("alive")].toBool(m.alive);
                    m.stunTurns = mo[QStringLiteral("stunTurns")].toInt(0);
                    m.deadTurns = mo[QStringLiteral("deadTurns")].toInt(0);
                    break;
                }
            }
        }
    }

    for (MapZone& zone : m_zones) applyStoryProgress(zone);
    // Saved games record quest flags while NPC positions come from the map template.
    // The other zones got their hooks in ensureZoneLoaded. A second pass would move those NPCs again.
    applyStateHooksForZone(currentZoneMutable(), true);
    currentZoneMutable().updateActiveChunks(m_playerX, m_playerY, 1);
    movePlayerOffBlockedTile();
    m_partyTrail = { QPoint(m_playerX, m_playerY) };
    computeVisibility();
    emit zoneChanged(currentZone().name, currentZone().subtitle);
    logStyled(sysText(QStringLiteral("load_success")), QStringLiteral("#25537a"));
    emit stateChanged();
    return true;
}
