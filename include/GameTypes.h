#ifndef GAMETYPES_H
#define GAMETYPES_H

#include "TileType.h"
#include <QColor>
#include <QMap>
#include <QPoint>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>
#include <functional>

enum class Direction {
    North,
    South,
    East,
    West
};

// 從一格看向另一格時的朝向，以距離較大的軸為準。
inline Direction directionTo(int fromX, int fromY, int toX, int toY) {
    const int dx = toX - fromX, dy = toY - fromY;
    if (qAbs(dx) > qAbs(dy)) return dx > 0 ? Direction::East : Direction::West;
    return dy < 0 ? Direction::North : Direction::South;
}

enum class CommandMode {
    Explore,
    AttackTarget,
    CastTarget,
    TalkTarget,
    LookTarget,
    GetTarget,
    UseTarget
};

enum class EquipSlot {
    Weapon,
    Shield,
    Helm,
    Armor,
    Accessory
};

enum class ItemType {
    Consumable,
    Weapon,
    Shield,
    Helm,
    Armor,
    Accessory,
    KeyItem,
    Torch
};

enum class SpellId {
    AstralSlash,
    GaleStep,
    TempestOfBlades,
    AegisHeal,
    FrostNova,
    SilverLash,
    GildedBarrage,
    VerdantMend,
    ThornSnare,
    SeraphicWrath,
    CrimsonTempest
};

enum class SpellTargetType {
    SingleEnemy,
    AllEnemies,
    AllyOrParty
};

inline bool directionFromName(const QString& name, Direction* out) {
    static const QMap<QString, Direction> map = {
        {QStringLiteral("North"), Direction::North},
        {QStringLiteral("South"), Direction::South},
        {QStringLiteral("East"), Direction::East},
        {QStringLiteral("West"), Direction::West},
    };
    auto it = map.constFind(name);
    if (it == map.constEnd()) return false;
    if (out) *out = it.value();
    return true;
}

inline bool spellIdFromName(const QString& name, SpellId* out) {
    static const QMap<QString, SpellId> map = {
        {QStringLiteral("AstralSlash"), SpellId::AstralSlash},
        {QStringLiteral("GaleStep"), SpellId::GaleStep},
        {QStringLiteral("TempestOfBlades"), SpellId::TempestOfBlades},
        {QStringLiteral("AegisHeal"), SpellId::AegisHeal},
        {QStringLiteral("FrostNova"), SpellId::FrostNova},
        {QStringLiteral("SilverLash"), SpellId::SilverLash},
        {QStringLiteral("GildedBarrage"), SpellId::GildedBarrage},
        {QStringLiteral("VerdantMend"), SpellId::VerdantMend},
        {QStringLiteral("ThornSnare"), SpellId::ThornSnare},
        {QStringLiteral("SeraphicWrath"), SpellId::SeraphicWrath},
        {QStringLiteral("CrimsonTempest"), SpellId::CrimsonTempest},
    };
    auto it = map.constFind(name);
    if (it == map.constEnd()) return false;
    if (out) *out = it.value();
    return true;
}

inline bool itemTypeFromName(const QString& name, ItemType* out) {
    static const QMap<QString, ItemType> map = {
        {QStringLiteral("Consumable"), ItemType::Consumable},
        {QStringLiteral("Weapon"), ItemType::Weapon},
        {QStringLiteral("Shield"), ItemType::Shield},
        {QStringLiteral("Helm"), ItemType::Helm},
        {QStringLiteral("Armor"), ItemType::Armor},
        {QStringLiteral("Accessory"), ItemType::Accessory},
        {QStringLiteral("KeyItem"), ItemType::KeyItem},
        {QStringLiteral("Torch"), ItemType::Torch},
    };
    auto it = map.constFind(name);
    if (it == map.constEnd()) return false;
    if (out) *out = it.value();
    return true;
}

inline bool equipSlotFromName(const QString& name, EquipSlot* out) {
    static const QMap<QString, EquipSlot> map = {
        {QStringLiteral("Weapon"), EquipSlot::Weapon},
        {QStringLiteral("Shield"), EquipSlot::Shield},
        {QStringLiteral("Helm"), EquipSlot::Helm},
        {QStringLiteral("Armor"), EquipSlot::Armor},
        {QStringLiteral("Accessory"), EquipSlot::Accessory},
    };
    auto it = map.constFind(name);
    if (it == map.constEnd()) return false;
    if (out) *out = it.value();
    return true;
}

inline bool spellTargetFromName(const QString& name, SpellTargetType* out) {
    static const QMap<QString, SpellTargetType> map = {
        {QStringLiteral("SingleEnemy"), SpellTargetType::SingleEnemy},
        {QStringLiteral("AllEnemies"), SpellTargetType::AllEnemies},
        {QStringLiteral("AllyOrParty"), SpellTargetType::AllyOrParty},
    };
    auto it = map.constFind(name);
    if (it == map.constEnd()) return false;
    if (out) *out = it.value();
    return true;
}

struct Item {
    QString id;
    QString name;
    QString iconId;
    ItemType type = ItemType::Consumable;
    EquipSlot slot = EquipSlot::Weapon;
    int price = 0;
    int atkBonus = 0;
    int defBonus = 0;
    int intBonus = 0;
    int healHp = 0;
    int healMp = 0;
    bool curesParty = false;
    bool twoHanded = false;
    bool isStaff = false;
    QString description;
};

struct Spell {
    SpellId id = SpellId::AstralSlash;
    QString name;
    int mpCost = 6;
    int goldCost = 0;
    int power = 20;
    int range = 4;
    SpellTargetType targetType = SpellTargetType::SingleEnemy;
    bool stuns = false;
    QColor effectColor = QColor(255, 220, 120);
    QString description;
};

struct Character {
    QString id;
    QString name;
    QString title;
    QString spriteId;
    QString portraitId;
    int level = 1;
    int xp = 0;
    int nextLevelXp = 100;
    int hp = 100;
    int maxHp = 100;
    int mp = 40;
    int maxMp = 40;
    int baseAtk = 14;
    int baseDef = 8;
    int baseInt = 10;
    bool isCaster = false;
    QVector<SpellId> spells;
    QMap<EquipSlot, QString> equipped; // slot -> item id

    int totalAtk(const QMap<QString, Item>& itemDb) const {
        int val = baseAtk;
        for (const QString& itemId : equipped) {
            if (itemDb.contains(itemId)) val += itemDb.value(itemId).atkBonus;
        }
        return val;
    }

    int totalDef(const QMap<QString, Item>& itemDb) const {
        int val = baseDef;
        for (const QString& itemId : equipped) {
            if (itemDb.contains(itemId)) val += itemDb.value(itemId).defBonus;
        }
        return val;
    }

    int totalInt(const QMap<QString, Item>& itemDb) const {
        int val = baseInt;
        for (const QString& itemId : equipped) {
            if (itemDb.contains(itemId)) val += itemDb.value(itemId).intBonus;
        }
        return val;
    }

    bool gainXp(int amount) {
        xp += amount;
        bool leveled = false;
        while (xp >= nextLevelXp) {
            xp -= nextLevelXp;
            level += 1;
            nextLevelXp = static_cast<int>(nextLevelXp * 1.35) + 40;
            maxHp += 18;
            maxMp += 10;
            baseAtk += 4;
            baseDef += 2;
            baseInt += 3;
            hp = maxHp;
            mp = maxMp;
            leveled = true;
        }
        return leveled;
    }
};

// Why a character cannot use a slot or an item right now.
enum class EquipBlock {
    None,
    CasterShield,
    TwoHandedWeapon,
    WrongWeapon
};

inline EquipBlock slotBlock(const Character& ch, EquipSlot slot, const QMap<QString, Item>& itemDb) {
    if (slot != EquipSlot::Shield) return EquipBlock::None;
    if (ch.isCaster) return EquipBlock::CasterShield;
    if (itemDb.value(ch.equipped.value(EquipSlot::Weapon)).twoHanded) return EquipBlock::TwoHandedWeapon;
    return EquipBlock::None;
}

inline EquipBlock equipBlock(const Character& ch, const Item& item, const QMap<QString, Item>& itemDb) {
    if (item.slot == EquipSlot::Weapon && ch.isCaster != item.isStaff) return EquipBlock::WrongWeapon;
    return slotBlock(ch, item.slot, itemDb);
}

struct NpcStateText {
    QString greeting;
    QString lookDescription;
};

struct NPC {
    QString id;
    QString name;
    QString role;
    QString spriteId;
    QString portraitId;
    int x = 0;
    int y = 0;
    Direction facing = Direction::South;
    bool visible = true;
    QString greeting;
    QMap<QString, QString> keywords;
    QMap<QString, QString> aliases; // lowercase English/synonym -> canonical keyword
    QStringList suggestedKeywords;
    QStringList shopItemIds;
    QString specialTrigger; // e.g., "aldous", "marta", "evelyn", "lyra", "seraphina_duel", "pippa"
    QString lookDescription;
    QMap<QString, QString> topicLabels;   // canonical topicId -> localized display label
    QMap<QString, QString> eventReplies;  // event reply key -> localized reply text
    QMap<QString, NpcStateText> states;   // state name (e.g. "cured") -> localized text
};

struct Monster {
    QString id;
    QString name;
    QString spriteId;
    int x = 0;
    int y = 0;
    int hp = 40;
    int maxHp = 40;
    int atk = 10;
    int def = 4;
    int xpReward = 25;
    int goldReward = 15;
    int aggroRange = 5;
    int stunTurns = 0;
    bool alive = true;
    bool hostile = true;
    QString bossTag; // e.g., "seraphina_duel", "serpent_warden", "inquisitor_archon", "malakor", "leviathan"
    QString dropItemId;
    QString lookDescription;
    Direction facing = Direction::South;
    int spawnX = -1;
    int spawnY = -1;
    int respawnTurns = 0; // 0 means never respawns (bosses / event spawns)
    int deadTurns = 0;
};

struct MapObject {
    QString id;
    QString objectId;
    int x = 0;
    int y = 0;
    int zOrder = 0;
    int offsetY = 0;
    bool blocksMovement = false;
    bool emitsLight = false;
    QColor lightColor = QColor(255, 192, 92);
    QString lookDescription;
};

struct MapItem {
    QString id;
    QString itemId;
    int x = 0;
    int y = 0;
    int quantity = 1;
    bool picked = false;
};

struct Portal {
    int x = 0;
    int y = 0;
    QString targetZoneId;
    int targetX = 0;
    int targetY = 0;
    QString requiredFlag;
    QString lockedMessage;
    QString description;
    QString id;
};

struct ChestData {
    int x = 0;
    int y = 0;
    QStringList itemIds;
    int gold = 0;
    bool opened = false;
    QString description;
    QString id;
};

struct SignData {
    int x = 0;
    int y = 0;
    QString text;
    QString id;
};

struct MapZone {
    QString id;
    QString name;
    QString subtitle;
    int width = 0;
    int height = 0;
    bool isDungeon = false;
    int baseLightRadius = 8;
    QVector<TileType> groundTiles;
    QVector<TileType> tiles;
    QVector<bool> explored;
    QVector<NPC> npcs;
    QVector<Monster> monsters;
    QVector<MapObject> objects;
    QVector<MapItem> items;
    QVector<Portal> portals;
    QVector<ChestData> chests;
    QVector<SignData> signs;

    bool inBounds(int x, int y) const {
        return x >= 0 && y >= 0 && x < width && y < height;
    }

    TileType groundAt(int x, int y) const {
        if (!inBounds(x, y)) return TileType::DeepWater;
        const int idx = y * width + x;
        if (idx < groundTiles.size()) return groundTiles[idx];
        return isDungeon ? TileType::DarkFloor : TileType::Grass;
    }

    void setGround(int x, int y, TileType t) {
        if (!inBounds(x, y)) return;
        if (groundTiles.size() != width * height) {
            groundTiles.fill(isDungeon ? TileType::DarkFloor : TileType::Grass, width * height);
        }
        groundTiles[y * width + x] = t;
    }

    TileType tileAt(int x, int y) const {
        if (!inBounds(x, y)) return TileType::DeepWater;
        return tiles[y * width + x];
    }

    void setTile(int x, int y, TileType t) {
        if (!inBounds(x, y)) return;
        ensureChunkLoaded(x / CHUNK_SIZE, y / CHUNK_SIZE); // or a later load would overwrite this change
        const int idx = y * width + x;
        tiles[idx] = t;
        if (!isOverlayTile(t)) {
            if (groundTiles.size() != width * height) {
                groundTiles.fill(isDungeon ? TileType::DarkFloor : TileType::Grass, width * height);
            }
            groundTiles[idx] = t;
        }
    }

    // 水池內部：四周有矮牆的石地板，畫成水面。
    // known 有值時，只依玩家看過的鄰格判斷。
    bool isBasin(int x, int y, const std::function<bool(int, int)>& known = {}) const {
        if (tileAt(x, y) != TileType::StoneFloor) return false;
        const int d[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
        for (const auto& v : d) {
            const int nx = x + v[0], ny = y + v[1];
            if (known && !known(nx, ny)) continue;
            if (tileAt(nx, ny) == TileType::LowStoneWall) return true;
        }
        return false;
    }

    static constexpr int CHUNK_SIZE = 16;

    // Finished tiles waiting to be copied into tiles/groundTiles chunk by chunk. Empty when nothing is deferred.
    // Until its chunk is loaded a cell holds a placeholder, so whole-map scans must call ensureAllChunksLoaded().
    QVector<TileType> sourceTiles;
    QVector<TileType> sourceGround;
    QSet<QPoint> loadedChunks;
    QSet<QPoint> activeChunks;

    // Call once the zone is complete: chunks are plain copies, so they cannot differ from a full load.
    void deferChunks() {
        const TileType placeholder = isDungeon ? TileType::DarkFloor : TileType::Grass;
        sourceTiles = tiles;
        sourceGround = groundTiles;
        tiles.fill(placeholder);
        groundTiles.fill(placeholder);
        loadedChunks.clear();
    }

    bool isChunkLoaded(int cx, int cy) const {
        return sourceTiles.isEmpty() || loadedChunks.contains(QPoint(cx, cy));
    }

    bool isTileInActiveChunk(int x, int y) const {
        if (!inBounds(x, y)) return false;
        if (activeChunks.isEmpty()) return true;
        return activeChunks.contains(QPoint(x / CHUNK_SIZE, y / CHUNK_SIZE));
    }

    void ensureChunkLoaded(int cx, int cy) {
        if (sourceTiles.isEmpty()) return;
        const int maxCx = (width - 1) / CHUNK_SIZE;
        const int maxCy = (height - 1) / CHUNK_SIZE;
        if (cx < 0 || cy < 0 || cx > maxCx || cy > maxCy) return;
        const QPoint key(cx, cy);
        if (loadedChunks.contains(key)) return;
        loadedChunks.insert(key);
        const int x0 = cx * CHUNK_SIZE;
        const int y0 = cy * CHUNK_SIZE;
        const int x1 = qMin(width - 1, x0 + CHUNK_SIZE - 1);
        const int y1 = qMin(height - 1, y0 + CHUNK_SIZE - 1);
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const int idx = y * width + x;
                tiles[idx] = sourceTiles[idx];
                groundTiles[idx] = sourceGround[idx];
            }
        }
    }

    void ensureAllChunksLoaded() {
        if (sourceTiles.isEmpty()) return;
        const int maxCx = (width - 1) / CHUNK_SIZE;
        const int maxCy = (height - 1) / CHUNK_SIZE;
        for (int cy = 0; cy <= maxCy; ++cy) {
            for (int cx = 0; cx <= maxCx; ++cx) {
                ensureChunkLoaded(cx, cy);
            }
        }
    }

    void updateActiveChunks(int centerX, int centerY, int radiusChunks = 1) {
        if (width <= 0 || height <= 0) return;
        const int maxCx = (width - 1) / CHUNK_SIZE;
        const int maxCy = (height - 1) / CHUNK_SIZE;
        const int pcx = qBound(0, centerX / CHUNK_SIZE, maxCx);
        const int pcy = qBound(0, centerY / CHUNK_SIZE, maxCy);
        QSet<QPoint> nextActive;
        for (int cy = qMax(0, pcy - radiusChunks); cy <= qMin(maxCy, pcy + radiusChunks); ++cy) {
            for (int cx = qMax(0, pcx - radiusChunks); cx <= qMin(maxCx, pcx + radiusChunks); ++cx) {
                ensureChunkLoaded(cx, cy);
                nextActive.insert(QPoint(cx, cy));
            }
        }
        activeChunks = nextActive;
    }

    bool isExplored(int x, int y) const {
        if (!inBounds(x, y)) return false;
        return explored[y * width + x];
    }

    void setExplored(int x, int y, bool value = true) {
        if (inBounds(x, y)) explored[y * width + x] = value;
    }
};

struct QuestEntry {
    QString id;
    QString title;
    QString description;
    bool completed = false;
};

struct FloatingText {
    int tileX = 0;
    int tileY = 0;
    QString text;
    QColor color = Qt::yellow;
    qint64 createdMs = 0;
    int durationMs = 1100;
};

struct SpellEffect {
    int tileX = 0;
    int tileY = 0;
    QColor color = QColor(255, 220, 120);
    int radiusTiles = 1;
    qint64 createdMs = 0;
    int durationMs = 450;
};

#endif // GAMETYPES_H
