#ifndef TILETYPE_H
#define TILETYPE_H

#include <QChar>
#include <QColor>
#include <QHash>
#include <QString>
#include <iterator>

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
    BanyanTree,
    RoofDark,
    BambooFence,
    MoonGrass,
    MossFloor,
    ObsidianFloor,
    SunkenFloor,
    FlagstonePath,
    CoastalPalm,
    MoonWillow,
    CypressTree,
    BambooClump,
    MarbleWall,
    EasternWall,
    Count
};

// Everything the game needs to know about a kind of tile, apart from how neighbouring tiles join
// (TileComposer) and what its picture looks like (tools/tilegen). A new tile type needs one row here.
struct TileTraits {
    enum Flag : unsigned {
        Overlay = 1 << 0,       // drawn on top of the ground below it
        Walkable = 1 << 1,
        Opaque = 1 << 2,        // blocks line of sight
        LightSource = 1 << 3,
        Interactive = 1 << 4,
        Foliage = 1 << 5,
        NaturalGround = 1 << 6, // plants grow on it, unlike paths and paving
        Fixture = 1 << 7,       // never changes during play, so loading takes it from the current map
        Wall = 1 << 8,
        Roof = 1 << 9,
        TwoHigh = 1 << 10,      // picture is a stack of two segments
    };

    TileType type;
    const char* name;            // in the data files
    const char16_t* displayName; // used when a locale has no name for it
    char glyph;                  // in the map rows, 0 if only tileOverrides can place it
    QRgb minimapColor;
    unsigned flags;
};

namespace TileTraitsDetail {

constexpr unsigned Overlay = TileTraits::Overlay, Walkable = TileTraits::Walkable, Opaque = TileTraits::Opaque,
                   LightSource = TileTraits::LightSource, Interactive = TileTraits::Interactive,
                   Foliage = TileTraits::Foliage, NaturalGround = TileTraits::NaturalGround,
                   Fixture = TileTraits::Fixture, Wall = TileTraits::Wall, Roof = TileTraits::Roof,
                   TwoHigh = TileTraits::TwoHigh;

// In the order of TileType.
inline constexpr TileTraits table[] = {
    {TileType::Grass, "Grass", u"草地", '.', 0x52a840, Walkable | NaturalGround},
    {TileType::TallGrass, "TallGrass", u"高草", ',', 0x368432, Walkable},
    {TileType::Path, "Path", u"泥土小徑", ':', 0xc4884e, Walkable},
    {TileType::Cobble, "Cobble", u"石板路", 'c', 0x9ca0aa, Walkable},
    {TileType::WoodFloor, "WoodFloor", u"木地板", 'w', 0x9c5628, Walkable},
    {TileType::StoneFloor, "StoneFloor", u"石磚地面", 's', 0xd8cab0, Walkable},
    {TileType::DarkFloor, "DarkFloor", u"陰暗石地", 'd', 0x424856, Walkable},
    {TileType::Sand, "Sand", u"沙岸", 'a', 0xebd69a, Walkable | NaturalGround},
    {TileType::ShallowWater, "ShallowWater", u"淺水", '~', 0x2e7cae, 0},
    {TileType::DeepWater, "DeepWater", u"深海", 'W', 0x16366c, 0},
    {TileType::Bridge, "Bridge", u"木橋", 'b', 0xb29466, Overlay | Walkable},
    {TileType::Pier, "Pier", u"碼頭木棧", 'p', 0xb29466, Overlay | Walkable},
    {TileType::Lava, "Lava", u"熔岩裂縫", 'L', 0xee6020, LightSource},
    {TileType::CarpetRed, "CarpetRed", u"紅絨地毯", 'r', 0x588442, Overlay | Walkable},
    {TileType::CarpetBlue, "CarpetBlue", u"藍絨地毯", 'u', 0x588442, Overlay | Walkable},
    {TileType::Altar, "Altar", u"蝕月古祭壇", 'A', 0x588442, Overlay | Walkable | LightSource},
    {TileType::StoneWall, "StoneWall", u"石造城牆", '#', 0x847662, Opaque | Wall},
    {TileType::WoodWall, "WoodWall", u"木造牆面", 'H', 0x847662, Opaque | Wall},
    {TileType::DungeonWall, "DungeonWall", u"地城石壁", 'D', 0x847662, Opaque | Wall},
    {TileType::RoofRed, "RoofRed", u"紅瓦屋頂", 'R', 0x9c3a2c, Opaque | Roof},
    {TileType::RoofBlue, "RoofBlue", u"藍瓦屋頂", 'U', 0x3a5c98, Opaque | Roof},
    {TileType::Tree, "Tree", u"橡樹", 'T', 0x245226, Overlay | Opaque | Foliage | TwoHigh},
    {TileType::PineTree, "PineTree", u"松樹", 'P', 0x245226, Overlay | Opaque | Foliage | TwoHigh},
    {TileType::Bush, "Bush", u"灌木叢", 'f', 0x588442, Overlay | Foliage},
    {TileType::Mountain, "Mountain", u"岩山", '^', 0x588442, Opaque},
    {TileType::Fence, "Fence", u"木柵欄", 'F', 0x588442, Overlay},
    {TileType::Table, "Table", u"木桌", 't', 0x588442, Overlay},
    {TileType::Counter, "Counter", u"吧台", '=', 0x588442, Overlay},
    {TileType::DoorClosed, "DoorClosed", u"關閉的木門", '+', 0x588442, Overlay | Opaque | Interactive | TwoHigh},
    {TileType::DoorOpen, "DoorOpen", u"開啟的木門", '/', 0x588442, Overlay | Walkable | Interactive | TwoHigh},
    {TileType::PortcullisClosed, "PortcullisClosed", u"閉鎖的鐵閘", 'G', 0x588442, Overlay | TwoHigh},
    {TileType::PortcullisOpen, "PortcullisOpen", u"開啟的鐵閘", 0, 0x588442, Overlay | Walkable | TwoHigh},
    {TileType::ChestClosed, "ChestClosed", u"上鎖的寶箱", 'C', 0x588442, Overlay | Interactive},
    {TileType::ChestOpen, "ChestOpen", u"打開的寶箱", 0, 0x588442, Overlay | Walkable},
    {TileType::TorchWall, "TorchWall", u"燃燒的火把", 'i', 0x588442, Overlay | LightSource},
    {TileType::Campfire, "Campfire", u"營火", '*', 0x588442, Overlay | LightSource},
    {TileType::Bed, "Bed", u"旅店床鋪", 'B', 0x588442, Overlay | Walkable | Interactive},
    {TileType::Signpost, "Signpost", u"木製告示牌", '!', 0x588442, Overlay | Interactive | Fixture},
    {TileType::Boat, "Boat", u"渡輪小舟", 'V', 0x588442, Overlay | Walkable | Interactive},
    {TileType::LeverOff, "LeverOff", u"未拉下的機關拉桿", 'l', 0x588442, Overlay | Interactive},
    {TileType::LeverOn, "LeverOn", u"已啟動的機關拉桿", 0, 0x588442, Overlay | Interactive},
    {TileType::MoonStatueOff, "MoonStatueOff", u"黯淡的月石雕像", 'M', 0x588442, Overlay | Interactive},
    {TileType::MoonStatueOn, "MoonStatueOn", u"發光的月石雕像", 0, 0x588442, Overlay | LightSource | Interactive},
    {TileType::SevenStarPillarOff, "SevenStarPillarOff", u"沉寂的七星封印柱", '7', 0x588442, Overlay | Interactive},
    {TileType::SevenStarPillarOn, "SevenStarPillarOn", u"共鳴的七星封印柱", 0, 0x588442, Overlay | LightSource | Interactive},
    {TileType::MistBarrier, "MistBarrier", u"迷霧結界", 'X', 0x588442, Overlay},
    {TileType::Portal, "Portal", u"傳送光陣", 'O', 0x76deff, Overlay | Walkable | LightSource | Interactive | Fixture},
    {TileType::StairsDown, "StairsDown", u"向下的石階", '>', 0x76deff, Overlay | Walkable | Interactive},
    {TileType::StairsUp, "StairsUp", u"向上的石階", '<', 0x76deff, Overlay | Walkable | Interactive},
    {TileType::LowStoneWall, "LowStoneWall", u"石砌池緣", 0, 0x588442, Fixture},
    {TileType::BanyanTree, "BanyanTree", u"百年老榕樹", 'Y', 0x1c5c2a, Overlay | Opaque | Foliage | TwoHigh},
    {TileType::RoofDark, "RoofDark", u"青瓦飛簷", 'K', 0x48525c, Opaque | Roof},
    {TileType::BambooFence, "BambooFence", u"竹籬笆", 'z', 0x8a9856, Overlay},
    {TileType::MoonGrass, "MoonGrass", u"月露草地", 'm', 0x5eaab8, Walkable | NaturalGround},
    {TileType::MossFloor, "MossFloor", u"幽林苔地", 'v', 0x245840, Walkable | NaturalGround},
    {TileType::ObsidianFloor, "ObsidianFloor", u"黑曜星紋地", 'o', 0x221a3a, Walkable},
    {TileType::SunkenFloor, "SunkenFloor", u"海蝕古殿石", 'k', 0x2c6e76, Walkable},
    {TileType::FlagstonePath, "FlagstonePath", u"青石古街", 'g', 0x6e90a4, Walkable},
    {TileType::CoastalPalm, "CoastalPalm", u"海濱棕櫚樹", 'J', 0x3e843e, Overlay | Opaque | Foliage | TwoHigh},
    {TileType::MoonWillow, "MoonWillow", u"月輝銀柳", 'I', 0x7ebac6, Overlay | Opaque | Foliage | TwoHigh},
    {TileType::CypressTree, "CypressTree", u"儀仗柏樹", 'y', 0x22482e, Overlay | Opaque | Foliage | TwoHigh},
    {TileType::BambooClump, "BambooClump", u"翠竹叢", 'Z', 0x4e9448, Overlay | Opaque | Foliage | TwoHigh},
    {TileType::MarbleWall, "MarbleWall", u"白玉聖殿壁", 'Q', 0xdee0da, Opaque | Wall},
    {TileType::EasternWall, "EasternWall", u"白牆朱柱", 'E', 0xdacec2, Opaque | Wall},
};

constexpr bool isComplete() {
    if (std::size(table) != static_cast<std::size_t>(TileType::Count)) return false;
    for (std::size_t i = 0; i < std::size(table); ++i) {
        if (table[i].type != static_cast<TileType>(i)) return false;
        for (std::size_t j = 0; j < i; ++j) {
            if (table[i].glyph && table[i].glyph == table[j].glyph) return false;
        }
    }
    return true;
}
static_assert(isComplete(), "Every TileType needs one row, in order, and a glyph of its own or none");

} // namespace TileTraitsDetail

// Null for a value outside the enumeration, which a damaged save may contain.
constexpr const TileTraits* tileTraits(TileType t) {
    const int i = static_cast<int>(t);
    return i >= 0 && i < static_cast<int>(TileType::Count) ? &TileTraitsDetail::table[i] : nullptr;
}

constexpr bool tileHas(TileType t, unsigned flag) {
    const TileTraits* traits = tileTraits(t);
    return traits && (traits->flags & flag);
}

constexpr bool isOverlayTile(TileType t) { return tileHas(t, TileTraits::Overlay); }
constexpr bool isTileWalkable(TileType t) { return tileHas(t, TileTraits::Walkable); }
constexpr bool isTileOpaque(TileType t) { return tileHas(t, TileTraits::Opaque); }
constexpr bool isTileLightSource(TileType t) { return tileHas(t, TileTraits::LightSource); }
constexpr bool isTileInteractive(TileType t) { return tileHas(t, TileTraits::Interactive); }
constexpr bool isFoliage(TileType t) { return tileHas(t, TileTraits::Foliage); }
constexpr bool isNaturalGround(TileType t) { return tileHas(t, TileTraits::NaturalGround); }
constexpr bool isStaticFixture(TileType t) { return tileHas(t, TileTraits::Fixture); }
constexpr bool isWallTile(TileType t) { return tileHas(t, TileTraits::Wall); }
constexpr bool isRoofTile(TileType t) { return tileHas(t, TileTraits::Roof); }

inline QString tileDisplayName(TileType t) {
    const TileTraits* traits = tileTraits(t);
    return traits ? QString::fromUtf16(traits->displayName) : QStringLiteral("未知");
}

inline QString tileTypeToName(TileType t) {
    const TileTraits* traits = tileTraits(t);
    return traits ? QString::fromLatin1(traits->name) : QStringLiteral("Count");
}

inline bool tileTypeFromName(const QString& name, TileType* out) {
    static const QHash<QString, TileType> types = [] {
        QHash<QString, TileType> all;
        for (const TileTraits& traits : TileTraitsDetail::table) all.insert(QString::fromLatin1(traits.name), traits.type);
        return all;
    }();
    const auto it = types.constFind(name);
    if (it == types.constEnd()) return false;
    if (out) *out = it.value();
    return true;
}

// A letter no tile uses stands for grass.
inline TileType tileTypeFromGlyph(QChar glyph) {
    for (const TileTraits& traits : TileTraitsDetail::table) {
        if (traits.glyph && glyph == QLatin1Char(traits.glyph)) return traits.type;
    }
    return TileType::Grass;
}

#endif // TILETYPE_H
