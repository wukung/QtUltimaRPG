#ifndef TILEIDS_H
#define TILEIDS_H

#include "GameTypes.h"
#include <QPointF>
#include <QStringList>
#include <QVector>

// 圖塊編號表。assets/tileset.png 內每張圖都有固定編號，地圖繪製時只引用編號。
// 新增圖塊請加在各區段尾端。更動既有編號時，必須一併重新產生圖塊檔。
namespace TileIds {

// 八方向相鄰遮罩。角落位元只有在兩側正交方向都相連時才設定。
enum Mask { N = 1, E = 2, S = 4, W = 8, NE = 16, SE = 32, SW = 64, NW = 128 };

constexpr int ObjectBase = 128;   // MapObject 物件
constexpr int GrassEdge = 200;    // +0..3：北、東、南、西側的草緣
constexpr int ShoreEdge = 204;    // +0..3：北、東、南、西側的水岸
constexpr int PillarShaft = 208;  // +1 為點亮；柱身，可重複往上疊
constexpr int PillarCapital = 210; // +1 為點亮；柱頂
constexpr int GateFront = 212;    // +0..3：南北向門、閘門靠鏡頭一側的門柱，畫在人物之後
constexpr int MartaInBed = 216;
constexpr int StoneWall = 256;    // 以下每段 256 個編號，+ 相鄰遮罩
constexpr int WoodWall = 512;
constexpr int DungeonWall = 768;
constexpr int LowWall = 1024;
constexpr int Counter = 1280;
constexpr int Fence = 1536;
constexpr int RoofRed = 1792;
constexpr int RoofBlue = 2048;
constexpr int CarpetRed = 2304;
constexpr int CarpetBlue = 2560;
constexpr int RoofDark = 2816;
constexpr int BambooFence = 3072;
constexpr int MarbleWall = 3328;
constexpr int EasternWall = 3584;
constexpr int SideVariant = 3840; // + TileType: doors, gates and wall torches on north-south walls
constexpr int ActorBase = 4096;   // + 角色序 * 4 + Direction，每向 4 格步行動畫
constexpr int LevelStep = 0x2000;  // 高物的第 n 節 = 編號 + n * LevelStep
constexpr int ShadowFlag = 0x8000; // 同一編號的地面投影

// Every tile type needs a number of its own, both plain and as a side variant.
static_assert(static_cast<int>(TileType::Count) <= ObjectBase);
static_assert(EasternWall + 256 <= SideVariant && SideVariant + ObjectBase <= ActorBase);

inline const QStringList& objectNames() {
    static const QStringList names = {
        "barrel", "crate", "sack", "anvil", "table_feast", "table_scrolls", "bookshelf",
        "banner_red", "banner_blue", "weapon_rack", "bones", "cracked_rune", "flower_bed",
        "potted_plant", "candelabra", "brazier",
        "paper_lantern", "water_jar", "wine_jar", "incense_burner",
        "herb_cabinet", "roast_feast", "stone_bench", "wagon",
        "salt_lamp", "anchor_post", "fish_rack", "moon_lotus",
        "knight_statue", "joust_dummy", "forge_hearth", "glow_mushroom",
        "stalagmite", "astral_orrery", "coral_cluster", "abyssal_obelisk",
        "inn_banner", "shop_plaque", "stone_lion"
    };
    return names;
}

inline const QStringList& actorNames() {
    static const QStringList names = {
        "rowan", "lyra", "seraphina", "pippa", "innkeeper", "sword_saint", "priestess",
        "ferryman", "guard", "villager", "merchant", "cultist", "soul", "bramble_sprite",
        "dire_wolf", "cult_acolyte", "crypt_wraith", "gargoyle", "serpent_warden",
        "seraphina_duel", "inquisitor_archon", "malakor", "leviathan",
        "chen_weisha", "scholar", "arbao", "blind_gammer", "white_maiden", "snow_guard",
        "oldman_black", "oldpine_bandit", "oldpine_chief", "wild_boar", "mountain_tiger",
        "mist_wisp", "forest_spider", "cave_slime", "astral_sentinel", "abyssal_crab", "eclipse_knight"
    };
    return names;
}

inline int objectId(const QString& name) {
    const int i = objectNames().indexOf(name);
    return i < 0 ? -1 : ObjectBase + i;
}

inline int actorId(const QString& name, Direction facing) {
    if (name == QStringLiteral("marta_in_bed")) return MartaInBed;
    int i = actorNames().indexOf(name);
    if (i < 0) i = actorNames().indexOf(QStringLiteral("villager"));
    return ActorBase + i * 4 + static_cast<int>(facing);
}

// Oblique projection from the southeast. Ground coordinates map directly to the square grid.
constexpr double HeightX = 0.25;
constexpr double HeightY = 0.75;
constexpr double ShadowX = 0.375;
constexpr double ShadowY = 0.75;

inline QPointF heightOffset(double height) {
    return {-HeightX * height, -HeightY * height};
}

// Segment elevations shared by the atlas generator and the map composer.
inline QVector<int> stackOf(int id) {
    const auto type = static_cast<TileType>(id >= SideVariant && id < ActorBase ? id - SideVariant : id);
    if ((id >= RoofRed && id < CarpetRed) || (id >= RoofDark && id < RoofDark + 16)) return {0, 24, 48};
    if ((id >= StoneWall && id < LowWall) || (id >= MarbleWall && id < MarbleWall + 256) ||
        (id >= EasternWall && id < EasternWall + 256)) return {0, 24};
    if (id >= GateFront && id < GateFront + 4) return {0, 24};
    if ((id >= ObjectBase + 6 && id <= ObjectBase + 8) || id == ObjectBase + 16 || id == ObjectBase + 20 ||
        id == ObjectBase + 24 || id == ObjectBase + 28 || id == ObjectBase + 35 || id == ObjectBase + 36) return {0, 24};
    switch (type) {
    case TileType::DoorClosed: case TileType::DoorOpen:
    case TileType::PortcullisClosed: case TileType::PortcullisOpen:
    case TileType::Tree: case TileType::PineTree: case TileType::BanyanTree:
    case TileType::CoastalPalm: case TileType::MoonWillow:
    case TileType::CypressTree: case TileType::BambooClump: return {0, 24};
    case TileType::Boat: return {0, 16};
    default: return {0};
    }
}

inline int normalizeMask(int m) {
    if (!(m & N) || !(m & E)) m &= ~NE;
    if (!(m & S) || !(m & E)) m &= ~SE;
    if (!(m & S) || !(m & W)) m &= ~SW;
    if (!(m & N) || !(m & W)) m &= ~NW;
    return m;
}

} // namespace TileIds

#endif // TILEIDS_H
