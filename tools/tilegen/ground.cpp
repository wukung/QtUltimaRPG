#include "model.h"

namespace tilegen {

namespace {

double vnoise(double x, double y, int period, int seed) {
    const int xi = fl(x), yi = fl(y);
    double fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    auto h = [&](int a, int b) { return hash(wrap(a, period), wrap(b, period), seed) / 255.0; };
    return (h(xi, yi) * (1 - fx) + h(xi + 1, yi) * fx) * (1 - fy) + (h(xi, yi + 1) * (1 - fx) + h(xi + 1, yi + 1) * fx) * fy;
}

struct Cell { double d1 = 1e9, d2 = 1e9; int id = 0; double dx = 0, dy = 0; };
Cell voronoi(double x, double y, int n, double size, int seed) {
    Cell r;
    const int cx = fl(x / size), cy = fl(y / size);
    for (int j = cy - 1; j <= cy + 1; ++j) for (int i = cx - 1; i <= cx + 1; ++i) {
        const int wi = wrap(i, n), wj = wrap(j, n);
        const double px = (i + 0.2 + 0.6 * hash(wi, wj, seed) / 255.0) * size;
        const double py = (j + 0.2 + 0.6 * hash(wi, wj, seed + 1) / 255.0) * size;
        const double d = std::hypot(x - px, y - py);
        if (d < r.d1) { r.d2 = r.d1; r.d1 = d; r.id = wi * 31 + wj * 7; r.dx = x - px; r.dy = y - py; }
        else if (d < r.d2) r.d2 = d;
    }
    return r;
}

Col grassAt(int x, int y, bool tall) {
    const double n = vnoise(x / 12.0, y / 12.0, 8, 5);
    Col c = mix({62, 116, 44}, {88, 146, 58}, std::round(n * 4) / 4);
    // 短草葉：亮尖端加暗根部
    for (int dy = 0; dy < (tall ? 7 : 3); ++dy) {
        const int h = hash(wrap(x, 96), wrap(y + dy, 96), 17);
        if (h > (tall ? 232 : 244)) return dy == (tall ? 6 : 2) ? mul(c, 1.35) : mul(c, dy == 0 ? 0.72 : 1.15);
    }
    return c;
}

Col groundAt(TileType t, int x, int y, int f) {
    switch (t) {
    case TileType::Grass: return grassAt(x, y, false);
    case TileType::TallGrass: return grassAt(x, y, true);
    case TileType::Path: {
        Col c = mix({150, 114, 74}, {176, 140, 94}, std::round(vnoise(x / 8.0, y / 8.0, 12, 8) * 4) / 4);
        const Cell v = voronoi(x, y, 6, 16, 70);
        if (v.d1 < 2.0 && hash(v.id, 0, 4) > 120) return v.dy < 0 ? Col{196, 178, 148} : Col{112, 88, 62};
        return c;
    }
    case TileType::Cobble: {
        const Cell v = voronoi(x, y, 8, 12, 31);
        const double e = v.d2 - v.d1;
        if (e < 1.6) return {74, 70, 70};
        Col c = mix({130, 126, 122}, {164, 156, 144}, hash(v.id, 1, 6) / 255.0);
        if (e < 3.4) return mul(c, v.dx + v.dy < 0 ? 1.18 : 0.78);
        return c;
    }
    case TileType::StoneFloor: case TileType::DarkFloor: {
        const bool dark = t == TileType::DarkFloor;
        const int off = (y / 24) % 2 ? 12 : 0, u = wrap(x + off, 96), lx = u % 24, ly = y % 24;
        Col c = mul(dark ? Col{72, 70, 84} : Col{168, 160, 146}, 0.92 + 0.16 * hash(u / 24, y / 24, 12) / 255.0);
        if (lx == 0 || ly == 0) return mul(c, 0.6);
        if (lx == 1 || ly == 1) return mul(c, 1.14);
        return mul(c, 0.97 + 0.06 * hash(x / 2, y / 2, 13) / 255.0);
    }
    case TileType::WoodFloor: {
        const int row = y / 8, joint = wrap(x + hash(row, 0, 5), 48);
        Col c = mul({160, 112, 66}, 0.88 + 0.2 * hash(row, wrap(x + hash(row, 0, 5), 96) / 48, 6) / 255.0);
        if (y % 8 == 0 || joint == 0) return mul(c, 0.62);
        if (y % 8 == 1) return mul(c, 1.1);
        return hash(x / 6, y, 7) > 225 ? mul(c, 0.88) : c;
    }
    case TileType::Sand: {
        const double n = vnoise(x / 12.0, y / 12.0, 8, 9);
        const int r = wrap(fl(y + 3 * std::sin(x * 2 * PI / 48) + n * 4), 12);
        return r == 0 ? Col{198, 172, 118} : r == 1 ? Col{236, 216, 164} : Col{218, 194, 140};
    }
    case TileType::ShallowWater: case TileType::DeepWater: {
        const bool deep = t == TileType::DeepWater;
        Col c = deep ? Col{26, 62, 112} : Col{48, 108, 156};
        const double w = std::sin(x * 2 * PI / 48 + f * PI / 2) + std::sin((x + 2 * y) * 2 * PI / 48 - f * PI / 2);
        const int r = wrap(fl(y + 1.6 * w), 16);
        const bool gap = vnoise(x / 8.0, y / 8.0, 6, 40 + 0) > 0.5;
        if (r == 0 && gap) return mul(c, deep ? 1.5 : 1.55);
        if (r == 1 && gap) return mul(c, 0.85);
        return c;
    }
    case TileType::Lava: {
        const Cell v = voronoi(x + 1.5 * std::sin(y * 2 * PI / 48 + f * PI / 2), y, 4, 12, 55);
        const double e = v.d2 - v.d1;
        if (e < 1.5) return {255, 226, 110};
        if (e < 3.2) return {244, 136, 36};
        return mix({120, 34, 20}, {168, 52, 24}, hash(v.id, 2, 5) / 255.0);
    }
    case TileType::MoonGrass: {
        const double n = vnoise(x / 10.0, y / 10.0, 8, 92);
        Col c = mix({62, 118, 128}, {96, 162, 174}, std::round(n * 4) / 4);
        const int h = hash(wrap(x, 96), wrap(y, 96), 94);
        if (h > 250) return {220, 246, 255};
        if (h > 236) return mul(c, 1.24);
        if (h < 18) return mul(c, 0.78);
        return c;
    }
    case TileType::MossFloor: {
        const double n = vnoise(x / 9.0, y / 9.0, 10, 101);
        Col c = mix({42, 74, 42}, {74, 108, 58}, std::round(n * 4) / 4);
        const int h = hash(wrap(x, 96), wrap(y, 96), 103);
        if (h > 240) return {108, 86, 56}; // fallen pine needle
        if (h < 22) return mul(c, 0.72);
        return c;
    }
    case TileType::ObsidianFloor: {
        const int off = (y / 24) % 2 ? 12 : 0, u = wrap(x + off, 96), lx = u % 24, ly = y % 24;
        Col c = mul({42, 34, 62}, 0.9 + 0.2 * hash(u / 24, y / 24, 107) / 255.0);
        if (lx == 0 || ly == 0) return {112, 92, 54}; // faint gilded star-grid seam
        if (lx == 1 || ly == 1) return mul(c, 1.25);
        if ((lx == 12 && ly == 12) && hash(u / 24, y / 24, 109) > 150) return {198, 168, 92};
        return c;
    }
    case TileType::SunkenFloor: {
        const int off = (y / 24) % 2 ? 12 : 0, u = wrap(x + off, 96), lx = u % 24, ly = y % 24;
        Col c = mul({58, 92, 98}, 0.88 + 0.2 * hash(u / 24, y / 24, 113) / 255.0);
        if (lx == 0 || ly == 0) return {30, 52, 58};
        if (lx == 1 || ly == 1) return mul(c, 1.2);
        const int h = hash(x / 3, y / 3, 115);
        if (h > 228) return {54, 128, 104}; // sea algae patina
        return c;
    }
    case TileType::FlagstonePath: {
        const int row = y / 16;
        const int off = (row & 1) ? 12 : 0;
        const int u = wrap(x + off, 96), lx = u % 24, ly = y % 16;
        Col c = mul({136, 144, 152}, 0.9 + 0.16 * hash(u / 24, row, 121) / 255.0);
        if (lx == 0 || ly == 0) return {78, 82, 88};
        if (lx == 1 || ly == 1) return mul(c, 1.15);
        return mul(c, 0.96 + 0.08 * hash(x / 2, y / 2, 123) / 255.0);
    }
    default: return CLEAR;
    }
}

} // namespace

void makeGround() {
    const QVector<QPair<TileType, QString>> kinds = {
        {TileType::Grass, "grass"}, {TileType::TallGrass, "tall_grass"}, {TileType::Path, "path"},
        {TileType::Cobble, "cobble"}, {TileType::WoodFloor, "wood_floor"}, {TileType::StoneFloor, "stone_floor"},
        {TileType::DarkFloor, "dark_floor"}, {TileType::Sand, "sand"}, {TileType::ShallowWater, "shallow_water"},
        {TileType::DeepWater, "deep_water"}, {TileType::Lava, "lava"},
        {TileType::MoonGrass, "moon_grass"}, {TileType::MossFloor, "moss_floor"},
        {TileType::ObsidianFloor, "obsidian_floor"}, {TileType::SunkenFloor, "sunken_floor"},
        {TileType::FlagstonePath, "flagstone_path"}};
    for (const auto& kind : kinds) {
        const bool anim = kind.first == TileType::ShallowWater || kind.first == TileType::DeepWater || kind.first == TileType::Lava;
        for (int f = 0; f < 4; ++f) { // 靜態地面：96x96 的四個象限；水與熔岩：四格動畫
            QImage img = blank();
            for (int y = 0; y < T; ++y) for (int x = 0; x < T; ++x)
                put(img, x, y, anim ? groundAt(kind.first, x, y, f) : groundAt(kind.first, x + (f & 1) * T, y + (f >> 1) * T, 0));
            emitImage(int(kind.first), f, img, 0, 0, kind.second);
        }
    }
    // 草地蓋過道路、水岸：不規則邊緣
    for (int side = 0; side < 4; ++side) {
        QImage g = blank(), s = blank();
        for (int a = 0; a < T; ++a) {
            const int depth = 3 + int(5 * vnoise(a / 6.0, side, 8, 60));
            for (int d = 0; d < 14; ++d) {
                const int x = side == 1 ? T - 1 - d : side == 3 ? d : a, y = side == 0 ? d : side == 2 ? T - 1 - d : a;
                if (d < depth) put(g, x, y, mul(grassAt(x, y, false), d == depth - 1 ? 0.7 : 1.0));
                if (side == 0) { // 北岸看得到堤面
                    if (d < depth) put(s, x, y, mul({132, 100, 66}, 0.8 + 0.3 * hash(a / 4, d / 3, 2) / 255.0));
                    else if (d < depth + 3) put(s, x, y, {16, 48, 82, 150});
                    else if (d == depth + 4) put(s, x, y, {206, 230, 236, 190});
                } else if (d < depth - 1) put(s, x, y, d == depth - 2 ? Col{206, 230, 236, 210} : Col{206, 180, 126});
            }
        }
        emitImage(TileIds::GrassEdge + side, 0, g, 0, 0, "grass_edge");
        emitImage(TileIds::ShoreEdge + side, 0, s, 0, 0, "shore_edge");
    }
    for (int m = 0; m < 16; ++m) for (int red = 0; red < 2; ++red) {
        QImage img = blank();
        const Col base = red ? Col{150, 36, 42} : Col{40, 66, 140};
        for (int y = 0; y < T; ++y) for (int x = 0; x < T; ++x) {
            int d = 99;
            if (!(m & TileIds::N)) d = qMin(d, y - 2);
            if (!(m & TileIds::S)) d = qMin(d, T - 3 - y);
            if (!(m & TileIds::W)) d = qMin(d, x - 2);
            if (!(m & TileIds::E)) d = qMin(d, T - 3 - x);
            if (d < 0) continue;
            Col c = mul(base, ((x + y) & 1) ? 1.0 : 0.94);
            const int dia = std::abs(x - 24) + std::abs(y - 24);
            if (dia == 12 || dia < 3) c = GOLD; else if (dia < 12) c = mul(base, 1.25);
            if (d == 0) c = mul(base, 0.6); else if (d == 4 || d == 5) c = GOLD;
            put(img, x, y, c);
        }
        emitImage((red ? TileIds::CarpetRed : TileIds::CarpetBlue) + m, 0, img, 0, 0, red ? "carpet_red" : "carpet_blue");
    }
    // 貼地的木棧道、橋、祭壇地紋
    QImage pier = blank(), bridge = blank();
    for (int y = 0; y < T; ++y) for (int x = 0; x < T; ++x) {
        Col c = mul({156, 118, 78}, 0.86 + 0.24 * hash(0, y / 8, 81) / 255.0);
        if (y % 8 == 0) c = {40, 40, 48}; else if (y % 8 == 1) c = mul(c, 1.15);
        if (y % 8 == 4 && (x == 5 || x == 42)) c = IRON_D;
        put(pier, x, y, c);
        put(bridge, x, y, mul(c, 0.86));
    }
    emitImage(int(TileType::Pier), 0, pier, 0, 0, "pier");
    emitImage(int(TileType::Bridge), 0, bridge, 0, 0, "bridge");
    for (int f = 0; f < 4; ++f) {
        QImage a = blank();
        const double pulse = 0.8 + 0.2 * std::sin(f * PI / 2);
        for (int y = 0; y < T; ++y) for (int x = 0; x < T; ++x) {
            const double d = std::hypot(x - 23.5, y - 23.5);
            Col c = mul({92, 44, 62}, 0.94 + 0.1 * hash(x / 4, y / 4, 3) / 255.0);
            if (x == 0 || y == 0) c = mul(c, 0.55); else if (x == 1 || y == 1) c = mul(c, 1.3);
            if (std::abs(d - 17) < 1 || (d < 17 && std::abs(std::hypot(x - 29.5, y - 23.5) - 13) < 0.9)) c = mul({250, 128, 160}, pulse);
            put(a, x, y, c);
        }
        emitImage(int(TileType::Altar), f, a, 0, 0, "altar");
    }
}

} // namespace tilegen
