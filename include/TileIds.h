#ifndef TILEIDS_H
#define TILEIDS_H

#include "GameTypes.h"
#include <QPointF>
#include <QStringList>
#include <QVector>
#include <iterator>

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

struct ObjectTraits {
    const char* name;
    bool twoHigh;  // picture is a stack of two segments
    bool animated; // four frames instead of one
};

// The position is part of the picture's number: add new objects at the end.
inline constexpr ObjectTraits objects[] = {
    {"barrel", false, false},
    {"crate", false, false},
    {"sack", false, false},
    {"anvil", false, false},
    {"table_feast", false, false},
    {"table_scrolls", false, false},
    {"bookshelf", true, false},
    {"banner_red", true, false},
    {"banner_blue", true, false},
    {"weapon_rack", false, false},
    {"bones", false, false},
    {"cracked_rune", false, false},
    {"flower_bed", false, false},
    {"potted_plant", false, false},
    {"candelabra", false, true},
    {"brazier", false, true},
    {"paper_lantern", true, true},
    {"water_jar", false, false},
    {"wine_jar", false, false},
    {"incense_burner", false, true},
    {"herb_cabinet", true, false},
    {"roast_feast", false, false},
    {"stone_bench", false, false},
    {"wagon", false, false},
    {"salt_lamp", true, true},
    {"anchor_post", false, false},
    {"fish_rack", false, false},
    {"moon_lotus", false, true},
    {"knight_statue", true, false},
    {"joust_dummy", false, false},
    {"forge_hearth", false, true},
    {"glow_mushroom", false, false},
    {"stalagmite", false, false},
    {"astral_orrery", false, true},
    {"coral_cluster", false, false},
    {"abyssal_obelisk", true, true},
    {"inn_banner", true, true},
    {"shop_plaque", false, false},
    {"stone_lion", false, false},
};
static_assert(ObjectBase + std::size(objects) <= GrassEdge);

inline const QStringList& objectNames() {
    static const QStringList names = [] {
        QStringList all;
        for (const ObjectTraits& object : objects) all.append(QString::fromLatin1(object.name));
        return all;
    }();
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
    if (id >= ObjectBase && id < ObjectBase + int(std::size(objects))) {
        return objects[id - ObjectBase].twoHigh ? QVector<int>{0, 24} : QVector<int>{0};
    }
    if (type == TileType::Boat) return {0, 16};
    return tileHas(type, TileTraits::TwoHigh) ? QVector<int>{0, 24} : QVector<int>{0};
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
