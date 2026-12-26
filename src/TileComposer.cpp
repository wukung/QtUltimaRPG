#include "TileComposer.h"
#include <algorithm>

namespace {

constexpr int HALF = 24;

bool isWall(TileType t) {
    return t == TileType::StoneWall || t == TileType::WoodWall || t == TileType::DungeonWall;
}
bool isRoof(TileType t) { return t == TileType::RoofRed || t == TileType::RoofBlue; }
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
    default: return TileIds::StoneWall;
    }
}

template <typename Pred>
int maskOf(const MapZone& z, int x, int y, Pred joins) {
    using namespace TileIds;
    const struct { int dx, dy, bit; } dirs[8] = {{0, -1, N}, {1, 0, E}, {0, 1, S}, {-1, 0, W},
                                                 {1, -1, NE}, {1, 1, SE}, {-1, 1, SW}, {-1, -1, NW}};
    int m = 0;
    for (const auto& d : dirs) {
        // 地圖外視為相連，邊界的牆才不會露出斷面
        if (!z.inBounds(x + d.dx, y + d.dy) || joins(z.tileAt(x + d.dx, y + d.dy))) m |= d.bit;
    }
    return normalizeMask(m);
}

bool isBasin(const MapZone& z, int x, int y) {
    if (z.tileAt(x, y) != TileType::StoneFloor) return false;
    const int d[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
    return std::any_of(std::begin(d), std::end(d), [&](const int* v) {
        return z.inBounds(x + v[0], y + v[1]) && z.tileAt(x + v[0], y + v[1]) == TileType::LowStoneWall;
    });
}

TileType floorAt(const MapZone& z, int x, int y) {
    const TileType fallback = z.isDungeon ? TileType::DarkFloor : TileType::Grass;
    if (isBasin(z, x, y)) return TileType::ShallowWater;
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
    auto add = [&](int id, TileLayer layer, int frame = -1, int lift = 0, double lean = TileIds::LeanWall) {
        const TileIds::Stack st = TileIds::stackOf(id);
        for (int i = 0; i < st.lifts.size(); ++i) {
            TilePlacement p;
            p.id = id + i * TileIds::LevelStep;
            p.layer = layer;
            p.frame = frame;
            p.lift = lift + st.lifts[i];
            p.lean = i ? st.lean : lean;
            out.append(p);
        }
    };

    // 地面
    if (splitsGround(t)) {
        for (int q = 0; q < 4; ++q) {
            const int dx = (q & 1) ? 1 : -1, dy = (q & 2) ? 1 : -1;
            const int cand[3][2] = {{x + dx, y}, {x, y + dy}, {x + dx, y + dy}};
            for (const auto& c : cand) {
                if (!z.inBounds(c[0], c[1]) || splitsGround(z.tileAt(c[0], c[1]))) continue;
                if (!known || known(c[0], c[1])) {
                    TilePlacement g = ground(floorAt(z, c[0], c[1]), x, y,
                                             QRect(dx > 0 ? HALF : 0, dy > 0 ? HALF : 0, HALF, HALF));
                    g.source = QPoint(c[0], c[1]);
                    out.append(g);
                }
                break;
            }
        }
    } else {
        const TileType g = floorAt(z, x, y);
        out.append(ground(g, x, y));
        const int d[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
        for (int side = 0; side < 4; ++side) {
            const int nx = x + d[side][0], ny = y + d[side][1];
            if (!z.inBounds(nx, ny) || splitsGround(z.tileAt(nx, ny)) || (known && !known(nx, ny))) continue;
            const TileType n = floorAt(z, nx, ny);
            const bool grassy = n == TileType::Grass || n == TileType::TallGrass;
            if (isWater(g) && !isBasin(z, x, y) && !isAnimatedGround(n)) add(TileIds::ShoreEdge + side, TileLayer::Edge, 0);
            else if (grassy && (g == TileType::Path || g == TileType::Sand || g == TileType::Cobble))
                add(TileIds::GrassEdge + side, TileLayer::Edge, 0);
        }
    }

    // 地塊本身
    const int id = static_cast<int>(t);
    if (isWall(t)) {
        add(wallBase(t) + maskOf(z, x, y, isWallLike), TileLayer::Standing, 0);
    } else if (t == TileType::TorchWall) {
        const TileType m = z.groundAt(x, y);
        const int mask = maskOf(z, x, y, isWallLike);
        add(wallBase(m) + mask, TileLayer::Standing, 0);
        const bool side = (mask & TileIds::S) && !(mask & TileIds::E);
        add(id + (side ? TileIds::SideVariant : 0), TileLayer::Standing);
    } else if (t == TileType::LowStoneWall) {
        add(TileIds::LowWall + maskOf(z, x, y, [](TileType n) { return n == TileType::LowStoneWall; }), TileLayer::Standing, 0);
    } else if (isRoof(t)) {
        const int mask = maskOf(z, x, y, isWallLike) & (TileIds::E | TileIds::S | TileIds::W);
        add((t == TileType::RoofBlue ? TileIds::RoofBlue : TileIds::RoofRed) + mask, TileLayer::Standing, 0);
    } else if (isGate(t)) {
        // 南北都接牆、東西沒有時，門開在南北向的牆上
        const int mask = maskOf(z, x, y, isWallLike);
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
        add(TileIds::PillarShaft + lit, TileLayer::Standing, -1, 8, TileIds::LeanUpright);
        add(TileIds::PillarShaft + lit, TileLayer::Standing, -1, 32, TileIds::LeanUpright);
        add(TileIds::PillarCapital + lit, TileLayer::Standing, -1, 56, TileIds::LeanUpright);
    } else if (t == TileType::Counter || t == TileType::Fence) {
        const int mask = maskOf(z, x, y, [t](TileType n) { return n == t; }) & 15;
        add((t == TileType::Counter ? TileIds::Counter : TileIds::Fence) + mask, TileLayer::Standing, 0);
    } else if (isCarpet(t)) {
        const int mask = maskOf(z, x, y, [t](TileType n) { return n == t; }) & 15;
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
