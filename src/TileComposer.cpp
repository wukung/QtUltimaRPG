#include "TileComposer.h"
#include <algorithm>

namespace {

constexpr int HALF = 24;

bool isWall(TileType t) {
    return t == TileType::StoneWall || t == TileType::WoodWall || t == TileType::DungeonWall ||
           t == TileType::MarbleWall || t == TileType::EasternWall;
}
bool isRoof(TileType t) { return t == TileType::RoofRed || t == TileType::RoofBlue || t == TileType::RoofDark; }
bool isGate(TileType t) {
    return t == TileType::DoorClosed || t == TileType::DoorOpen || t == TileType::PortcullisClosed ||
           t == TileType::PortcullisOpen;
}
bool isCarpet(TileType t) { return t == TileType::CarpetRed || t == TileType::CarpetBlue; }
bool isWater(TileType t) { return t == TileType::ShallowWater || t == TileType::DeepWater; }
bool isAnimatedGround(TileType t) { return isWater(t) || t == TileType::Lava; }

// 牆與矮牆比地塊窄，地面要由兩側的鄰格決定。
bool splitsGround(TileType t) {
    return TileComposer::isWallLike(t) || t == TileType::LowStoneWall;
}

int wallBase(TileType t) {
    switch (t) {
    case TileType::WoodWall: return TileIds::WoodWall;
    case TileType::DungeonWall: return TileIds::DungeonWall;
    case TileType::MarbleWall: return TileIds::MarbleWall;
    case TileType::EasternWall: return TileIds::EasternWall;
    default: return TileIds::StoneWall;
    }
}

template <typename Pred>
int maskOf(const MapZone& z, int x, int y, const TileComposer::KnownFn& known, Pred joins) {
    using namespace TileIds;
    const struct { int dx, dy, bit; } dirs[8] = {{0, -1, N}, {1, 0, E}, {0, 1, S}, {-1, 0, W},
                                                 {1, -1, NE}, {1, 1, SE}, {-1, 1, SW}, {-1, -1, NW}};
    int m = 0;
    for (const auto& d : dirs) {
        const int nx = x + d.dx, ny = y + d.dy;
        // 地圖外視為相連，邊界的牆才不會露出斷面。未探索的鄰格也一律視為相連，接縫才不會透露那裡有什麼。
        if (!z.inBounds(nx, ny) || (known && !known(nx, ny)) || joins(z.tileAt(nx, ny))) m |= d.bit;
    }
    return normalizeMask(m);
}

TileType floorAt(const MapZone& z, int x, int y, const TileComposer::KnownFn& known) {
    const TileType fallback = z.isDungeon ? TileType::DarkFloor : TileType::Grass;
    if (z.isBasin(x, y, known)) return TileType::ShallowWater;
    const TileType g = z.groundAt(x, y);
    if (splitsGround(g) || isOverlayTile(g) || g == TileType::Mountain) return fallback;
    return g;
}

TilePlacement ground(TileType t, int x, int y, const QRect& clip = QRect()) {
    TilePlacement p;
    p.id = static_cast<int>(t);
    // 靜態地面有 2x2 種拼接，依座標選用，看不出單格重複
    p.frame = isAnimatedGround(t) ? -1 : ((x & 1) | ((y & 1) << 1));
    p.clip = clip;
    return p;
}

} // namespace

bool TileComposer::isWallLike(TileType t) {
    return isWall(t) || isRoof(t) || isGate(t) || t == TileType::TorchWall;
}

int TileComposer::liftAt(const MapZone& z, int x, int y) {
    const TileType t = z.tileAt(x, y);
    return (t == TileType::Table || t == TileType::Counter) ? TABLE_HEIGHT : 0;
}

QVector<TilePlacement> TileComposer::compose(const MapZone& z, int x, int y, const KnownFn& known) {
    QVector<TilePlacement> out;
    if (!z.inBounds(x, y)) return out;
    const TileType t = z.tileAt(x, y);
    // 加入一個圖塊；高物依 stackOf 由下往上逐節疊起。
    auto add = [&](int id, TileLayer layer, int frame = -1, int lift = 0) {
        const QVector<int> lifts = TileIds::stackOf(id);
        for (int i = 0; i < lifts.size(); ++i) {
            TilePlacement p;
            p.id = id + i * TileIds::LevelStep;
            p.layer = layer;
            p.frame = frame;
            p.lift = lift + lifts[i];
            out.append(p);
        }
    };

    // 地面
    if (splitsGround(t)) {
        for (int q = 0; q < 4; ++q) {
            const int dx = (q & 1) ? 1 : -1, dy = (q & 2) ? 1 : -1;
            const int cand[3][2] = {{x + dx, y}, {x, y + dy}, {x + dx, y + dy}};
            for (const auto& c : cand) {
                // 先確認看過這一格，再讀它的類型
                if (!z.inBounds(c[0], c[1]) || (known && !known(c[0], c[1]))) continue;
                if (splitsGround(z.tileAt(c[0], c[1]))) continue;
                TilePlacement g = ground(floorAt(z, c[0], c[1], known), x, y,
                                         QRect(dx > 0 ? HALF : 0, dy > 0 ? HALF : 0, HALF, HALF));
                g.source = QPoint(c[0], c[1]);
                out.append(g);
                break;
            }
        }
    } else {
        const TileType g = floorAt(z, x, y, known);
        out.append(ground(g, x, y));
        const int d[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
        for (int side = 0; side < 4; ++side) {
            const int nx = x + d[side][0], ny = y + d[side][1];
            if (!z.inBounds(nx, ny) || splitsGround(z.tileAt(nx, ny)) || (known && !known(nx, ny))) continue;
            const TileType n = floorAt(z, nx, ny, known);
            const bool grassy = n == TileType::Grass || n == TileType::TallGrass;
            if (isWater(g) && !z.isBasin(x, y, known) && !isAnimatedGround(n)) add(TileIds::ShoreEdge + side, TileLayer::Edge, 0);
            else if (grassy && (g == TileType::Path || g == TileType::Sand || g == TileType::Cobble))
                add(TileIds::GrassEdge + side, TileLayer::Edge, 0);
        }
    }

    // 地塊本身
    const int id = static_cast<int>(t);
    if (isWall(t)) {
        add(wallBase(t) + maskOf(z, x, y, known, isWallLike), TileLayer::Standing, 0);
    } else if (t == TileType::TorchWall) {
        const TileType m = z.groundAt(x, y);
        const int mask = maskOf(z, x, y, known, isWallLike);
        add(wallBase(m) + mask, TileLayer::Standing, 0);
        bool side = (mask & TileIds::S) && !(mask & TileIds::E);
        if (known && !known(x + 1, y)) {
            // 東側未探索，改由牆的走向判斷
            side = (mask & TileIds::N) && (mask & TileIds::S) && !(mask & TileIds::W);
        }
        add(id + (side ? TileIds::SideVariant : 0), TileLayer::Standing);
    } else if (t == TileType::LowStoneWall) {
        add(TileIds::LowWall + maskOf(z, x, y, known, [](TileType n) { return n == TileType::LowStoneWall; }), TileLayer::Standing, 0);
    } else if (isRoof(t)) {
        const int mask = maskOf(z, x, y, known, isWallLike) & (TileIds::E | TileIds::S | TileIds::W);
        const int base = (t == TileType::RoofBlue) ? TileIds::RoofBlue
                       : (t == TileType::RoofDark) ? TileIds::RoofDark
                                                   : TileIds::RoofRed;
        add(base + mask, TileLayer::Standing, 0);
    } else if (isGate(t)) {
        // 南北都接牆、東西沒有時，門開在南北向的牆上
        const int mask = maskOf(z, x, y, known, isWallLike);
        const int ns = !!(mask & TileIds::N) + !!(mask & TileIds::S), ew = !!(mask & TileIds::E) + !!(mask & TileIds::W);
        const bool side = ns > ew;
        add(id + (side ? TileIds::SideVariant : 0), TileLayer::Standing, 0);
        if (side) {
            const int first = out.size();
            const int gate = t == TileType::DoorClosed ? 0 : t == TileType::DoorOpen ? 1 : t == TileType::PortcullisClosed ? 2 : 3;
            add(TileIds::GateFront + gate, TileLayer::Standing, 0);
            for (int i = first; i < out.size(); ++i) out[i].front = true;
        }
    } else if (t == TileType::SevenStarPillarOff || t == TileType::SevenStarPillarOn) {
        // 柱座、兩節相同的柱身、柱頂
        const int lit = t == TileType::SevenStarPillarOn;
        add(id, TileLayer::Standing);
        add(TileIds::PillarShaft + lit, TileLayer::Standing, -1, 8);
        add(TileIds::PillarShaft + lit, TileLayer::Standing, -1, 32);
        add(TileIds::PillarCapital + lit, TileLayer::Standing, -1, 56);
    } else if (t == TileType::Counter || t == TileType::Fence || t == TileType::BambooFence) {
        const int mask = maskOf(z, x, y, known, [t](TileType n) { return n == t; }) & 15;
        const int base = (t == TileType::Counter)     ? TileIds::Counter
                       : (t == TileType::BambooFence) ? TileIds::BambooFence
                                                      : TileIds::Fence;
        add(base + mask, TileLayer::Standing, 0);
    } else if (isCarpet(t)) {
        const int mask = maskOf(z, x, y, known, [t](TileType n) { return n == t; }) & 15;
        add((t == TileType::CarpetRed ? TileIds::CarpetRed : TileIds::CarpetBlue) + mask, TileLayer::Flat, 0);
    } else if (t == TileType::Bridge || t == TileType::Pier || t == TileType::Altar || t == TileType::StairsDown) {
        add(id, TileLayer::Flat);
    } else if (isOverlayTile(t) || t == TileType::Mountain) {
        add(id, TileLayer::Standing);
    }

    // 擺放在這一格的物件
    QVector<const MapObject*> objs;
    for (const MapObject& o : z.objects) if (o.x == x && o.y == y) objs.append(&o);
    std::stable_sort(objs.begin(), objs.end(), [](const MapObject* a, const MapObject* b) { return a->zOrder < b->zOrder; });
    const int lift = liftAt(z, x, y);
    for (const MapObject* o : objs) {
        const int oid = TileIds::objectId(o->objectId);
        // 桌面高度由家具決定；其他情況才使用資料中的 offsetY
        if (oid < 0) continue;
        const int first = out.size();
        add(oid, TileLayer::Object, -1, lift ? lift : -o->offsetY);
        for (int i = first; i < out.size(); ++i) out[i].onTable = lift > 0;
    }
    return out;
}
