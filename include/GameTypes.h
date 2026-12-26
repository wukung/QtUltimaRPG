#ifndef GAMETYPES_H
#define GAMETYPES_H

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

// 存檔以整數記錄這些值，assets/tileset 也以它為編號：新項目只能加在 Count 之前。
enum class TileType {
    Grass,
    TallGrass,
    Path,
    Cobble,
    WoodFloor,
    StoneFloor,
    DarkFloor,
    Sand,
    ShallowWater,
    DeepWater,
    Bridge,
    Pier,
    Lava,
    CarpetRed,
    CarpetBlue,
    Altar,
    // 3/4 oblique walls, roofs, foliage
    StoneWall,
    WoodWall,
    DungeonWall,
    RoofRed,
    RoofBlue,
    Tree,
    PineTree,
    Bush,
    Mountain,
    Fence,
    Table,
    Counter,
    // Interactive & animated objects
    DoorClosed,
    DoorOpen,
    PortcullisClosed,
    PortcullisOpen,
    ChestClosed,
    ChestOpen,
    TorchWall,
    Campfire,
    Bed,
    Signpost,
    Boat,
    LeverOff,
    LeverOn,
    MoonStatueOff,
    MoonStatueOn,
    SevenStarPillarOff,
    SevenStarPillarOn,
    MistBarrier,
    Portal,
    StairsDown,
    StairsUp,
    LowStoneWall,
    Count
};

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

inline bool isOverlayTile(TileType t) {
    switch (t) {
    case TileType::Bridge:
    case TileType::Pier:
    case TileType::CarpetRed:
    case TileType::CarpetBlue:
    case TileType::Altar:
    case TileType::Tree:
    case TileType::PineTree:
    case TileType::Bush:
    case TileType::Fence:
    case TileType::Table:
    case TileType::Counter:
    case TileType::DoorClosed:
    case TileType::DoorOpen:
    case TileType::PortcullisClosed:
    case TileType::PortcullisOpen:
    case TileType::ChestClosed:
    case TileType::ChestOpen:
    case TileType::TorchWall:
    case TileType::Campfire:
    case TileType::Bed:
    case TileType::Signpost:
    case TileType::Boat:
    case TileType::LeverOff:
    case TileType::LeverOn:
    case TileType::MoonStatueOff:
    case TileType::MoonStatueOn:
    case TileType::SevenStarPillarOff:
    case TileType::SevenStarPillarOn:
    case TileType::MistBarrier:
    case TileType::Portal:
    case TileType::StairsDown:
    case TileType::StairsUp:
        return true;
    default:
        return false;
    }
}

inline bool isTileWalkable(TileType t) {
    switch (t) {
    case TileType::Grass:
    case TileType::TallGrass:
    case TileType::Path:
    case TileType::Cobble:
    case TileType::WoodFloor:
    case TileType::StoneFloor:
    case TileType::DarkFloor:
    case TileType::Sand:
    case TileType::Bridge:
    case TileType::Pier:
    case TileType::CarpetRed:
    case TileType::CarpetBlue:
    case TileType::Altar:
    case TileType::DoorOpen:
    case TileType::PortcullisOpen:
    case TileType::ChestOpen:
    case TileType::Bed:
    case TileType::Portal:
    case TileType::StairsDown:
    case TileType::StairsUp:
    case TileType::Boat:
        return true;
    default:
        return false;
    }
}

inline bool isTileOpaque(TileType t) {
    switch (t) {
    case TileType::StoneWall:
    case TileType::WoodWall:
    case TileType::DungeonWall:
    case TileType::RoofRed:
    case TileType::RoofBlue:
    case TileType::Mountain:
    case TileType::DoorClosed:
    case TileType::Tree:
    case TileType::PineTree:
        return true;
    default:
        return false;
    }
}

inline bool isTileLightSource(TileType t) {
    switch (t) {
    case TileType::TorchWall:
    case TileType::Campfire:
    case TileType::Lava:
    case TileType::Portal:
    case TileType::MoonStatueOn:
    case TileType::SevenStarPillarOn:
    case TileType::Altar:
        return true;
    default:
        return false;
    }
}

inline bool isTileInteractive(TileType t) {
    switch (t) {
    case TileType::DoorClosed:
    case TileType::DoorOpen:
    case TileType::ChestClosed:
    case TileType::LeverOff:
    case TileType::LeverOn:
    case TileType::MoonStatueOff:
    case TileType::MoonStatueOn:
    case TileType::SevenStarPillarOff:
    case TileType::SevenStarPillarOn:
    case TileType::Signpost:
    case TileType::Bed:
    case TileType::Boat:
    case TileType::StairsDown:
    case TileType::StairsUp:
    case TileType::Portal:
        return true;
    default:
        return false;
    }
}

inline bool castsShadow(TileType t) {
    switch (t) {
    case TileType::StoneWall:
    case TileType::WoodWall:
    case TileType::DungeonWall:
    case TileType::RoofRed:
    case TileType::RoofBlue:
    case TileType::Tree:
    case TileType::PineTree:
    case TileType::Mountain:
    case TileType::MoonStatueOff:
    case TileType::MoonStatueOn:
    case TileType::SevenStarPillarOff:
    case TileType::SevenStarPillarOn:
        return true;
    default:
        return false;
    }
}

inline QString tileDisplayName(TileType t) {
    switch (t) {
    case TileType::Grass: return QStringLiteral("草地");
    case TileType::TallGrass: return QStringLiteral("高草");
    case TileType::Path: return QStringLiteral("泥土小徑");
    case TileType::Cobble: return QStringLiteral("石板路");
    case TileType::WoodFloor: return QStringLiteral("木地板");
    case TileType::StoneFloor: return QStringLiteral("石磚地面");
    case TileType::DarkFloor: return QStringLiteral("陰暗石地");
    case TileType::Sand: return QStringLiteral("沙岸");
    case TileType::ShallowWater: return QStringLiteral("淺水");
    case TileType::DeepWater: return QStringLiteral("深海");
    case TileType::Bridge: return QStringLiteral("木橋");
    case TileType::Pier: return QStringLiteral("碼頭木棧");
    case TileType::Lava: return QStringLiteral("熔岩裂縫");
    case TileType::CarpetRed: return QStringLiteral("紅絨地毯");
    case TileType::CarpetBlue: return QStringLiteral("藍絨地毯");
    case TileType::Altar: return QStringLiteral("蝕月古祭壇");
    case TileType::StoneWall: return QStringLiteral("石造城牆");
    case TileType::WoodWall: return QStringLiteral("木造牆面");
    case TileType::DungeonWall: return QStringLiteral("地城石壁");
    case TileType::RoofRed: return QStringLiteral("紅瓦屋頂");
    case TileType::RoofBlue: return QStringLiteral("藍瓦屋頂");
    case TileType::Tree: return QStringLiteral("橡樹");
    case TileType::PineTree: return QStringLiteral("松樹");
    case TileType::Bush: return QStringLiteral("灌木叢");
    case TileType::Mountain: return QStringLiteral("岩山");
    case TileType::Fence: return QStringLiteral("木柵欄");
    case TileType::Table: return QStringLiteral("木桌");
    case TileType::Counter: return QStringLiteral("吧台");
    case TileType::DoorClosed: return QStringLiteral("關閉的木門");
    case TileType::DoorOpen: return QStringLiteral("開啟的木門");
    case TileType::PortcullisClosed: return QStringLiteral("閉鎖的鐵閘");
    case TileType::PortcullisOpen: return QStringLiteral("開啟的鐵閘");
    case TileType::ChestClosed: return QStringLiteral("上鎖的寶箱");
    case TileType::ChestOpen: return QStringLiteral("打開的寶箱");
    case TileType::TorchWall: return QStringLiteral("燃燒的火把");
    case TileType::Campfire: return QStringLiteral("營火");
    case TileType::Bed: return QStringLiteral("旅店床鋪");
    case TileType::Signpost: return QStringLiteral("木製告示牌");
    case TileType::Boat: return QStringLiteral("渡輪小舟");
    case TileType::LeverOff: return QStringLiteral("未拉下的機關拉桿");
    case TileType::LeverOn: return QStringLiteral("已啟動的機關拉桿");
    case TileType::MoonStatueOff: return QStringLiteral("黯淡的月石雕像");
    case TileType::MoonStatueOn: return QStringLiteral("發光的月石雕像");
    case TileType::SevenStarPillarOff: return QStringLiteral("沉寂的七星封印柱");
    case TileType::SevenStarPillarOn: return QStringLiteral("共鳴的七星封印柱");
    case TileType::MistBarrier: return QStringLiteral("迷霧結界");
    case TileType::Portal: return QStringLiteral("傳送光陣");
    case TileType::StairsDown: return QStringLiteral("向下的石階");
    case TileType::LowStoneWall: return QStringLiteral("石砌池緣");
    case TileType::StairsUp: return QStringLiteral("向上的石階");
    case TileType::Count: return QStringLiteral("未知");
    }
    return QStringLiteral("未知");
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
};

struct ChestData {
    int x = 0;
    int y = 0;
    QStringList itemIds;
    int gold = 0;
    bool opened = false;
    QString description;
};

struct SignData {
    int x = 0;
    int y = 0;
    QString text;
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
