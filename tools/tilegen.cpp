// 離線產圖工具：以簡單的 3D 形體描述每個物件，用同一個斜投影算出像素圖，
// 輸出 assets/tileset.png（單一圖塊檔）與 assets/tileset.tsv（編號索引）。
// 用法：tilegen <輸出資料夾>
//
// 座標：x 向東、y 向南、z 向上，一格為 48x48。
// Projection: ground (x, y) plus the shared height offset.
#include "TileIds.h"
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QTextStream>
#include <cmath>
#include <functional>

namespace {

constexpr int T = 48;
constexpr double WALL_H = 48;  // 牆高：兩節，高過人物
constexpr double PI = 3.14159265358979;

struct V { double x = 0, y = 0, z = 0; };
V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V operator*(V a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V unit(V a) { return a * (1.0 / std::sqrt(dot(a, a))); }

struct Col { int r = 0, g = 0, b = 0, a = 255; bool glow = false; };
Col mul(Col c, double f) {
    auto q = [&](int v) { return qBound(0, int(v * f + 0.5), 255); };
    return {q(c.r), q(c.g), q(c.b), c.a, c.glow};
}
Col mix(Col a, Col b, double t) {
    return {int(a.r + (b.r - a.r) * t), int(a.g + (b.g - a.g) * t), int(a.b + (b.b - a.b) * t), a.a, a.glow};
}
Col glow(int r, int g, int b, int a = 255) { return {r, g, b, a, true}; }

int hash(int x, int y, int seed) {
    unsigned h = unsigned(x) * 374761393u + unsigned(y) * 668265263u + unsigned(seed) * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return int((h ^ (h >> 16)) & 255u);
}
int wrap(int v, int m) { return ((v % m) + m) % m; }
int fl(double v) { return int(std::floor(v)); }

using Tex = std::function<Col(V p, V n)>;
Tex flat(Col c) { return [c](V, V) { return c; }; }
Tex speckle(Col c, int seed, double amt = 0.12) {
    return [=](V p, V) { return mul(c, 1.0 + amt * (hash(fl(p.x / 2), fl((p.y + p.z * 3) / 2), seed) - 128) / 128.0); };
}

const Col WOOD{146, 98, 54}, WOOD_D{104, 66, 36}, WOOD_L{178, 128, 76}, IRON{128, 136, 150}, IRON_D{74, 80, 94};
const Col STONE{150, 146, 140}, STONE_D{104, 102, 104}, GOLD{222, 178, 66}, PAPER{232, 218, 180};
const Col SKIN{234, 188, 146}, INK{22, 18, 24}, LEAF{70, 138, 56}, CLEAR{0, 0, 0, 0};

Tex woodTex(Col c, bool vertical = false) {
    return [=](V p, V n) {
        const double u = n.z > 0.5 ? p.y : (vertical ? (std::abs(n.x) > 0.5 ? p.y : p.x) : p.z);
        const double v = n.z > 0.5 ? p.x : (vertical ? p.z : p.x + p.y);
        const int plank = fl(u / 6);
        const double seam = u - plank * 6;
        if (seam < 0.35) return mul(c, 0.64);
        const double grain = std::sin(u * 7 + 1.3 * std::sin(v * 0.23 + plank));
        const double variation = hash(plank, 2, 3) / 255.0;
        return mul(c, 0.89 + 0.17 * variation + 0.05 * grain + (seam < 1 ? 0.11 : 0.0));
    };
}

// Dress the stone with recessed joints, lit bevels, and mineral variation.
Tex blockTex(Col c, double cw = 14, double ch = 8) {
    return [=](V p, V n) {
        const bool top = n.z > 0.5;
        const double u = top || std::abs(n.y) > 0.5 ? p.x : p.y;
        const double v = top ? p.y : p.z;
        const int row = fl(v / ch);
        const double staggered = u + (row & 1 ? cw / 2 : 0);
        const int column = fl(staggered / cw);
        const double x = staggered - column * cw;
        const double y = v - row * ch;
        const double edge = qMin(qMin(x, cw - x), qMin(y, ch - y));
        if (edge < 0.34) return mul(c, 0.57);
        const double stone = hash(column, row, 21) / 255.0;
        const double grain = hash(fl(u * 1.5), fl(v * 1.5), 9) / 255.0;
        const double bevel = x < 1.05 || y > ch - 1.05 ? 0.16 : edge < 1 ? -0.12 : 0.0;
        return mul(c, 0.84 + 0.19 * stone + 0.08 * grain + bevel + (top ? 0.1 : 0.0));
    };
}

struct Plane { V n; double d; };
struct Prim {
    QVector<Plane> planes; // 凸多面體；空的代表橢球
    V c, r;
    Tex tex;
};

struct Model {
    QVector<Prim> prims;
    bool clip = false; // 只保留落在本格內的部分，讓相鄰圖塊無縫銜接
    bool shadow = true;
    bool segment = false; // 可重複堆疊的一節：上下都會接其他節
    double scale = 1.0;   // 以腳下 (24, 36) 為中心縮放
    // 角色朝向：把「左、前」轉成世界座標
    std::function<V(V)> xf = [](V p) { return p; };

    void convex(QVector<Plane> ps, Tex t) { prims.append({ps, {}, {}, t}); }
    void box(double x0, double y0, double z0, double x1, double y1, double z1, Tex t) {
        const V a = xf({x0, y0, z0}), b = xf({x1, y1, z1});
        convex({{{1, 0, 0}, qMax(a.x, b.x)}, {{-1, 0, 0}, -qMin(a.x, b.x)},
                {{0, 1, 0}, qMax(a.y, b.y)}, {{0, -1, 0}, -qMin(a.y, b.y)},
                {{0, 0, 1}, z1}, {{0, 0, -1}, -z0}}, t);
    }
    void ell(V c, V r, Tex t) {
        const V o = xf({0, 0, 0}), rr = xf(r) - o;
        prims.append({{}, xf(c), {std::abs(rr.x), std::abs(rr.y), r.z}, t});
    }
    // 直立多角柱，可上下不同粗細
    void prism(V c, double rx, double ry, double h, double top, Tex t, int sides = 12) {
        const V o = xf({0, 0, 0}), rr = xf({rx, ry, 0}) - o, cc = xf(c);
        const double ax = std::abs(rr.x), ay = std::abs(rr.y);
        QVector<Plane> ps = {{{0, 0, 1}, c.z + h}, {{0, 0, -1}, -c.z}};
        for (int i = 0; i < sides; ++i) {
            const double a = 2 * PI * (i + 0.5) / sides;
            V n{std::cos(a) / ax, std::sin(a) / ay, (1 - top) / h};
            const double len = std::sqrt(dot(n, n));
            const double d = 1 + n.x * cc.x + n.y * cc.y + n.z * c.z;
            ps.append({n * (1 / len), d / len});
        }
        convex(ps, t);
    }
    void rod(V a, V b, double r, Tex t) {
        const V d = b - a;
        const int n = qMax(1, int(std::sqrt(dot(d, d)) / 0.8));
        for (int i = 0; i <= n; ++i) ell(a + d * (double(i) / n), {r, r, r}, t);
    }
};

struct Hit { int prim = -1; double z = -1e9; V p, n; };

// 沿射線 o + t*d 找最大的 t。鏡頭在 t 大的一側。
Hit trace(const Model& m, V o, V d, double tMin, double tMax) {
    Hit best;
    double bestT = tMin;
    for (int i = 0; i < m.prims.size(); ++i) {
        const Prim& pr = m.prims[i];
        double t = 0;
        V n;
        if (pr.planes.isEmpty()) {
            auto s = [&](V v) { return V{v.x / pr.r.x, v.y / pr.r.y, v.z / pr.r.z}; };
            const V oo = s(o - pr.c), dd = s(d);
            const double a = dot(dd, dd), b = dot(oo, dd), c = dot(oo, oo) - 1, disc = b * b - a * c;
            if (disc < 0) continue;
            t = (-b + std::sqrt(disc)) / a;
            const V u = oo + dd * t;
            n = unit({u.x / pr.r.x, u.y / pr.r.y, u.z / pr.r.z});
        } else {
            double lo = -1e9, hi = 1e9;
            bool out = false;
            for (const Plane& pl : pr.planes) {
                const double nd = dot(pl.n, d), room = pl.d - dot(pl.n, o);
                if (std::abs(nd) < 1e-9) { if (room < 0) out = true; continue; }
                if (nd > 0) { if (room / nd < hi) { hi = room / nd; n = pl.n; } }
                else lo = qMax(lo, room / nd);
            }
            if (out || lo >= hi) continue;
            t = hi;
        }
        if (t > tMax || t <= bestT) continue;
        bestT = t;
        best.prim = i; best.z = t; best.p = o + d * t; best.n = n;
    }
    return best;
}

struct Entry { int id, frame; QImage img; int ox, oy; QString name; int density; };
QVector<Entry> g_out;

void emitImage(int id, int frame, const QImage& img, int ox, int oy, const QString& name, int density = 1) {
    int x0 = img.width(), y0 = img.height(), x1 = -1, y1 = -1;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x)
            if (qAlpha(img.pixel(x, y))) { x0 = qMin(x0, x); x1 = qMax(x1, x); y0 = qMin(y0, y); y1 = qMax(y1, y); }
    if (x1 < 0) return;
    // Crop on logical pixel boundaries so the anchor stays integral at either density.
    x0 -= x0 % density;
    y0 -= y0 % density;
    const int width = (x1 - x0 + density) / density * density;
    const int height = (y1 - y0 + density) / density * density;
    g_out.append({id, frame, img.copy(x0, y0, width, height),
                  ox + x0 / density, oy + y0 / density, name, density});
}

void renderLevel(int id, int frame, const Model& full, const QString& name, bool pit, int level, double lo, double hi);

// 依 TileIds::stackOf 把高物切成數節，每節各自成為一張圖。
void render(int id, int frame, const Model& m, const QString& name, bool pit = false) {
    const QVector<int> lifts = TileIds::stackOf(id);
    for (int i = 0; i < lifts.size(); ++i) {
        const double hi = m.segment ? 24 : i + 1 < lifts.size() ? lifts[i + 1] : 1e6;
        renderLevel(id + i * TileIds::LevelStep, frame, m, name, pit, i, lifts[i], hi);
    }
}

// 把模型在 lo..hi 之間的部分算成圖。平面體在 hi 切平，露出切面；橢球整顆歸給球心所在的那一節。
// ground=true 時允許 z<0（向下的階梯），且只畫出洞口範圍。
void renderLevel(int id, int frame, const Model& full, const QString& name, bool pit, int level, double lo, double hi) {
    Model m = full;
    m.prims.clear();
    for (Prim pr : full.prims) {
        if (pr.planes.isEmpty()) {
            if (pr.c.z < lo && level > 0) continue;
            if (pr.c.z >= hi) continue;
        } else if (hi < 1e5) pr.planes.append({{0, 0, 1}, hi});
        m.prims.append(pr);
    }
    const double floorZ = m.segment ? -40 : -0.001;
    constexpr int density = 2;
    constexpr int OX = -72, OY = -130, width = 176, height = 200;
    constexpr int W = width * density, H = height * density;
    const V view{TileIds::HeightX, TileIds::HeightY, 1};
    QVector<Hit> hits(W * H);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            const double sx = 24 + ((x + 0.5) / density + OX - 24) / m.scale;
            const double sy = 36 + ((y + 0.5) / density + OY - 36) / m.scale;
            const V o{sx, sy, 0};
            if (pit && (o.x < 4 || o.x > 44 || o.y < 4 || o.y > 44)) continue;
            hits[y * W + x] = trace(m, o, view, pit ? -200 : floorZ, pit ? 0 : 400);
        }
    }
    const V light = unit({-0.45, 0.4, 1.0});
    QImage img(W, H, QImage::Format_ARGB32);
    img.fill(0);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            const Hit& h = hits[y * W + x];
            if (h.prim < 0) continue;
            if (m.clip && (h.p.x < 0 || h.p.x >= T || h.p.y < 0 || h.p.y >= T)) continue;
            if (!pit && h.p.z < lo && !m.prims[h.prim].planes.isEmpty()) continue; // 屬於下面那一節
            Col c = m.prims[h.prim].tex(h.p, h.n);
            if (c.a == 0) continue;
            if (!c.glow) {
                const double diffuse = qMax(0.0, dot(h.n, light));
                c = mix(mul(c, 0.58), mul(c, 1.22), diffuse);
                if (h.p.z >= 0 && !pit) c = mul(c, 0.77 + 0.23 * qMin(1.0, h.p.z / 6));
                bool rim = false, crease = false;
                const int nx[4] = {1, -1, 0, 0}, ny[4] = {0, 0, 1, -1};
                for (int i = 0; i < 4; ++i) {
                    const int xx = x + nx[i], yy = y + ny[i];
                    if (xx < 0 || yy < 0 || xx >= W || yy >= H) continue;
                    const Hit& o = hits[yy * W + xx];
                    if (o.prim < 0) rim = true;
                    else if (o.z > h.z + 5) crease = true;

                }
                if (rim && !pit) c = mix(mul(c, 0.62), INK, 0.28);
                else if (crease) c = mul(c, 0.76);
                if (pit) c = mul(c, qBound(0.25, 1.0 + h.p.z / 50, 1.0));
            }
            img.setPixel(x, y, qRgba(c.r, c.g, c.b, c.a));
        }
    }
    const QPoint levelOffset = TileIds::heightOffset(lo).toPoint();
    emitImage(id, frame, img, OX - levelOffset.x(), OY - levelOffset.y(), name, density);

    if (!m.shadow || frame != 0 || pit) return;
    // 延伸到鄰格的部分不投影，由鄰格自己負責
    Model caster = m;
    for (Prim& pr : caster.prims) {
        if (pr.planes.isEmpty()) continue;
        if (m.clip) pr.planes += QVector<Plane>{{{1, 0, 0}, T}, {{-1, 0, 0}, 0}, {{0, 1, 0}, T}, {{0, -1, 0}, 0}};
        if (lo > 0) pr.planes.append({{0, 0, -1}, -lo});
    }
    QImage sh(width, height, QImage::Format_ARGB32);
    sh.fill(0);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            if (trace(caster, {x + OX + 0.5, y + OY + 0.5, 0}, {-TileIds::ShadowX, -TileIds::ShadowY, 1}, -0.001, 400).prim >= 0)
                sh.setPixel(x, y, qRgba(0, 0, 0, 255));
    emitImage(id | TileIds::ShadowFlag, 0, sh, OX - int(TileIds::ShadowX * lo), OY - int(TileIds::ShadowY * lo), name + "_shadow");
}

// ---------------------------------------------------------------- 地面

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

QImage blank() { QImage i(T, T, QImage::Format_ARGB32); i.fill(0); return i; }
void put(QImage& i, int x, int y, Col c) { if (i.rect().contains(x, y)) i.setPixel(x, y, qRgba(c.r, c.g, c.b, c.a)); }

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

// ---------------------------------------------------------------- 牆、屋頂、柵欄

// 以中央柱加四向臂組成，並向鄰格延伸後裁切，接縫才不會出現端面或描邊。
void arms(Model& m, int mask, double lo, double hi, double z0, double z1, Tex t) {
    using namespace TileIds;
    const double A = -40, B = T + 40;
    m.box(lo, lo, z0, hi, hi, z1, t);
    if (mask & N) m.box(lo, A, z0, hi, hi, z1, t);
    if (mask & S) m.box(lo, lo, z0, hi, B, z1, t);
    if (mask & W) m.box(A, lo, z0, hi, hi, z1, t);
    if (mask & E) m.box(lo, lo, z0, B, hi, z1, t);
    if (mask & NE) m.box(lo, A, z0, B, hi, z1, t);
    if (mask & SE) m.box(lo, lo, z0, B, B, z1, t);
    if (mask & SW) m.box(A, lo, z0, hi, B, z1, t);
    if (mask & NW) m.box(A, A, z0, hi, hi, z1, t);
}

void makeWalls() {
    using namespace TileIds;
    for (int mask = 0; mask < 256; ++mask) {
        if (normalizeMask(mask) != mask) continue;
        auto wall = [&](int base, Tex t, double h, const QString& name) {
            Model m; m.clip = true;
            arms(m, mask, 16, 32, 0, h, t);
            render(base + mask, 0, m, name);
        };
        wall(StoneWall, blockTex({156, 150, 140}), WALL_H, "stone_wall");
        wall(DungeonWall, blockTex({96, 92, 112}, 16, 12), WALL_H, "dungeon_wall");
        wall(LowWall, blockTex({172, 166, 154}, 12, 7), 13, "low_wall");
        // 白玉聖殿壁：淡象牙白大理石與淺金紋脈
        const Tex marble = [ash = blockTex({226, 228, 222}, 16, 10)](V p, V n) {
            Col c = ash(p, n);
            const double vein = std::sin(p.x * 0.42 + p.z * 0.35 + std::sin(p.y * 0.25));
            if (vein > 0.92 && n.z < 0.5) return mix(c, {204, 192, 156}, 0.55);
            if (n.z > 0.5) return mix(c, {244, 246, 242}, 0.3);
            return c;
        };
        wall(MarbleWall, marble, WALL_H, "marble_wall");
        // 木骨灰泥牆
        const Tex timber = [oak = woodTex(WOOD_D, true)](V p, V n) {
            if (n.z > 0.5) return mul(WOOD, wrap(fl(p.x + p.y), 8) == 0 ? 0.85 : 1.05);
            const double u = std::abs(n.x) > 0.5 ? p.y : p.x;
            const double brace = std::abs(std::abs(u - 24) + 0.78 * (p.z - 26) - 17);
            const double beam = qMin(std::abs(u - 24), qMin(u, 48 - u));
            if (std::abs(beam - 1.55) < 0.55 && std::abs(p.z - 25) < 1.1) return IRON_D;
            if (p.z > 43 || p.z < 5 || std::abs(p.z - 24) < 2 ||
                beam < 2.35 || (p.z > 26 && p.z < 43 && brace < 1.7)) {
                return oak(p, n);
            }
            const double grain = hash(fl(u * 2), fl(p.z * 2), 8) / 255.0;
            return mul({223, 205, 173}, 0.87 + 0.15 * qMin(1.0, beam / 9) + 0.08 * grain);
        };
        wall(WoodWall, timber, WALL_H, "wood_wall");
        // 東方式白牆朱柱：青磚基座、白灰粉牆、朱紅柱樑與暖光木格花窗
        const Tex eastern = [brick = blockTex({92, 98, 108}, 10, 6)](V p, V n) {
            const Col lacquer{154, 44, 40};
            if (n.z > 0.5) return Col{116, 120, 126};
            if (p.z < 12.5) return brick(p, n);
            const double u = std::abs(n.x) > 0.5 ? p.y : p.x;
            const double edge = qMin(u, 48.0 - u);
            if (p.z > 43.0 || (p.z > 12.0 && p.z < 15.0) || edge < 3.4) return lacquer;
            // 木格花窗
            const double du = std::abs(u - 24.0);
            if (du < 10.5 && p.z > 20.5 && p.z < 37.5) {
                const bool frame = du > 8.6 || p.z < 22.3 || p.z > 35.7;
                const bool mullion = std::abs(u - 24.0) < 0.9 || std::abs(p.z - 29.0) < 0.9 ||
                                     std::abs(std::abs(u - 24.0) - 4.6) < 0.7;
                if (frame || mullion) return Col{96, 54, 34};
                return Col{238, 214, 152};
            }
            const double grain = hash(fl(u * 1.5), fl(p.z * 1.5), 49) / 255.0;
            return mul({236, 232, 222}, 0.93 + 0.08 * grain);
        };
        wall(EasternWall, eastern, WALL_H, "eastern_wall");
    }
    for (int mask = 0; mask < 16; ++mask) {
        Model c; c.clip = true;
        arms(c, mask, 13, 35, 0, 17, woodTex(WOOD_D, true));
        arms(c, mask, 10, 38, 17, 20, woodTex(WOOD_L));
        render(Counter + mask, 0, c, "counter");

        Model f; f.clip = true;
        const int fm = mask ? mask : (E | W);
        for (double z : {8.0, 17.0}) arms(f, fm, 22.5, 25.5, z, z + 4, woodTex(WOOD));
        f.box(20, 20, 0, 28, 28, 25, woodTex(WOOD_L, true));
        render(Fence + mask, 0, f, "fence");

        // 竹籬笆：青黃竹竿與深色竹節
        Model bf; bf.clip = true;
        const Tex bamboo = [](V p, V n) {
            const double axis = (n.z > 0.5) ? p.x : p.z;
            if (wrap(fl(axis), 7) == 0) return Col{96, 102, 54};
            const double grain = hash(fl(p.x * 2), fl(p.y * 2), 91) / 255.0;
            return mul({156, 172, 92}, 0.88 + 0.2 * grain);
        };
        for (double z : {7.0, 16.0}) arms(bf, fm, 22.5, 25.5, z, z + 3.2, bamboo);
        for (double x : {10.0, 24.0, 38.0}) {
            bf.prism({x, 24, 0}, 2.3, 2.3, 26, 0.96, bamboo, 8);
        }
        render(BambooFence + mask, 0, bf, "bamboo_fence");

        if (mask & N) continue;
        for (int style = 0; style < 3; ++style) {
            Model r; r.clip = false;
            const Col rc = style == 1 ? Col{66, 94, 152}
                         : style == 2 ? Col{68, 76, 88}
                                      : Col{172, 66, 48};
            const Tex shingle = [rc, style](V p, V n) {
                if (std::abs(n.x) > 0.5) return mul(WOOD, wrap(fl(p.y), 6) == 0 ? 0.7 : 1.0);
                const int row = fl(p.z / 4);
                const double u = p.x + (row & 1 ? 4 : 0);
                const int col = fl(u / 8);
                const double x = u - col * 8, y = p.z - row * 4;
                const double lip = 0.65 + 0.45 * std::pow((x - 4) / 4, 2);
                if (x < 0.3 || y < lip * 0.55) return mul(rc, 0.58);
                const double variation = hash(wrap(col, 6), row, style == 2 ? 41 : 14) / 255.0;
                const double flecks = hash(fl(p.x * 2), fl(p.z * 2), 68) / 255.0;
                return mul(rc, 0.79 + 0.31 * variation + 0.08 * flecks + (y < lip + 0.45 ? 0.17 : 0.0));
            };
            const Tex plaster = [style](V p, V n) {
                if (style == 2) {
                    if (p.z < 12.5) return mul({92, 98, 108}, (wrap(fl(p.x), 10) == 0 || wrap(fl(p.z), 6) == 0) ? 0.65 : 1.0);
                    if (p.z > 43.0 || (p.z > 12.0 && p.z < 15.0) || p.x < 10.5 || p.x > 37.5 || std::abs(p.x - 24) < 2.2) {
                        return Col{154, 44, 40};
                    }
                    const double du = std::abs(p.x - 24);
                    if (n.y > 0.5 && du < 10 && p.z > 20 && p.z < 37) {
                        if (du > 8.2 || p.z < 22 || p.z > 35 || std::abs(p.z - 28.5) < 0.9 || std::abs(du - 4.5) < 0.7) {
                            return Col{96, 54, 34};
                        }
                        return Col{238, 214, 152};
                    }
                    return Col{236, 232, 222};
                }
                return (p.z < 5 || std::abs(p.z - 24) < 2 || std::abs(p.x - 24) < 2.5) ? mul(WOOD_D, 0.95) : Col{206, 188, 152};
            };
            const double x0 = (mask & W) ? 0 : 8, x1 = (mask & E) ? T : 40;
            r.box(x0, 16, 0, x1, 32, WALL_H, plaster);
            if (mask & S) r.box(16, 16, 0, 32, 48, WALL_H, plaster);
            const double rx0 = (mask & W) ? 0 : 2, rx1 = (mask & E) ? T : 47;
            const V ns = unit({0, 1, 1}), nn = unit({0, -1, 1});
            const double ridge = 72;
            r.convex({{{1, 0, 0}, rx1}, {{-1, 0, 0}, -rx0}, {{0, 0, -1}, -WALL_H},
                      {ns, dot(ns, {0, 24, ridge})}, {nn, dot(nn, {0, 24, ridge})}}, shingle);
            const Col capCol = style == 2 ? Col{176, 178, 186} : mul(rc, 0.86);
            r.box(rx0, 22.8, ridge - 1.5, rx1, 25.2, ridge + 0.8, speckle(capCol, 19));
            if (style == 2) {
                // 朱紅屋簷楣板與微翹正脊脊飾
                r.box(rx0, 0.5, WALL_H - 2.0, rx1, 47.5, WALL_H + 0.6, flat({154, 44, 40}));
                if (!(mask & W)) r.box(rx0 - 1.0, 22.0, ridge - 0.5, rx0 + 3.0, 26.0, ridge + 5.0, flat({182, 184, 192}));
                if (!(mask & E)) r.box(rx1 - 3.0, 22.0, ridge - 0.5, rx1 + 1.0, 26.0, ridge + 5.0, flat({182, 184, 192}));
            }
            const int rBase = style == 1 ? RoofBlue : style == 2 ? RoofDark : RoofRed;
            const QString rName = style == 1 ? "roof_blue" : style == 2 ? "roof_dark" : "roof_red";
            render(rBase + mask, 0, r, rName);
        }
    }
}

// ---------------------------------------------------------------- 物件

void flame(Model& m, V p, double s, int f) {
    const double sway = std::sin(f * PI / 2) * s * 0.25, h = 1 + 0.15 * std::cos(f * PI / 2);
    m.ell(p + V{0, 0, 2.2 * s * h}, {1.5 * s, 1.5 * s, 2.6 * s * h}, flat(glow(240, 118, 34)));
    m.ell(p + V{sway, 0.5 * s, 2.6 * s * h}, {1.0 * s, 1.3 * s, 1.9 * s * h}, flat(glow(254, 196, 70)));
    m.ell(p + V{0, 1.0 * s, 1.4 * s}, {0.6 * s, 1.0 * s, 1.0 * s}, flat(glow(255, 242, 180)));
}

void transposeModel(Model& m) { m.xf = [](V p) { return V{p.y, p.x, p.z}; }; }

void makeScenery() {
    auto id = [](TileType t) { return int(t); };
    // 樹
    {
        Model m;
        m.prism({24, 28, 0}, 6, 5, 36, 0.6, speckle({112, 78, 48}, 2, 0.25), 8);
        for (int i = 0; i < 4; ++i) m.ell({24 + 6 * std::cos(i * 1.6 + 0.6), 28 + 5 * std::sin(i * 1.6 + 0.6), 1}, {4, 3, 3}, flat({104, 72, 44}));
        const Tex leaf = [](V p, V) {
            const int h = hash(fl(p.x / 2.5), fl((p.y - p.z) / 2.5), 33);
            return mul(LEAF, h > 200 ? 1.28 : h < 60 ? 0.78 : 1.0);
        };
        const double b[][4] = {{24, 28, 46, 17}, {12, 28, 42, 11}, {37, 27, 42, 11}, {24, 38, 40, 11}, {17, 22, 54, 11}, {32, 23, 55, 11}, {25, 32, 58, 10}, {13, 36, 47, 8}, {36, 36, 48, 8}};
        for (auto& v : b) m.ell({v[0], v[1], v[2]}, {v[3], v[3] * 0.8, v[3] * 0.72}, leaf);
        render(id(TileType::Tree), 0, m, "tree");
    }
    {
        Model m;
        m.prism({24, 28, 0}, 4, 4, 16, 0.9, speckle({96, 66, 44}, 2, 0.25), 8);
        for (int i = 0; i < 5; ++i) {
            const double r = 20 - i * 3.4;
            m.prism({24, 28, 10.0 + i * 11}, r, r * 0.8, 20 - i, 0.12, [i](V p, V) {
                const int h = hash(fl(p.x / 2), fl(p.z / 3), 40 + i);
                return mul({44, 100, 66}, h > 205 ? 1.3 : h < 60 ? 0.75 : 1.0);
            }, 11);
        }
        render(id(TileType::PineTree), 0, m, "pine");
    }
    {
        // 百年老榕樹：粗大盤根、垂落鬚根與寬闊深綠樹冠
        Model m;
        const Tex bark = speckle({96, 72, 50}, 7, 0.28);
        m.prism({24, 28, 0}, 8.5, 7, 34, 0.72, bark, 10);
        for (int i = 0; i < 6; ++i) {
            const double a = i * 1.047 + 0.3;
            m.rod({24 + 5 * std::cos(a), 28 + 4 * std::sin(a), 10},
                  {24 + 13 * std::cos(a), 28 + 10 * std::sin(a), 1}, 2.4, flat({92, 68, 46}));
        }
        for (int i = 0; i < 8; ++i) {
            const double a = i * 0.785 + 0.2;
            const double rx = 14 + (i % 2) * 3;
            m.rod({24 + rx * std::cos(a), 28 + rx * 0.7 * std::sin(a), 36},
                  {24 + (rx + 1) * std::cos(a), 28 + (rx + 1) * 0.7 * std::sin(a), 9.0 + (i % 3) * 4},
                  0.85, flat({108, 82, 56}));
        }
        const Tex bLeaf = [](V p, V) {
            const int h = hash(fl(p.x / 2.4), fl((p.y - p.z) / 2.4), 77);
            return mul({54, 128, 62}, h > 205 ? 1.28 : h < 60 ? 0.76 : 1.0);
        };
        const double b[][4] = {
            {24, 28, 46, 19}, {8, 28, 42, 12}, {40, 28, 42, 12},
            {15, 21, 52, 12}, {33, 22, 52, 12}, {24, 37, 41, 13},
            {24, 29, 58, 12}, {12, 36, 46, 9}, {36, 36, 46, 9}
        };
        for (auto& v : b) m.ell({v[0], v[1], v[2]}, {v[3], v[3] * 0.82, v[3] * 0.68}, bLeaf);
        render(id(TileType::BanyanTree), 0, m, "banyan_tree");
    }
    {
        // 海濱棕櫚樹：微彎環紋樹幹與放射狀椰葉
        Model m;
        const Tex trunk = [](V p, V) {
            return mul({148, 112, 74}, wrap(fl(p.z), 5) == 0 ? 0.72 : 1.0);
        };
        for (int i = 0; i < 8; ++i) {
            const double t = i / 7.0;
            m.ell({24 + 4 * std::sin(t * 1.4), 28 - 2 * t, 3 + i * 6.4}, {4.2 - t * 1.2, 3.8 - t, 4.0}, trunk);
        }
        const V top{28, 26, 51};
        for (int i = 0; i < 3; ++i) {
            const double a = i * 2.094 + 0.4;
            m.ell(top + V{3.2 * std::cos(a), 3.0 * std::sin(a), -2.5}, {2.6, 2.4, 2.6}, flat({108, 72, 38}));
        }
        for (int i = 0; i < 7; ++i) {
            const double a = i * (2 * PI / 7) + 0.25;
            for (int j = 1; j <= 6; ++j) {
                const double s = j / 6.0;
                const V p = top + V{20 * s * std::cos(a), 17 * s * std::sin(a), 9 * s - 16 * s * s};
                m.ell(p, {4.4 - s * 1.6, 3.8 - s * 1.3, 1.9}, flat(mul({66, 152, 66}, j % 2 ? 1.15 : 0.9)));
            }
        }
        render(id(TileType::CoastalPalm), 0, m, "coastal_palm");
    }
    {
        // 月輝銀柳：銀白樹幹與垂落發光的青銀柳絲
        Model m;
        m.prism({24, 28, 0}, 5.5, 5, 36, 0.7, speckle({184, 188, 198}, 8, 0.16), 9);
        const Tex willow = [](V p, V) {
            if (p.z < 24 && hash(fl(p.x), fl(p.z), 31) > 220) return glow(192, 242, 255);
            return mul({132, 194, 206}, 0.85 + 0.25 * (hash(fl(p.x / 2), fl(p.z / 2), 37) / 255.0));
        };
        const double b[][4] = {{24, 28, 48, 16}, {12, 29, 44, 10}, {36, 29, 44, 10}, {24, 20, 54, 11}, {24, 36, 46, 10}};
        for (auto& v : b) m.ell({v[0], v[1], v[2]}, {v[3], v[3] * 0.82, v[3] * 0.68}, willow);
        for (int i = 0; i < 10; ++i) {
            const double a = i * (2 * PI / 10);
            const double rx = 14 + (i % 2) * 3;
            m.rod({24 + rx * std::cos(a), 28 + rx * 0.78 * std::sin(a), 42},
                  {24 + (rx + 1.5) * std::cos(a), 28 + (rx + 1.5) * 0.78 * std::sin(a), 14 + (i % 3) * 4.0},
                  1.15, willow);
        }
        render(id(TileType::MoonWillow), 0, m, "moon_willow");
    }
    {
        // 儀仗柏樹：修剪整齊的鐵冠城高聳尖柏
        Model m;
        m.box(14, 19, 0, 34, 37, 6, blockTex(STONE, 10, 6));
        m.prism({24, 28, 6}, 3.6, 3.6, 10, 0.9, flat(WOOD_D), 8);
        const Tex cypr = [](V p, V) {
            const int h = hash(fl(p.x / 2), fl(p.z / 2), 63);
            return mul({38, 86, 54}, h > 200 ? 1.28 : h < 60 ? 0.78 : 1.0);
        };
        m.prism({24, 28, 12}, 11.5, 10.5, 24, 0.82, cypr, 12);
        m.prism({24, 28, 34}, 9.6, 8.6, 26, 0.14, cypr, 12);
        render(id(TileType::CypressTree), 0, m, "cypress_tree");
    }
    {
        // 翠竹叢：五桿高聳竹節翠竹與頂端竹葉
        Model m;
        const Tex stalk = [](V p, V) {
            if (wrap(fl(p.z), 8) == 0) return Col{66, 108, 52};
            return mul({112, 174, 86}, 0.9 + 0.16 * (hash(fl(p.x), fl(p.y), 73) / 255.0));
        };
        const double pts[][3] = {{16, 24, 54}, {24, 20, 60}, {32, 25, 52}, {20, 34, 48}, {30, 33, 56}};
        for (auto& pt : pts) {
            m.prism({pt[0], pt[1], 0}, 2.4, 2.2, pt[2], 0.75, stalk, 8);
            m.ell({pt[0], pt[1], pt[2] - 2}, {7.5, 6.2, 4.4}, flat({78, 152, 68}));
            m.ell({pt[0] + 3, pt[1] + 2, pt[2] - 9}, {5.4, 4.2, 3.0}, flat({92, 166, 76}));
        }
        render(id(TileType::BambooClump), 0, m, "bamboo_clump");
    }
    {
        Model m;
        const double b[][4] = {{24, 28, 9, 13}, {13, 30, 7, 9}, {35, 30, 7, 9}, {24, 36, 6, 9}, {20, 26, 15, 8}, {29, 27, 14, 7}};
        for (auto& v : b) m.ell({v[0], v[1], v[2]}, {v[3], v[3] * 0.8, v[3] * 0.8}, [](V p, V) {
            const int h = hash(fl(p.x / 2), fl((p.y - p.z) / 2), 51);
            return h > 246 ? Col{206, 60, 70} : mul({84, 142, 62}, h > 190 ? 1.25 : h < 60 ? 0.78 : 1.0);
        });
        render(id(TileType::Bush), 0, m, "bush");
    }
    {
        Model m;
        auto peak = [&](double x, double y, double r, double h, int seed) {
            m.prism({x, y, 0}, r, r * 0.75, h, 0.05, [=](V p, V) {
                if (p.z > h * 0.72 + 3 * std::sin(p.x)) return Col{236, 240, 246};
                return mul({134, 122, 112}, 0.84 + 0.3 * hash(fl(p.x / 5), fl(p.z / 5), seed) / 255.0);
            }, 7);
        };
        peak(26, 22, 25, 70, 1); peak(10, 32, 17, 42, 2); peak(38, 34, 15, 34, 3);
        render(id(TileType::Mountain), 0, m, "mountain");
    }
    // 門與閘門：side=0 為東西向牆上的門，side=1 為南北向
    for (int side = 0; side < 2; ++side) {
        const int off = side * TileIds::SideVariant;
        auto frameModel = [&](Col post, int gate) {
            Model m;
            if (side) transposeModel(m);
            m.box(0, 15, 0, 7, 33, WALL_H, woodTex(post, true));
            if (side) { // 靠鏡頭的門柱獨立成一張，畫在門口人物之後
                Model fr;
                transposeModel(fr);
                fr.box(41, 15, 0, 48, 33, WALL_H, woodTex(post, true));
                render(TileIds::GateFront + gate, 0, fr, "gate_front");
            } else m.box(41, 15, 0, 48, 33, WALL_H, woodTex(post, true));
            return m;
        };
        const Tex slab = [](V p, V n) {
            const double u = std::abs(n.x) > 0.5 ? p.y : p.x;
            if (n.z < 0.5 && ((p.z > 6 && p.z < 9) || (p.z > 35 && p.z < 38))) return IRON_D;
            return mul({150, 92, 48}, wrap(fl(u), 7) == 0 ? 0.65 : 1.0);
        };
        Model c = frameModel(WOOD_D, 0);
        c.box(7, 22, 0, 41, 26, 44, slab);
        c.box(7, 15, 44, 41, 33, WALL_H, woodTex(WOOD_D));
        c.ell({35, 27, 19}, {2, 2, 2}, flat(GOLD));
        render(id(TileType::DoorClosed) + off, 0, c, "door_closed");
        Model o = frameModel(WOOD_D, 1);
        o.box(7, 24, 0, 11, 54, 44, slab);
        render(id(TileType::DoorOpen) + off, 0, o, "door_open");
        Model g = frameModel(STONE_D, 2);
        for (double x = 11; x < 41; x += 6) g.box(x, 23, 0, x + 2, 25, 46, flat(IRON));
        for (double z : {8.0, 20.0, 32.0, 43.0}) g.box(7, 22, z, 41, 26, z + 2.5, flat(IRON_D));
        render(id(TileType::PortcullisClosed) + off, 0, g, "portcullis_closed");
        Model h = frameModel(STONE_D, 3);
        h.box(7, 22, 43, 41, 26, WALL_H, flat(IRON_D));
        render(id(TileType::PortcullisOpen) + off, 0, h, "portcullis_open");
        for (int f = 0; f < 4; ++f) { // 牆上火把：南面或東面
            Model t; t.shadow = false;
            if (side) transposeModel(t);
            t.box(22, 32, 21, 26, 35, 25, flat(IRON_D));
            t.rod({24, 35, 22}, {24, 38, 31}, 1.7, flat(WOOD));
            t.xf = [](V p) { return p; };
            flame(t, side ? V{38, 24, 32} : V{24, 38, 32}, 2.4, f);
            render(id(TileType::TorchWall) + off, f, t, "wall_torch");
        }
    }
    {
        Model m;
        for (double x : {6.0, 38.0}) for (double y : {11.0, 35.0}) m.box(x, y, 0, x + 4, y + 4, 17, flat(WOOD_D));
        m.box(3, 8, 16, 45, 42, 20, woodTex(WOOD_L));
        render(id(TileType::Table), 0, m, "table");
    }
    for (int open = 0; open < 2; ++open) {
        Model m;
        const Tex body = [](V p, V n) {
            const double u = std::abs(n.x) > 0.5 ? 99 : p.x;
            if (std::abs(u - 14) < 1.5 || std::abs(u - 36) < 1.5) return GOLD;
            return mul({142, 84, 44}, wrap(fl(n.z > .5 ? p.y : p.z), 5) == 0 ? 0.7 : 1.0);
        };
        m.box(9, 18, 0, 41, 38, 13, body);
        if (open) {
            m.box(12, 21, 12, 38, 35, 13.4, flat({40, 24, 18}));
            for (int i = 0; i < 6; ++i) m.ell({15.0 + i * 4, 26.0 + (i % 2) * 5, 13}, {2.5, 2, 1.6}, flat(GOLD));
            m.box(9, 14, 13, 41, 18, 28, body);
        } else {
            m.convex({{{1, 0, 0}, 41}, {{-1, 0, 0}, -9}, {{0, 1, 0}, 38}, {{0, -1, 0}, -18}, {{0, 0, 1}, 21}, {{0, 0, -1}, -13},
                      {unit({0, 1, 1}), dot(unit({0, 1, 1}), {0, 38, 16})}}, body);
            m.box(22, 37, 9, 28, 40, 15, flat(GOLD));
        }
        render(id(open ? TileType::ChestOpen : TileType::ChestClosed), 0, m, open ? "chest_open" : "chest_closed");
    }
    for (int f = 0; f < 4; ++f) {
        Model m;
        for (int i = 0; i < 9; ++i) m.ell({24 + 14 * std::cos(i * 0.7), 27 + 11 * std::sin(i * 0.7), 2}, {4, 3.4, 3.4}, flat(mul(STONE, 0.8 + 0.05 * (i % 4))));
        m.rod({14, 30, 3}, {34, 24, 5}, 2.2, flat(WOOD_D));
        m.rod({15, 23, 3}, {33, 32, 5}, 2.2, flat(WOOD));
        flame(m, {24, 27, 5}, 4.4, f); flame(m, {18, 28, 4}, 2.6, f + 1); flame(m, {30, 28, 4}, 2.6, f + 2);
        render(id(TileType::Campfire), f, m, "campfire");
    }
    {
        Model m;
        m.box(7, 2, 0, 41, 6, 24, woodTex(WOOD, true));
        m.box(7, 6, 3, 41, 46, 9, woodTex(WOOD_D));
        m.box(9, 6, 9, 39, 44, 13, flat({226, 218, 200}));
        m.box(8, 20, 8, 40, 45, 14.5, [](V p, V) { return p.y < 24 ? Col{228, 214, 186} : mul({160, 56, 56}, wrap(fl(p.x), 8) < 2 ? 0.82 : 1.0); });
        m.ell({24, 12, 14}, {11, 4.5, 3}, flat({246, 242, 230}));
        m.box(7, 45, 0, 41, 48, 14, woodTex(WOOD, true));
        render(id(TileType::Bed), 0, m, "bed");
    }
    {
        // Overlay the existing bed: her head rests on the pillow and the quilt follows her body.
        Model m;
        m.shadow = false;
        m.ell({24, 14, 18}, {7.2, 6, 4.1}, flat({112, 70, 48}));
        m.ell({24, 16, 19}, {5.2, 4.7, 3.4}, [](V p, V) {
            if (std::abs(std::abs(p.x - 24) - 2.2) < 1.15 && p.y > 16 && p.y < 17.3) return Col{92, 57, 48};
            return Col{232, 188, 157};
        });
        const Tex quilt = [](V p, V) {
            const double seam = qMin(std::abs(p.x - 24), std::abs(p.y - 32));
            return mul({180, 61, 64}, seam < 0.65 ? 0.76 : 1.0);
        };
        m.box(8.5, 21, 13.7, 39.5, 43.5, 17.2, quilt);
        m.ell({24, 28, 17}, {13.7, 9, 4.8}, quilt);
        m.ell({24, 37, 17}, {13.7, 6.1, 3.4}, quilt);
        m.rod({13, 21, 18}, {35, 21, 18}, 1.7, flat({244, 211, 166}));
        render(TileIds::MartaInBed, 0, m, "marta_in_bed");
    }
    {
        Model m;
        m.box(22, 24, 0, 27, 29, 34, woodTex(WOOD_D, true));
        m.box(7, 29, 17, 42, 32, 33, [](V p, V n) {
            if (n.y > .5 && p.x > 11 && p.x < 38 && wrap(fl(p.z), 5) == 0 && p.z > 19 && p.z < 31) return WOOD_D;
            return WOOD_L;
        });
        render(id(TileType::Signpost), 0, m, "signpost");
    }
    for (int f = 0; f < 4; ++f) {
        Model m; m.shadow = false;
        const double b = std::sin(f * PI / 2);
        m.prism({24, 26, 0}, 15, 25, 10 + b, 1.18, woodTex(WOOD), 14);
        m.prism({24, 26, 9.5 + b}, 14, 24, 1.2, 1.0, flat({78, 50, 30}), 14);
        m.box(12, 30, 10, 36, 34, 12.5 + b, flat(WOOD_L));
        m.rod({24, 22, 10}, {24, 22, 58}, 1.5, flat(WOOD_D));
        m.convex({{{0, 1, 0}, 25}, {{0, -1, 0}, -23}, {{0, 0, 1}, 54}, {{0, 0, -1}, -20}, {{1, 0, 0}, 40.0 + b}, {{-1, 0, 0}, -8}},
                 [](V p, V) { return mul(PAPER, wrap(fl(p.x), 9) == 0 ? 0.86 : 1.0); });
        render(id(TileType::Boat), f, m, "boat");
    }
    for (int on = 0; on < 2; ++on) {
        Model m;
        m.box(10, 20, 0, 38, 36, 8, blockTex(STONE, 14, 8));
        m.box(14, 26, 8, 34, 30, 8.6, flat(INK));
        const double dx = on ? 9 : -9;
        m.rod({24, 28, 8}, {24 + dx, 28, 27}, 1.5, flat(IRON));
        m.ell({24 + dx, 28, 28}, {3.6, 3.6, 3.6}, flat(on ? Col{80, 190, 96} : Col{204, 56, 52}));
        render(id(on ? TileType::LeverOn : TileType::LeverOff), 0, m, on ? "lever_on" : "lever_off");
    }
    for (int lit = 0; lit < 2; ++lit) for (int f = 0; f < (lit ? 4 : 1); ++f) {
        const double pulse = 0.88 + 0.12 * std::sin(f * PI / 2);
        Model m;
        m.box(9, 16, 0, 39, 42, 6, blockTex(STONE, 15, 6));
        m.prism({24, 29, 6}, 9, 8, 22, 0.75, speckle({176, 176, 186}, 5), 8);
        const Tex moon = [=](V p, V) {
            const bool cres = std::hypot(p.x - 27.5, (p.z - 40) + 0) > 8.5;
            if (!lit) return cres ? Col{150, 156, 172} : Col{98, 102, 118};
            Col c = mul(cres ? Col{214, 246, 255} : Col{92, 190, 232}, pulse); c.glow = true; return c;
        };
        m.ell({24, 29, 37}, {10, 9, 9}, moon);
        render(id(lit ? TileType::MoonStatueOn : TileType::MoonStatueOff), f, m, lit ? "moon_on" : "moon_off");

        Model p;
        p.box(9, 15, 0, 39, 43, 6, blockTex(STONE, 15, 6));
        p.box(12, 18, 6, 36, 40, 8, flat(STONE));
        render(id(lit ? TileType::SevenStarPillarOn : TileType::SevenStarPillarOff), f, p, lit ? "star_pillar_on" : "star_pillar_off");
        const Tex rune = [=](V v, V n) {
            const int i = fl(v.z / 8);
            if (n.y > 0.8 && std::abs(v.x - 24 - (wrap(i, 2) ? 2 : -2)) + std::abs(v.z - 4 - i * 8) < 2.6) {
                if (!lit) return Col{70, 70, 84};
                Col c = mul({255, 226, 110}, pulse); c.glow = true; return c;
            }
            return mul({146, 144, 160}, 0.94 + 0.12 * hash(fl(v.x / 4), wrap(fl(v.z / 6), 4), 6) / 255.0);
        };
        Model shaft; shaft.segment = true; // 三顆星；疊兩節加柱頂共七顆
        shaft.prism({24, 29, -48}, 10, 9, 120, 1, rune, 8);
        render(TileIds::PillarShaft + lit, f, shaft, "pillar_shaft");
        Model cap;
        cap.box(11, 17, 0, 37, 41, 8, [=](V v, V n) {
            if (n.y > 0.8 && std::abs(v.x - 24) + std::abs(v.z - 4) < 2.6) {
                if (!lit) return Col{70, 70, 84};
                Col c = mul({255, 226, 110}, pulse); c.glow = true; return c;
            }
            return STONE;
        });
        render(TileIds::PillarCapital + lit, f, cap, "pillar_capital");
    }
    for (int f = 0; f < 4; ++f) {
        Model m; m.shadow = false;
        for (int i = 0; i < 9; ++i) {
            const double a = i * 2.4 + f * PI / 2;
            m.ell({6.0 + (i * 17) % 40 + 3 * std::sin(a), 12.0 + (i * 11) % 28, 6.0 + (i * 7) % 28}, {13, 8, 6},
                  flat(glow(176 + 6 * (i % 4), 204 + 4 * (i % 4), 232, 120 + 10 * (i % 4))));
        }
        render(id(TileType::MistBarrier), f, m, "mist");
        Model p; p.shadow = false;
        p.box(4, 22, 0, 44, 32, 4, blockTex(STONE_D, 10, 4));
        for (int i = 0; i <= 28; ++i) {
            const double a = PI * (-0.18 + 1.36 * i / 28);
            p.ell({24 + 17 * std::cos(a), 27, 23 + 18 * std::sin(a)}, {3.6, 4, 3.6}, flat((i % 4) ? STONE : GOLD));
        }
        p.ell({24, 26, 22}, {15, 1, 18}, [f](V v, V) {
            const double r = std::hypot(v.x - 24, v.z - 22), a = std::atan2(v.z - 22, v.x - 24);
            const bool band = std::sin(a * 3 + r * 0.55 - f * PI / 2) > 0.2;
            return band ? glow(150, 226, 250, 235) : glow(72, 104, 196, 215);
        });
        render(id(TileType::Portal), f, p, "portal");
    }
    {
        Model d;
        for (int i = 0; i < 6; ++i) d.box(4, 4 + i * 7, -80, 44, 11 + i * 7, -3.0 - i * 6, flat(STONE));
        d.box(-20, -40, -80, 4, 60, 0, blockTex(STONE_D, 10, 7));
        d.box(-20, -40, -80, 60, 4, 0, blockTex(STONE_D, 10, 7));
        render(id(TileType::StairsDown), 0, d, "stairs_down", true);
        Model u;
        for (int i = 0; i < 6; ++i) u.box(6, 4, i * 5, 42, 46 - i * 7, i * 5 + 5, flat(mul(STONE, 1.05)));
        render(id(TileType::StairsUp), 0, u, "stairs_up");
    }
}

void makeObjects() {
    const QStringList& names = TileIds::objectNames();
    for (const QString& n : names) for (int f = 0; f < ((n == "candelabra" || n == "brazier" || n == "paper_lantern" || n == "incense_burner" ||
                                                           n == "salt_lamp" || n == "moon_lotus" || n == "forge_hearth" || n == "astral_orrery" ||
                                                           n == "abyssal_obelisk" || n == "inn_banner") ? 4 : 1); ++f) {
        Model m;
        if (n == "barrel") {
            const Tex t = [](V p, V nn) {
                const double dx = p.x - 24, dy = p.y - 28;
                const double a = (std::atan2(dy / 9.5, dx / 11) + PI) / (2 * PI) * 16;
                const int stave = fl(a);
                if (nn.z > 0.5) {
                    if (std::hypot(dx / 11, dy / 9.5) > 0.86) return WOOD_D;
                    return mul(WOOD_L, wrap(fl(p.x * 2), 11) == 0 ? 0.65 : 1.0);
                }
                if ((p.z > 5 && p.z < 8) || (p.z > 18 && p.z < 21)) {
                    if (stave % 4 == 0 && std::abs(a - stave - 0.5) < 0.17 &&
                        std::abs(std::fmod(p.z - 5, 13) - 1.5) < 0.5) return IRON;
                    return std::fmod(p.z - 5, 13) > 2.4 ? IRON : IRON_D;
                }
                const double join = a - stave;
                return mul(WOOD, join < 0.12 ? 0.67 : 0.85 + 0.25 * hash(stave, 0, 3) / 255.0);
            };
            m.prism({24, 28, 0}, 11, 9.5, 13, 1.15, t, 16);
            m.prism({24, 28, 13}, 12.6, 10.9, 13, 0.87, t, 16);
        } else if (n == "crate") {
            m.box(8, 14, 0, 38, 42, 25, [](V p, V nn) {
                const double u = nn.z > .5 ? p.x : std::abs(nn.x) > .5 ? p.y - 6 : p.x, v = nn.z > .5 ? p.y - 14 : p.z;
                const double hi = nn.z > .5 ? 28 : 25;
                if (u < 12 || u > 34 || v < 4 || v > hi - 4) return WOOD_L;
                if (nn.z < .5 && std::abs((u - 12) * 17 / 22 + 4 - v) < 2) return WOOD_L;
                return mul(WOOD, wrap(fl(v), 6) == 0 ? 0.65 : 0.9);
            });
        } else if (n == "sack") {
            m.ell({23, 29, 8}, {11, 9, 10}, speckle({198, 172, 124}, 4));
            m.prism({23, 28, 16}, 4, 3.5, 7, 1.5, flat({212, 188, 140}), 8);
            m.prism({23, 28, 17}, 4.6, 4.1, 2, 1, flat(WOOD_D), 8);
        } else if (n == "anvil") {
            m.prism({24, 29, 0}, 11, 9, 9, 0.95, woodTex(WOOD, true), 12);
            m.box(18, 25, 9, 30, 33, 14, flat(IRON_D));
            m.box(11, 22, 14, 34, 36, 20, flat(IRON));
            m.ell({35, 29, 17.5}, {8, 4, 2.6}, flat(IRON));
        } else if (n == "table_feast") {
            m.shadow = false;
            m.prism({17, 23, 0}, 9, 7, 1.5, 1.1, flat({226, 226, 220}), 14);
            m.ell({17, 23, 3}, {6, 4.4, 4}, speckle({200, 138, 72}, 3));
            m.prism({33, 21, 0}, 4, 3.6, 8, 1, woodTex(WOOD, true), 10);
            m.prism({33, 21, 8}, 3.8, 3.4, 2, 0.8, flat({246, 240, 220}), 10);
            m.ell({30, 33, 2}, {3, 3, 3}, flat({196, 52, 48}));
        } else if (n == "table_scrolls") {
            m.shadow = false;
            m.box(9, 17, 0, 27, 33, 1.5, [](V p, V) { return wrap(fl(p.y), 4) == 0 && p.x > 12 && p.x < 24 ? Col{120, 96, 72} : PAPER; });
            m.rod({30, 18, 2}, {38, 28, 2}, 2.2, flat(PAPER));
            m.prism({32, 34, 0}, 3, 3, 4, 0.8, flat({44, 48, 78}), 8);
            m.rod({32, 34, 4}, {36, 34, 14}, 0.9, flat({244, 244, 240}));
        } else if (n == "bookshelf") {
            const Tex oak = woodTex(WOOD, true), trim = woodTex(WOOD_L);
            m.box(5, 20, 0, 43, 23, 41, oak);
            for (double x : {4.0, 41.0}) m.box(x, 20, 0, x + 3, 33, 42, oak);
            m.box(3, 19, 40, 45, 34, 43, trim);
            const Col bindings[] = {{137, 47, 43}, {58, 82, 128}, {57, 109, 82}, {167, 118, 52}, {105, 58, 104}};
            for (int shelf = 0; shelf < 3; ++shelf) {
                const double z = 1 + shelf * 13;
                m.box(6, 21, z, 42, 33, z + 2, trim);
                for (int book = 0; book < 8; ++book) {
                    const double x = 8 + book * 4, h = 6 + hash(book, shelf, 82) % 5;
                    const double front = 28.5 + hash(book, shelf, 9) % 4;
                    const Col leather = bindings[hash(book, shelf, 5) % 5];
                    m.box(x, 23, z + 2, x + 3.65, front, z + 2 + h, [=](V p, V normal) {
                        if (normal.z > 0.5 && p.y < front - 0.55) return PAPER;
                        const double spine = p.z - z - 2;
                        if (normal.y > 0.5 && (std::abs(spine - 1.2) < 0.3 || std::abs(spine - h + 1.1) < 0.3)) return GOLD;
                        return leather;
                    });
                }
            }
        } else if (n == "banner_red" || n == "banner_blue") {
            const Col c = n == "banner_red" ? Col{180, 44, 48} : Col{52, 92, 172};
            m.prism({24, 28, 0}, 7, 6, 4, 0.8, flat(STONE_D), 8);
            m.rod({24, 28, 4}, {24, 28, 58}, 1.6, flat(WOOD));
            m.ell({24, 28, 60}, {2.8, 2.8, 2.8}, flat(GOLD));
            m.rod({10, 29, 53}, {38, 29, 53}, 1.4, flat(WOOD_D));
            m.box(12, 29, 20, 36, 31, 53, [c](V p, V) {
                if (p.z < 20 + std::abs(p.x - 24) * 0.6) return CLEAR;
                const double d = std::hypot(p.x - 24, p.z - 40);
                if (d < 6 && std::hypot(p.x - 26.5, p.z - 40) > 5) return GOLD;
                if (p.x < 14 || p.x > 34) return GOLD;
                return mul(c, wrap(fl(p.x), 8) < 3 ? 0.88 : 1.0);
            });
        } else if (n == "weapon_rack") {
            m.box(6, 24, 0, 10, 32, 30, woodTex(WOOD_D, true));
            m.box(38, 24, 0, 42, 32, 30, woodTex(WOOD_D, true));
            m.box(6, 26, 8, 42, 30, 12, woodTex(WOOD)); m.box(6, 26, 24, 42, 30, 28, woodTex(WOOD));
            for (double x : {15.0, 24.0, 33.0}) {
                m.box(x - 1.5, 31, 4, x + 1.5, 32.5, 27, flat({206, 214, 226}));
                m.box(x - 4, 30.5, 27, x + 4, 33, 29.5, flat(GOLD));
                m.box(x - 1, 31, 29, x + 1, 33, 36, flat(WOOD_D));
            }
        } else if (n == "bones") {
            const Col b{226, 218, 196};
            m.rod({10, 24, 2}, {34, 36, 2}, 1.7, flat(b)); m.rod({12, 37, 2}, {36, 26, 2}, 1.7, flat(b));
            for (V p : {V{10, 24, 2}, V{34, 36, 2}, V{12, 37, 2}, V{36, 26, 2}}) m.ell(p, {2.8, 2.8, 2.6}, flat(b));
            m.ell({23, 26, 7}, {7, 6, 6.4}, [b](V p, V nn) {
                return nn.y > 0.2 && std::abs(std::abs(p.x - 23) - 2.8) < 1.6 && p.z > 5 && p.z < 9 ? INK : b;
            });
        } else if (n == "cracked_rune") {
            QImage img = blank();
            for (int y = 0; y < T; ++y) for (int x = 0; x < T; ++x) {
                const double d = std::hypot(x - 23.5, y - 23.5), a = std::atan2(y - 23.5, x - 23.5);
                if (hash(x / 5, y / 5, 9) < 40) continue;
                if (std::abs(d - 20) < 1 || std::abs(d - 15) < 0.7) put(img, x, y, {110, 206, 238, 230});
                else if (d < 15 && std::abs(d * std::cos(std::fmod(a + 4 * PI, 2 * PI / 7) - PI / 7) - 9) < 0.9) put(img, x, y, {240, 202, 96, 230});
            }
            emitImage(TileIds::objectId(n), 0, img, 0, 0, n);
            continue;
        } else if (n == "flower_bed") {
            m.shadow = false;
            const Col cs[5] = {{246, 214, 80}, {236, 130, 172}, {250, 248, 240}, {170, 120, 226}, {240, 120, 70}};
            for (int i = 0; i < 11; ++i) {
                const double x = 7 + (i * 13) % 35, y = 12 + (i * 9) % 31, h = 6 + i % 4;
                m.rod({x, y, 0}, {x, y, h}, 0.8, flat({58, 120, 50}));
                m.ell({x + 2, y, 2}, {2.4, 1.4, 1.4}, flat(LEAF));
                m.ell({x, y, h + 1}, {2.6, 2.4, 1.9}, flat(cs[i % 5]));
                m.ell({x, y + 1, h + 2.4}, {0.9, 0.9, 0.9}, flat({250, 236, 150}));
            }
        } else if (n == "potted_plant") {
            m.prism({24, 28, 0}, 7, 6, 12, 1.3, flat({184, 98, 62}), 12);
            m.prism({24, 28, 11}, 10, 8.6, 3, 1, flat({206, 118, 78}), 12);
            for (int i = 0; i < 11; ++i) {
                const double a = i * 0.571 * 1.0, r = 11 + i % 3 * 2;
                for (int j = 0; j <= 8; ++j) {
                    const double s = j / 8.0;
                    m.ell({24 + r * s * std::cos(a), 28 + r * 0.8 * s * std::sin(a), 14 + 17 * s - 11 * s * s * s}, {2.3 - s, 2.3 - s, 1.8 - s * .6}, flat(i % 2 ? LEAF : mul(LEAF, 1.22)));
                }
            }
        } else if (n == "candelabra") {
            m.prism({24, 27, 0}, 6, 5, 3, 0.6, flat(GOLD), 10);
            m.rod({24, 27, 2}, {24, 27, 16}, 1.3, flat(GOLD));
            m.rod({14, 27, 13}, {34, 27, 13}, 1.2, flat(GOLD));
            for (int i = -1; i <= 1; ++i) {
                const double z = i ? 13 : 16;
                m.prism({24.0 + i * 10, 27, z}, 1.8, 1.8, 7, 1, flat({248, 240, 216}), 8);
                flame(m, {24.0 + i * 10, 27, z + 7}, 1.3, f + i + 1);
            }
        } else if (n == "brazier") {
            for (int i = 0; i < 3; ++i) { const double a = i * 2.09 + 0.5; m.rod({24 + 9 * std::cos(a), 28 + 8 * std::sin(a), 0}, {24 + 5 * std::cos(a), 28 + 4 * std::sin(a), 16}, 1.5, flat(IRON_D)); }
            m.prism({24, 28, 14}, 7, 6, 7, 1.6, flat(IRON_D), 12);
            m.prism({24, 28, 20}, 11.6, 10, 2, 1, flat({176, 132, 62}), 12);
            m.prism({24, 28, 21.5}, 9.5, 8, 1, 1, flat(glow(214, 80, 28)), 12);
            flame(m, {24, 28, 22}, 3.8, f); flame(m, {19, 29, 22}, 2.2, f + 1); flame(m, {29, 29, 22}, 2.2, f + 3);
        } else if (n == "paper_lantern") {
            const double sway = std::sin(f * PI / 2) * 0.9;
            const double pulse = 0.92 + 0.08 * std::cos(f * PI / 2);
            m.prism({24, 28, 0}, 5.5, 5, 4, 0.8, flat(STONE_D), 8);
            m.rod({24, 28, 3}, {24, 28, 52}, 1.7, flat(WOOD_D));
            m.rod({24, 28, 49}, {33, 28, 49}, 1.3, flat(WOOD_D));
            m.rod({33, 28, 49}, {33 + sway, 28, 43}, 0.6, flat(GOLD));
            m.ell({33 + sway, 28, 37}, {6.4, 6.0, 6.8}, [pulse](V p, V) {
                if (std::abs(p.z - 42.5) < 1.2 || std::abs(p.z - 31.5) < 1.2) return GOLD;
                return glow(int(232 * pulse), int(92 * pulse), int(48 * pulse));
            });
            m.ell({33 + sway, 31, 37}, {3.0, 2.2, 4.0}, flat(glow(255, 212, 120)));
            m.rod({33 + sway, 28, 30.5}, {33 + sway * 1.4, 28, 25}, 0.9, flat({204, 48, 44}));
        } else if (n == "water_jar") {
            const Tex ceramic = [](V p, V nn) {
                if (nn.z > 0.5) return Col{58, 128, 184};
                return mul({132, 102, 74}, (p.z > 15 && p.z < 18) ? 0.78 : 1.0);
            };
            m.prism({24, 28, 0}, 12.5, 11, 13, 1.15, ceramic, 14);
            m.prism({24, 28, 13}, 14.3, 12.6, 6, 0.9, ceramic, 14);
            m.prism({24, 28, 18}, 11.4, 10, 1.4, 1.0, flat({78, 168, 216}), 14);
            m.rod({19, 28, 20}, {33, 25, 24}, 1.0, flat(WOOD_L));
            m.ell({19, 28, 20}, {2.8, 2.4, 2.0}, flat(WOOD));
        } else if (n == "wine_jar") {
            const Tex clay = [](V p, V nn) {
                if (nn.y > 0.5 && std::abs(p.x - 24) < 3.6 && p.z > 7 && p.z < 17) return Col{196, 44, 44};
                if (nn.z > 0.5) return Col{192, 62, 52};
                return mul({144, 82, 52}, wrap(fl(p.z), 6) == 0 ? 0.82 : 1.0);
            };
            m.prism({24, 28, 0}, 10, 9, 12, 1.18, clay, 14);
            m.prism({24, 28, 12}, 11.8, 10.6, 7, 0.72, clay, 14);
            m.prism({24, 28, 19}, 8.6, 7.6, 3.2, 0.95, flat({204, 48, 44}), 14);
            m.prism({24, 28, 18.5}, 9.0, 8.0, 1.2, 1.0, flat({212, 188, 128}), 14);
        } else if (n == "incense_burner") {
            for (int i = 0; i < 3; ++i) {
                const double a = i * 2.094 + 0.5;
                m.rod({24 + 8 * std::cos(a), 28 + 7 * std::sin(a), 0},
                      {24 + 6 * std::cos(a), 28 + 5 * std::sin(a), 10}, 1.6, flat(mul(GOLD, 0.72)));
            }
            m.prism({24, 28, 8}, 9.5, 8.2, 8, 1.12, speckle({176, 134, 62}, 11, 0.14), 12);
            m.prism({24, 28, 15.5}, 8.4, 7.2, 1.6, 1.0, flat({190, 186, 178}), 12);
            for (int i = -1; i <= 1; ++i) {
                m.rod({24.0 + i * 2.6, 28, 16}, {24.0 + i * 3.0, 28, 25}, 0.55, flat({138, 92, 52}));
                m.ell({24.0 + i * 3.0, 28, 25.4}, {0.9, 0.9, 0.9}, flat(glow(255, 118, 48)));
            }
            const double sway = std::sin(f * PI / 2) * 2.2;
            m.ell({24 + sway * 0.5, 28, 29}, {2.4, 1.8, 2.2}, flat({226, 224, 218, 150}));
            m.ell({24 - sway, 28, 34}, {3.2, 2.2, 2.6}, flat({226, 224, 218, 110}));
        } else if (n == "herb_cabinet") {
            const Tex woodBody = woodTex({96, 56, 34}, true);
            m.box(5, 18, 0, 43, 33, 42, woodBody);
            m.box(4, 17, 40, 44, 34, 43, woodTex(WOOD_L));
            for (int r = 0; r < 5; ++r) {
                for (int c = 0; c < 4; ++c) {
                    const double x = 7 + c * 8.6, z = 3 + r * 7.2;
                    m.box(x, 32.8, z, x + 7.6, 34.0, z + 6.0, flat({134, 82, 48}));
                    m.ell({x + 3.8, 34.4, z + 3.0}, {1.1, 0.8, 1.1}, flat(GOLD));
                }
            }
        } else if (n == "roast_feast") {
            m.shadow = false;
            m.prism({22, 24, 0}, 12, 9.5, 1.6, 1.12, flat({238, 236, 228}), 14);
            m.ell({21, 24, 4.5}, {7.8, 5.4, 4.4}, speckle({196, 108, 42}, 15, 0.22));
            m.ell({15, 26, 3.2}, {3.2, 2.2, 2.2}, flat({176, 86, 34}));
            m.ell({28, 22, 3.2}, {2.8, 2.0, 2.0}, flat({176, 86, 34}));
            m.prism({36, 29, 0}, 3.6, 3.4, 4.6, 0.9, flat({228, 228, 220}), 10);
            m.rod({30, 32, 1.2}, {41, 34, 1.2}, 0.6, flat(WOOD_D));
        } else if (n == "stone_bench") {
            m.box(8, 22, 0, 14, 34, 9, blockTex(STONE_D, 6, 9));
            m.box(34, 22, 0, 40, 34, 9, blockTex(STONE_D, 6, 9));
            m.box(4, 20, 9, 44, 36, 14, blockTex({168, 164, 156}, 10, 5));
        } else if (n == "wagon") {
            m.box(8, 16, 8, 40, 36, 12, woodTex(WOOD));
            for (double y : {16.0, 34.0}) m.box(8, y, 12, 40, y + 2, 22, woodTex(WOOD_L));
            m.box(8, 16, 12, 10, 36, 22, woodTex(WOOD_L));
            m.rod({40, 20, 11}, {47, 20, 11}, 1.4, flat(WOOD_D));
            m.rod({40, 32, 11}, {47, 32, 11}, 1.4, flat(WOOD_D));
            m.box(12, 20, 12, 26, 32, 21, speckle({198, 174, 128}, 4));
            m.box(26, 21, 12, 37, 31, 19, flat({112, 134, 168}));
            for (double y : {14.5, 36.5}) {
                m.ell({24, y, 9}, {9, 1.8, 9}, flat(WOOD_D));
                m.ell({24, y + (y > 25 ? 0.5 : -0.5), 9}, {3.2, 1.6, 3.2}, flat(IRON_D));
            }
        } else if (n == "salt_lamp") {
            const double pulse = 0.9 + 0.1 * std::sin(f * PI / 2);
            m.prism({24, 28, 0}, 6, 5.2, 5, 0.85, flat(STONE_D), 8);
            m.rod({24, 28, 4}, {24, 28, 44}, 2.0, flat(WOOD_D));
            m.box(18, 22, 42, 30, 34, 44, flat(IRON_D));
            m.ell({24, 28, 49}, {4.8, 4.5, 5.4}, flat(glow(int(255 * pulse), int(214 * pulse), int(124 * pulse))));
            m.box(18, 22, 53, 30, 34, 55, flat(IRON_D));
        } else if (n == "anchor_post") {
            m.prism({20, 28, 0}, 6, 5.5, 22, 0.92, woodTex(WOOD_D, true), 10);
            m.prism({20, 28, 13}, 6.8, 6.2, 3, 1.0, flat({188, 162, 112}), 10);
            m.rod({30, 30, 4}, {30, 26, 22}, 1.5, flat(IRON_D));
            m.rod({25, 26, 19}, {35, 26, 19}, 1.2, flat(IRON));
            m.ell({30, 30, 5}, {7.2, 2.2, 3.0}, flat(IRON_D));
        } else if (n == "fish_rack") {
            m.rod({10, 28, 0}, {10, 28, 26}, 1.6, flat(WOOD));
            m.rod({38, 28, 0}, {38, 28, 26}, 1.6, flat(WOOD));
            m.rod({8, 28, 24}, {40, 28, 24}, 1.4, flat(WOOD_L));
            for (double x : {16.0, 24.0, 32.0}) {
                m.rod({x, 28, 24}, {x, 28, 18}, 0.5, flat(PAPER));
                m.ell({x, 28, 13}, {2.6, 1.2, 5.8}, flat({176, 196, 212}));
            }
        } else if (n == "moon_lotus") {
            const double pulse = 0.85 + 0.15 * std::sin(f * PI / 2);
            m.ell({24, 28, 2}, {15, 12, 1.6}, flat({56, 118, 108}));
            for (int i = 0; i < 6; ++i) {
                const double a = i * (2 * PI / 6) + f * 0.08;
                m.ell({24 + 8 * std::cos(a), 28 + 6.5 * std::sin(a), 6}, {5.2, 3.6, 4.0},
                      flat(glow(int(176 * pulse), int(224 * pulse), int(252 * pulse))));
            }
            m.ell({24, 28, 9}, {4.2, 3.8, 3.4}, flat(glow(244, 250, 255)));
        } else if (n == "knight_statue") {
            m.box(10, 16, 0, 38, 40, 10, blockTex(STONE_D, 14, 5));
            m.prism({24, 28, 10}, 7.8, 6.4, 26, 0.86, speckle(STONE, 12), 10);
            m.ell({24, 28, 41}, {5.8, 5.4, 6.2}, speckle(STONE, 14));
            m.prism({24, 28, 46}, 6.2, 5.6, 4, 0.4, flat(STONE_D), 8);
            m.rod({24, 34, 10}, {24, 34, 34}, 1.3, flat({188, 190, 196}));
            m.rod({19, 34, 29}, {29, 34, 29}, 1.2, flat(GOLD));
        } else if (n == "joust_dummy") {
            m.prism({24, 28, 0}, 5.5, 5, 4, 0.8, flat(WOOD_D), 8);
            m.rod({24, 28, 3}, {24, 28, 34}, 2.0, flat(WOOD));
            m.rod({10, 28, 25}, {38, 28, 25}, 1.6, flat(WOOD));
            m.prism({24, 28, 14}, 7.4, 6.2, 16, 0.9, speckle({214, 186, 124}, 9), 10);
            m.ell({13, 30, 24}, {4.8, 1.5, 5.2}, flat({168, 48, 48}));
            m.ell({24, 28, 34}, {4.6, 4.4, 4.6}, flat({224, 198, 142}));
        } else if (n == "forge_hearth") {
            m.box(6, 14, 0, 42, 38, 18, blockTex(STONE_D, 12, 6));
            m.box(10, 18, 17, 38, 34, 20, flat(glow(214, 72, 24)));
            m.box(8, 12, 18, 18, 22, 36, blockTex(STONE_D, 10, 6));
            flame(m, {26, 26, 20}, 3.6, f);
            flame(m, {20, 27, 20}, 2.4, f + 1);
            flame(m, {32, 27, 20}, 2.2, f + 2);
        } else if (n == "glow_mushroom") {
            m.shadow = false;
            const double sh[][4] = {{17, 26, 13, 7}, {28, 22, 18, 9}, {30, 34, 11, 6}, {18, 34, 9, 5}};
            for (auto& s : sh) {
                m.rod({s[0], s[1], 0}, {s[0], s[1], s[2]}, 1.8, flat({188, 204, 188}));
                m.ell({s[0], s[1], s[2] + 1}, {s[3], s[3] * 0.85, s[3] * 0.56}, flat(glow(78, 232, 168)));
            }
        } else if (n == "stalagmite") {
            const double sp[][4] = {{18, 26, 28, 7}, {28, 24, 34, 8}, {24, 34, 18, 6}};
            for (auto& s : sp) {
                m.prism({s[0], s[1], 0}, s[3], s[3] * 0.85, s[2], 0.12, speckle({118, 116, 128}, 16, 0.2), 7);
            }
        } else if (n == "astral_orrery") {
            const double ang = f * PI / 4;
            m.prism({24, 28, 0}, 9, 7.6, 5, 0.8, flat(mul(GOLD, 0.72)), 10);
            m.rod({24, 28, 5}, {24, 28, 20}, 1.8, flat(GOLD));
            for (int i = 0; i < 16; ++i) {
                const double a = i * (2 * PI / 16) + ang;
                m.ell({24 + 12 * std::cos(a), 28 + 10 * std::sin(a), 26}, {1.6, 1.6, 1.6}, flat(GOLD));
                m.ell({24 + 9 * std::cos(a), 28 + 3 * std::sin(a), 26 + 9 * std::sin(a)}, {1.3, 1.3, 1.3}, flat(GOLD));
            }
            m.ell({24, 28, 26}, {4.6, 4.6, 4.6}, flat(glow(120, 214, 255)));
        } else if (n == "coral_cluster") {
            const Col cr{222, 86, 108}, tip{255, 168, 178};
            for (int i = 0; i < 6; ++i) {
                const double a = i * 1.047 + 0.3, h = 14 + (i % 3) * 6;
                m.rod({24, 28, 0}, {24 + 10 * std::cos(a), 28 + 8 * std::sin(a), h}, 2.4, flat(cr));
                m.ell({24 + 10 * std::cos(a), 28 + 8 * std::sin(a), h + 1}, {2.8, 2.5, 2.5}, flat(i % 2 ? glow(106, 232, 224) : tip));
            }
        } else if (n == "abyssal_obelisk") {
            const double pulse = 0.8 + 0.2 * std::sin(f * PI / 2);
            const Tex obs = [pulse](V p, V nn) {
                if (nn.y > 0.5 && std::abs(p.x - 24) < 2.2 && wrap(fl(p.z), 9) < 3 && p.z > 8 && p.z < 42) {
                    return glow(int(214 * pulse), int(84 * pulse), int(255 * pulse));
                }
                return mul({46, 40, 56}, 0.9 + 0.16 * hash(fl(p.x / 2), fl(p.z / 2), 88) / 255.0);
            };
            m.box(13, 18, 0, 35, 38, 7, flat({58, 52, 68}));
            m.prism({24, 28, 7}, 8.6, 7.6, 38, 0.55, obs, 6);
            m.prism({24, 28, 45}, 4.8, 4.2, 9, 0.05, obs, 6);
        } else if (n == "inn_banner") {
            const double wave = std::sin(f * PI / 2) * 1.6;
            m.prism({20, 28, 0}, 5.4, 5.0, 5, 0.82, flat(STONE_D), 8);
            m.rod({20, 28, 4}, {20, 28, 56}, 1.8, flat({122, 68, 38}));
            m.rod({20, 28, 53}, {38, 28, 53}, 1.3, flat({122, 68, 38}));
            m.box(22, 27 + wave * 0.2, 26, 37, 29 + wave * 0.5, 52, [](V p, V) {
                if (p.z < 29 || p.z > 49.5 || p.x < 24 || p.x > 35) return GOLD;
                const double d = std::hypot(p.x - 29.5, p.z - 39.5);
                if (d < 4.2 && d > 2.4) return GOLD;
                return Col{182, 42, 38};
            });
            m.ell({20, 28, 57}, {2.4, 2.4, 2.4}, flat(GOLD));
        } else if (n == "shop_plaque") {
            m.rod({11, 28, 0}, {11, 28, 28}, 1.8, flat({154, 44, 40}));
            m.rod({37, 28, 0}, {37, 28, 28}, 1.8, flat({154, 44, 40}));
            m.box(6, 26, 20, 42, 31, 34, [](V p, V nn) {
                if (nn.y > 0.5) {
                    if (p.x < 8.5 || p.x > 39.5 || p.z < 22 || p.z > 32) return GOLD;
                    if (std::abs(p.z - 27) < 1.2 && (wrap(fl(p.x), 8) > 1 && wrap(fl(p.x), 8) < 6) && p.x > 11 && p.x < 37) return GOLD;
                }
                return Col{38, 28, 24};
            });
        } else if (n == "stone_lion") {
            m.box(12, 16, 0, 36, 40, 8, blockTex({164, 160, 152}, 12, 4));
            m.ell({24, 26, 15}, {8.2, 9.2, 8.2}, speckle({192, 188, 178}, 27, 0.14));
            m.ell({24, 30, 25}, {7.8, 7.2, 7.6}, speckle({206, 202, 192}, 29, 0.16));
            m.ell({24, 35.5, 24}, {4.4, 3.2, 3.4}, flat({178, 174, 164}));
            m.ell({20, 36.2, 27}, {1.3, 1.0, 1.3}, flat({68, 60, 56}));
            m.ell({28, 36.2, 27}, {1.3, 1.0, 1.3}, flat({68, 60, 56}));
            for (double x : {18.5, 29.5}) m.ell({x, 34, 11}, {3.0, 3.6, 3.4}, flat({198, 194, 184}));
        }
        render(TileIds::objectId(n), f, m, n);
    }
}

// ---------------------------------------------------------------- 角色
// 角色座標：x 為角色左手側、y 為正前方，原點在腳下。xf 依朝向旋轉整個模型，
// 因此四個方向是同一個模型轉出來的，不是四張各自畫的圖。

struct Look {
    Col hair, tunic, trim, legs, cape = CLEAR;
    bool longHair = false, robe = false, hood = false, beard = false, helm = false, apron = false, hat = false, shield = false, crown = false;
    int weapon = 0; // 1 劍 2 杖
    Col orb{};
    Col skin = SKIN;
};

void face(Model& m, Direction d) {
    m.shadow = false;
    m.scale = 0.88;
    const double cx = 24, cy = 36;
    m.xf = [=](V p) -> V {
        switch (d) {
        case Direction::South: return {cx + p.x, cy + p.y, p.z};
        case Direction::North: return {cx - p.x, cy - p.y, p.z};
        case Direction::East: return {cx + p.y, cy - p.x, p.z};
        default: return {cx - p.y, cy + p.x, p.z};
        }
    };
}

// 材質需要角色自身座標，才能把五官與圍裙畫在正面。
std::function<V(V)> localOf(Direction d) {
    const double cx = 24, cy = 36;
    return [=](V p) -> V {
        const double x = p.x - cx, y = p.y - cy;
        switch (d) {
        case Direction::South: return {x, y, p.z};
        case Direction::North: return {-x, -y, p.z};
        case Direction::East: return {-y, x, p.z};
        default: return {y, -x, p.z};
        }
    };
}

void humanoid(Model& m, const Look& k, Direction dir, int f) {
    const auto loc = localOf(dir);
    const double sw = f == 1 ? 1 : f == 3 ? -1 : 0, b = f % 2 ? 1 : 0;
    if (!k.robe) {
        for (int s : {-1, 1}) {
            const double fwd = s * sw * 5, lift = s * sw < 0 ? 2 : 0;
            m.rod({s * 3.8, 0, 14 + b}, {s * 3.8, fwd, 4 + lift}, 2.9, flat(k.legs));
            m.ell({s * 3.8, fwd + 1.6, 2.4 + lift}, {3.1, 4.6, 2.6}, flat({84, 54, 36}));
        }
    } else {
        for (int s : {-1, 1}) m.ell({s * 3.6, s * sw * 4 + 3, 1.8}, {2.8, 4, 2}, flat({84, 54, 36}));
        m.prism({0, 0, 2}, 10, 8, 15 + b, 0.68, [=](V p, V) { return p.z < 4.4 ? k.trim : mul(k.tunic, 0.92); }, 14);
    }
    m.prism({0, 0, 13 + b}, 6.8, 4.8, 15, 1.18, [=](V p, V) {
        const V l = loc(p);
        if (p.z - b < 17) return p.z - b < 14.5 ? k.tunic : (l.y > 2 && std::abs(l.x) < 1.5 ? GOLD : WOOD_D);
        if (k.apron && l.y > 1 && std::abs(l.x) < 4.5) return Col{238, 230, 208};
        if (l.y > 1 && std::abs(l.x) < 1) return k.trim;
        const double fold = std::sin(1.2 * l.x + 0.28 * p.z);
        if (k.helm && l.y > 1 && std::fmod(p.z + 0.5 * fold, 2.5) < 0.48) return IRON_D;
        return mul(k.tunic, 0.93 + 0.08 * fold);
    }, 14);
    if (k.apron) m.box(-5, 5, 5, 5, 6.5, 17 + b, flat({238, 230, 208}));
    const Col mantle = k.cape.a ? k.cape : k.tunic;
    m.ell({0, 0, 27.5 + b}, {8.6, 5.4, 3.2}, [=](V p, V normal) {
        const V l = loc(p);
        if (k.helm) {
            const double plate = std::fmod(std::abs(l.x), 2.5);
            return plate < 0.45 ? IRON_D : mul(IRON, 0.93 + 0.18 * normal.z);
        }
        if (l.y > 2.5 && std::abs(l.x) < 2.2) return k.trim;
        const double fold = std::sin(l.x * 1.7 + l.y * 0.6);
        return mul(mantle, 0.92 + 0.08 * fold);
    });
    if (k.cape.a) m.ell({-3.3, 4, 27 + b}, {1.1, 0.9, 1.15}, flat(GOLD));
    for (int s : {-1, 1}) {
        const double fwd = -s * sw * 4.5 + (k.weapon && s < 0 ? 3 : 0);
        m.rod({s * 9.0, 0, 26 + b}, {s * 10.0, fwd, 17 + b}, 2.5, flat(s > 0 ? k.tunic : mul(k.tunic, 0.96)));
        m.ell({s * 10.0, fwd + 0.6, 15 + b}, {2.5, 2.5, 2.5}, flat(k.helm ? IRON_D : k.skin));
        if (s < 0 && k.weapon == 1) {
            m.rod({-10.5, fwd + 1, 15 + b}, {-12.5, fwd + 13, 31 + b}, 1.25, flat({222, 230, 240}));
            m.rod({-13, fwd + 2.6, 17 + b}, {-8, fwd + 2.6, 17 + b}, 1.2, flat(GOLD));
        } else if (s < 0 && k.weapon == 2) {
            m.rod({-11.5, fwd + 2.5, 1}, {-11.5, fwd + 2.5, 41 + b}, 1.2, flat(WOOD));
            Col o = k.orb; o.glow = true;
            m.ell({-11.5, fwd + 2.5, 43 + b}, {3.4, 3.4, 3.4}, flat(k.orb));
            m.ell({-11.5, fwd + 4.5, 44 + b}, {1.6, 1.6, 1.6}, flat(mix(o, glow(255, 255, 255), 0.6)));
        }
        if (s > 0 && k.shield) m.ell({12.5, 1.5, 19 + b}, {1.8, 6.5, 8}, [=](V p, V) {
            const V l = loc(p); return std::hypot(l.y - 1.5, p.z - 19 - b) < 3 ? GOLD : k.trim; });
    }
    if (k.cape.a) {
        const Col c = k.cape;
        for (int i = 0; i < 9; ++i) {
            const double t = i / 8.0;
            m.ell({0, -4.6 - 3.4 * t - std::abs(sw) * 2 * t, 27 + b - 22 * t}, {7.4 + 1.8 * t, 1.8, 3.4}, [=](V p, V) {
                return mul(c, wrap(fl(loc(p).x + 30), 5) == 0 ? 0.82 : 1.0); });
        }
    }
    const double hz = 36 + b;
    if (k.hood) {
        m.ell({0, -0.6, hz + 0.5}, {8, 7.4, 8.6}, [=](V p, V) {
            const V l = loc(p);
            if (l.y > 3.2 && std::hypot(l.x / 5.2, (p.z - hz + 1) / 5.4) < 1) {
                if (std::abs(std::abs(l.x) - 2.4) < 1.1 && std::abs(p.z - hz) < 1.1) return glow(255, 96, 70);
                return Col{30, 20, 36};
            }
            return k.tunic;
        });
        m.ell({0, -4.5, hz + 4}, {4, 5, 4}, flat(k.tunic));
        return;
    }
    m.ell({0, 0, hz}, {6.8, 6.2, 7.2}, [=](V p, V) {
        const V l = loc(p);
        const double z = p.z - hz;
        if (l.y > 2.2 && std::abs(l.x) > 1.4 && std::abs(l.x) < 4.4 && z > -1.8 && z < 1.4) return std::abs(l.x) > 3.4 ? Col{244, 240, 232} : INK;
        if (l.y > 3 && std::abs(l.x) < 1.8 && z > -4.8 && z < -3.8) return Col{176, 92, 80};
        return k.skin;
    });
    m.ell({0, 6.2, hz - 1.6}, {1.3, 1.6, 1.4}, flat(mul(k.skin, 1.05)));
    if (k.beard) { m.ell({0, 4, hz - 6}, {4.8, 3.6, 4.6}, flat(k.hair)); }
    if (k.helm) {
        m.ell({0, -0.6, hz + 2.4}, {7.7, 7.2, 6.6}, flat(IRON));
        m.box(-0.9, 5.4, hz - 2, 0.9, 7.6, hz + 4, flat(IRON));
        for (int i = 0; i < 7; ++i) m.ell({0, 5.0 - i * 2, hz + 9.4 - i * i * 0.12}, {1.5, 1.8, 2.6}, flat(k.trim));
        return;
    }
    m.ell({0, -1.9, hz + 1.9}, {7.7, 6.7, 7.0}, [=](V p, V) {
        const V l = loc(p);
        return mul(k.hair, 0.91 + 0.16 * std::sin(l.x * 2 + 0.12 * l.y * l.y));
    });
    m.ell({2.6, 3.2, hz + 5}, {4.6, 3, 2.6}, flat(mul(k.hair, 1.12)));
    if (k.longHair) for (int i = 0; i < 7; ++i) m.ell({0, -5.0 - i * 0.25, hz - 1 - i * 2.4}, {6.8 - i * 0.55, 2.8, 3.2}, flat(mul(k.hair, i % 2 ? 0.94 : 1.0)));
    if (k.crown) m.prism({0, 0, hz + 4}, 7.9, 7.2, 2.4, 1.02, flat(GOLD), 16);
    if (k.hat) {
        m.prism({0, 0, hz + 3.2}, 12, 11, 1.8, 0.9, flat({214, 180, 104}), 18);
        m.prism({0, 0, hz + 4.8}, 7, 6.6, 6, 0.7, flat({224, 192, 118}), 14);
    }
}

void creature(Model& m, const QString& n, Direction dir, int f) {
    const auto loc = localOf(dir);
    const double s = std::sin(f * PI / 2), sw = f == 1 ? 1 : f == 3 ? -1 : 0;
    auto eyes = [=](Col base, double z, double gap, Col eye, double r = 1.5) -> Tex {
        return [=](V p, V) {
            const V l = loc(p);
            return l.y > 0 && std::hypot(std::abs(l.x) - gap, p.z - z) < r ? eye : base;
        };
    };
    if (n == "dire_wolf") {
        const Col fur{108, 106, 120}, dark{76, 74, 88};
        for (int a : {-1, 1}) for (int c : {-1, 1}) {
            const double sg = a * c * sw * 4;
            m.rod({a * 4.0, c * 9.0, 13}, {a * 4.0, c * 9.0 + sg, 2}, 2.3, flat(dark));
            m.ell({a * 4.0, c * 9.0 + sg + 1.4, 1.5}, {2.5, 3.2, 1.8}, flat(dark));
        }
        m.ell({0, 0, 17}, {6.6, 14, 6.6}, speckle(fur, 6, 0.18));
        m.ell({0, 8, 20}, {7.4, 7, 7.4}, speckle(mul(fur, 1.1), 7, 0.18));
        m.ell({0, 16, 25}, {5.6, 6, 5.4}, eyes(fur, 26.5, 2.6, glow(255, 176, 60), 1.4));
        m.ell({0, 22, 22.6}, {2.9, 5, 2.7}, flat(mul(fur, 1.15)));
        m.ell({0, 26.6, 23.6}, {1.5, 1.4, 1.3}, flat(INK));
        for (int a : {-1, 1}) m.prism({a * 3.4, 13.5, 28}, 2.2, 1.8, 6.5, 0.1, flat(dark), 6);
        m.rod({0, -12, 19}, {s * 2, -23, 14}, 2.9, flat(dark));
    } else if (n == "wild_boar") {
        const Col hide{94, 68, 52}, dark{60, 42, 34};
        for (int a : {-1, 1}) for (int c : {-1, 1}) {
            const double sg = a * c * sw * 4;
            m.rod({a * 4.4, c * 8.0, 11}, {a * 4.4, c * 8.0 + sg, 2}, 2.4, flat(dark));
            m.ell({a * 4.4, c * 8.0 + sg + 1.0, 1.5}, {2.4, 2.8, 1.8}, flat(INK));
        }
        m.ell({0, -1, 15}, {8.2, 12.6, 7.6}, speckle(hide, 12, 0.22));
        for (int i = -2; i <= 2; ++i) m.ell({0, i * 4.2, 22.6 - std::abs(i) * 0.4}, {2.4, 3.2, 2.2}, flat(dark));
        m.ell({0, 11.5, 16}, {6.8, 6.4, 6.2}, eyes(hide, 17.5, 3.0, glow(255, 120, 60), 1.4));
        m.ell({0, 18.2, 13.5}, {3.6, 4.2, 3.0}, flat({156, 108, 96}));
        for (int a : {-1, 1}) {
            m.rod({a * 3.0, 16.5, 12.5}, {a * 5.6, 20.0, 18.0}, 1.1, flat({244, 238, 220}));
            m.prism({a * 4.0, 9.0, 20.5}, 2.2, 1.6, 4.5, 0.3, flat(dark), 6);
        }
        m.rod({0, -13, 15}, {s * 2.5, -19, 12}, 1.4, flat(dark));
    } else if (n == "mountain_tiger") {
        const Col fur{218, 134, 48}, belly{242, 226, 194};
        const Tex stripe = [=](V p, V) {
            const V l = loc(p);
            if (p.z < 11.5 && std::abs(l.x) < 4.5) return belly;
            if (std::sin(l.y * 0.85 + l.x * 0.25) > 0.62) return Col{36, 28, 24};
            return mul(fur, 0.94 + 0.12 * (hash(fl(l.x), fl(l.y), 23) / 255.0));
        };
        for (int a : {-1, 1}) for (int c : {-1, 1}) {
            const double sg = a * c * sw * 4.5;
            m.rod({a * 4.6, c * 9.5, 14}, {a * 4.6, c * 9.5 + sg, 2}, 2.6, stripe);
            m.ell({a * 4.6, c * 9.5 + sg + 1.5, 1.6}, {2.9, 3.4, 1.9}, flat(fur));
        }
        m.ell({0, 0, 17}, {7.4, 14.5, 7.2}, stripe);
        m.ell({0, 9, 19.5}, {8.2, 7.2, 7.6}, stripe);
        m.ell({0, 17, 23}, {6.4, 6.2, 5.8}, eyes(fur, 24.4, 2.8, glow(255, 226, 86), 1.4));
        m.ell({0, 22.8, 20.6}, {3.6, 3.2, 2.6}, flat(belly));
        m.ell({0, 25.6, 21.8}, {1.6, 1.2, 1.2}, flat(INK));
        for (int a : {-1, 1}) m.prism({a * 4.4, 14.5, 27.5}, 2.2, 1.8, 4.6, 0.25, flat(Col{36, 28, 24}), 6);
        m.rod({0, -13, 18}, {s * 3.5, -26, 15 + s * 2}, 2.2, stripe);
    } else if (n == "mist_wisp") {
        const double z = 10 + s * 2.0;
        const Col c{148, 232, 252, 220};
        m.ell({0, 0, z + 14}, {8.6, 7.8, 9.6}, eyes(c, z + 15.5, 3.2, glow(255, 255, 255), 1.8));
        m.prism({0, -2, z + 2}, 4.0, 3.6, 12, 1.6, flat(c), 10);
        m.ell({9.0 * std::cos(f * PI / 2), 9.0 * std::sin(f * PI / 2), z + 14}, {2.2, 2.2, 2.2}, flat(glow(214, 248, 255)));
        m.ell({-8.0 * std::cos(f * PI / 2), 6.0, z + 21}, {1.6, 1.6, 1.6}, flat(glow(166, 236, 255)));
    } else if (n == "forest_spider") {
        const Col dark{44, 48, 52}, stripe{86, 168, 86};
        m.ell({0, -7, 13}, {9.4, 9.6, 7.8}, [=](V p, V) {
            return std::abs(loc(p).x) < 2.2 ? stripe : dark;
        });
        m.ell({0, 7, 11}, {6.4, 5.6, 5.0}, eyes(dark, 12.2, 2.6, glow(255, 64, 52), 1.3));
        for (int a : {-1, 1}) {
            m.rod({a * 2.6, 12, 9.5}, {a * 2.0, 15.5, 7.5}, 1.0, flat({206, 206, 196}));
            for (int l = 0; l < 4; ++l) {
                const double y = -4 + l * 4.5, lift = ((l + (a > 0)) % 2 ? 1 : -1) * sw * 2.6;
                m.rod({a * 6.0, y, 11}, {a * 14.0, y + lift, 14}, 1.2, flat(dark));
                m.rod({a * 14.0, y + lift, 14}, {a * 18.0, y + lift * 1.4, 2}, 1.0, flat(dark));
            }
        }
    } else if (n == "cave_slime") {
        const double sx = 1.0 + 0.1 * sw, sy = 1.0 - 0.08 * sw;
        const Col body{58, 186, 138, 215};
        m.ell({0, 0, 9}, {13.0 * sx, 11.4 * sy, 10.6}, eyes(body, 11.5, 3.8, Col{18, 42, 34}, 1.7));
        m.ell({0, -1, 12}, {5.0, 4.4, 4.6}, flat(glow(168, 255, 206)));
        m.ell({6.0 * sx, 6.0, 4.0}, {3.2, 2.8, 2.4}, flat(body));
    } else if (n == "abyssal_crab") {
        const Col shell{178, 52, 46}, dark{112, 32, 32};
        m.ell({0, -2, 12}, {13.0, 10.4, 7.2}, speckle(shell, 19, 0.18));
        for (int a : {-1, 1}) {
            m.rod({a * 4.0, 6.0, 15.0}, {a * 4.6, 9.5, 20.0}, 1.1, flat(dark));
            m.ell({a * 4.6, 9.8, 21.0}, {1.6, 1.6, 1.6}, flat(glow(255, 218, 76)));
            // massive forward pincers
            m.rod({a * 10.0, 4.0, 11.0}, {a * 13.0, 12.0, 13.0}, 2.4, flat(shell));
            m.ell({a * 13.0, 16.5 + sw * a * 1.4, 13.0}, {4.2, 5.4, 3.4}, flat(shell));
            for (int l = 0; l < 3; ++l) {
                const double y = -7 + l * 5.0, lift = ((l + (a > 0)) % 2 ? 1 : -1) * sw * 2.2;
                m.rod({a * 11.0, y, 9}, {a * 18.0, y + lift, 2}, 1.5, flat(dark));
            }
        }
    } else if (n == "bramble_sprite") {
        for (int a : {-1, 1}) m.rod({a * 4.0, 0, 8}, {a * 4.0, a * sw * 4, 1.5}, 2, flat(WOOD_D));
        m.ell({0, 0, 16}, {11, 9.5, 10}, [=](V p, V) {
            const V l = loc(p);
            if (l.y > 0 && std::hypot(std::abs(l.x) - 3.8, p.z - 17) < 2.1) return glow(255, 222, 80);
            const int h = hash(fl(p.x / 2), fl(p.z / 2), 71);
            return mul({72, 128, 58}, h > 190 ? 1.3 : h < 70 ? 0.72 : 1.0);
        });
        for (int i = 0; i < 12; ++i) {
            const double a = i * 2.4, z = 9 + (i * 5) % 19;
            m.rod({9 * std::cos(a), 8 * std::sin(a), z}, {14 * std::cos(a), 12.5 * std::sin(a), z + 4}, 1.0, flat({150, 116, 66}));
        }
        m.ell({0, 0, 28}, {4, 4, 3}, flat({226, 92, 120}));
        m.ell({0, 0, 30.5}, {1.8, 1.8, 1.6}, flat({252, 224, 120}));
    } else if (n == "soul" || n == "crypt_wraith") {
        const bool wr = n == "crypt_wraith";
        const Col c = wr ? Col{84, 66, 122} : Col{150, 208, 234, 215};
        const double z = 5 + s * 1.5;
        m.prism({0, -1, z}, 3 , 3, 24, 2.7, [=](V p, V) { return mul(c, wrap(fl(p.x + 40), 5) == 0 ? 0.84 : 1.0); }, 12);
        m.ell({0, 0, z + 28}, {8, 7, 8.6}, eyes(c, z + 27.5, 3, wr ? glow(140, 246, 255) : Col{30, 62, 96}, 1.8));
        for (int a : {-1, 1}) {
            m.rod({a * 8.0, 0, z + 21}, {a * 10.0, 9, z + 15 + a * s}, 2.4, flat(mul(c, 0.94)));
            if (wr) for (int j = -1; j <= 1; ++j) m.rod({a * 10.0 + j * 1.6, 10, z + 15 + a * s}, {a * 10.0 + j * 2.4, 14, z + 12 + a * s}, 0.8, flat({226, 222, 206}));
        }
        if (wr) m.ell({0, -5, z + 33}, {4.6, 5.6, 5}, flat(c));
    } else if (n == "gargoyle") {
        const Col c{128, 126, 142};
        for (int a : {-1, 1}) {
            m.rod({a * 4.6, 0, 13}, {a * 5.0, a * sw * 4, 3}, 3.3, flat(c));
            m.ell({a * 5.0, a * sw * 4 + 2, 2}, {3.6, 4.6, 2.2}, flat(mul(c, 0.85)));
            m.rod({a * 9.0, 0, 27}, {a * 12.0, 5, 15}, 3, flat(c));
            for (int i = 0; i < 9; ++i) { // 展開的石翼
                const double t = i / 8.0;
                m.ell({a * (4 + 17 * t), -6 - 3 * t, 28 + 13 * t + s * 2 * t - 9 * t * t}, {2.6, 1.5, 9.5 - 5.5 * t}, flat(mul({104, 98, 124}, i % 3 ? 1.0 : 0.8)));
            }
            m.rod({a * 3.6, 0, 41}, {a * 6.4, -2, 47}, 1.4, flat({214, 204, 180}));
        }
        m.ell({0, 0, 21}, {9.5, 7, 9.6}, speckle(c, 8));
        m.ell({0, 2, 35}, {6.6, 6.4, 6.6}, eyes(c, 36, 2.8, glow(255, 106, 56), 1.6));
        m.ell({0, 8, 33}, {3.4, 3, 2.6}, flat(mul(c, 1.1)));
    } else { // serpent_warden, leviathan：盤身加昂起的頸部
        const bool sea = n == "leviathan";
        const Col c = sea ? Col{48, 128, 160} : Col{60, 150, 112}, belly = sea ? Col{170, 216, 206} : Col{214, 206, 138};
        const Tex scale = [=](V p, V) {
            const V l = loc(p);
            if (l.y > 3 && std::abs(l.x) < 3.4 && p.z > 13) return mul(belly, wrap(fl(p.z), 4) == 0 ? 0.8 : 1.0);
            return mul(c, (wrap(fl(p.x + p.z), 4) == 0 || wrap(fl(p.x - p.z), 4) == 0) ? 0.8 : 1.05);
        };
        const double g = sea ? 1.25 : 1.0;
        for (int i = 0; i < 26; ++i) {
            const double a = i * 0.36, r = (15 - i * 0.28) * g;
            m.ell({r * std::cos(a + 1), r * std::sin(a + 1) - 2, 4.5 + i * 0.22}, {5 * g, 5 * g, 4.6 * g}, scale);
        }
        for (int i = 0; i <= 14; ++i) {
            const double t = i / 14.0;
            m.ell({s * 2 * t, -3 + 5 * std::sin(t * PI) + 3 * t, 9 + 25 * g * t}, {(6 - t) * g, (5.4 - t) * g, 4 * g}, scale);
        }
        const double hz = 9 + 27 * g;
        m.ell({s * 2, 2, hz - 3}, {11 * g, 2.4, 9 * g}, flat(mul(c, 0.82)));
        m.ell({s * 2, 5, hz}, {6.2 * g, 7.6 * g, 5 * g}, eyes(c, hz + 1.6, 3.4 * g, glow(255, 214, 70), 1.8));
        m.ell({s * 2, 12 * g, hz - 1.6}, {4 * g, 4 * g, 2.8 * g}, flat(mul(c, 1.12)));
        m.rod({s * 2, 15 * g, hz - 2.6}, {s * 2, 20 * g, hz - 4}, 0.8, flat({214, 52, 70}));
        for (int a : {-1, 1}) m.rod({a * 4.0 * g + s * 2, 1, hz + 4}, {a * 7.0 * g + s * 2, -5, hz + 10 * g}, 1.4, flat(sea ? Col{240, 150, 90} : GOLD));
    }
}

Look lookOf(const QString& n) {
    Look k;
    const Col brown{104, 64, 38}, grey{206, 202, 196}, black{48, 38, 44};
    k.hair = brown; k.tunic = {98, 128, 80}; k.trim = {196, 160, 92}; k.legs = {86, 68, 52};
    if (n == "rowan") { k.tunic = {58, 104, 184}; k.trim = GOLD; k.legs = {78, 66, 60}; k.cape = {168, 52, 48}; k.weapon = 1; }
    else if (n == "lyra") { k.hair = {92, 124, 196}; k.tunic = {228, 236, 244}; k.trim = {92, 176, 222}; k.robe = k.longHair = true; k.weapon = 2; k.orb = {104, 214, 246}; }
    else if (n.startsWith("seraphina")) { k.hair = {196, 64, 46}; k.tunic = {160, 44, 58}; k.trim = GOLD; k.legs = {70, 44, 52}; k.longHair = true; k.weapon = 1; }
    else if (n == "pippa") { k.hair = {214, 138, 62}; k.tunic = {84, 160, 82}; k.trim = {236, 218, 120}; k.robe = k.longHair = true; k.weapon = 2; k.orb = {146, 234, 112}; }
    else if (n == "innkeeper") { k.hair = {150, 96, 58}; k.tunic = {158, 82, 66}; k.robe = k.longHair = k.apron = true; }
    else if (n == "sword_saint") { k.hair = grey; k.tunic = {134, 108, 78}; k.cape = {96, 84, 72}; k.beard = true; k.weapon = 1; }
    else if (n == "priestess") { k.hair = grey; k.tunic = {240, 232, 208}; k.trim = {130, 96, 180}; k.robe = k.longHair = k.crown = true; k.cape = {130, 96, 180}; k.weapon = 2; k.orb = {252, 216, 104}; }
    else if (n == "ferryman") { k.tunic = {66, 112, 140}; k.hat = k.beard = true; k.weapon = 0; }
    else if (n == "guard") { k.tunic = {92, 108, 140}; k.trim = {186, 52, 52}; k.legs = {92, 96, 110}; k.helm = k.shield = true; k.weapon = 1; }
    else if (n == "merchant") { k.hair = black; k.tunic = {176, 122, 54}; k.apron = k.beard = true; }
    else if (n == "cultist" || n == "cult_acolyte") { k.tunic = {96, 50, 104}; k.trim = {198, 60, 70}; k.robe = k.hood = true; if (n == "cult_acolyte") { k.weapon = 2; k.orb = {238, 74, 92}; } }
    else if (n == "inquisitor_archon") { k.hair = black; k.tunic = {126, 36, 62}; k.trim = GOLD; k.cape = {58, 32, 58}; k.crown = k.shield = true; k.weapon = 1; }
    else if (n == "malakor") { k.hair = grey; k.tunic = {76, 34, 74}; k.trim = GOLD; k.cape = {168, 36, 58}; k.robe = k.beard = k.crown = true; k.weapon = 2; k.orb = {255, 76, 116}; k.skin = {214, 190, 184}; }
    else if (n == "chen_weisha") { k.hair = grey; k.tunic = {48, 116, 132}; k.trim = GOLD; k.robe = k.beard = true; k.cape = {36, 78, 92}; k.weapon = 1; }
    else if (n == "scholar") { k.hair = black; k.tunic = {88, 112, 154}; k.trim = {220, 212, 184}; k.robe = true; k.hat = true; }
    else if (n == "arbao") { k.hair = black; k.tunic = {66, 148, 192}; k.trim = {244, 232, 196}; k.legs = {56, 78, 108}; k.longHair = true; k.weapon = 1; }
    else if (n == "blind_gammer") { k.hair = grey; k.tunic = {118, 104, 88}; k.trim = {168, 148, 118}; k.robe = k.longHair = true; k.weapon = 2; k.orb = {144, 102, 58}; }
    else if (n == "white_maiden") { k.hair = black; k.tunic = {236, 240, 246}; k.trim = {118, 186, 178}; k.robe = k.longHair = true; k.weapon = 1; }
    else if (n == "snow_guard") { k.tunic = {108, 96, 82}; k.trim = {188, 52, 48}; k.legs = {84, 78, 72}; k.helm = k.shield = true; k.weapon = 1; }
    else if (n == "oldman_black") { k.hair = grey; k.tunic = {42, 38, 48}; k.trim = {168, 42, 48}; k.legs = {36, 32, 40}; k.cape = {32, 28, 38}; k.beard = true; k.weapon = 1; }
    else if (n == "oldpine_bandit") { k.hair = black; k.tunic = {116, 74, 46}; k.trim = {164, 48, 42}; k.legs = {68, 50, 38}; k.weapon = 1; }
    else if (n == "oldpine_chief") { k.hair = black; k.tunic = {128, 38, 38}; k.trim = GOLD; k.legs = {56, 36, 34}; k.cape = {148, 30, 34}; k.helm = k.shield = true; k.weapon = 1; }
    else if (n == "astral_sentinel") { k.hair = grey; k.tunic = {58, 56, 98}; k.trim = GOLD; k.legs = {44, 42, 68}; k.cape = {82, 64, 138}; k.helm = k.shield = true; k.weapon = 1; }
    else if (n == "eclipse_knight") { k.hair = black; k.tunic = {104, 24, 38}; k.trim = {224, 178, 72}; k.legs = {38, 28, 36}; k.cape = {142, 22, 42}; k.helm = k.shield = true; k.weapon = 1; }
    return k;
}

void makeActors() {
    const QStringList beasts = {"soul", "bramble_sprite", "dire_wolf", "crypt_wraith", "gargoyle", "serpent_warden", "leviathan",
                                "wild_boar", "mountain_tiger", "mist_wisp", "forest_spider", "cave_slime", "abyssal_crab"};
    for (const QString& n : TileIds::actorNames())
        for (int d = 0; d < 4; ++d)
            for (int f = 0; f < 4; ++f) {
                Model m;
                face(m, Direction(d));
                if (n == "leviathan") m.scale = 1.0;
                if (beasts.contains(n)) creature(m, n, Direction(d), f);
                else humanoid(m, lookOf(n), Direction(d), f);
                render(TileIds::actorId(n, Direction(d)), f, m, n);
            }
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) { qCritical("用法：tilegen <輸出資料夾>"); return 2; }
    makeGround(); makeWalls(); makeScenery(); makeObjects(); makeActors();

    // 依高度排序後逐列排入同一張圖
    QVector<int> order(g_out.size());
    for (int i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [](int a, int b) { return g_out[a].img.height() > g_out[b].img.height(); });
    constexpr int W = 4096;
    QVector<QPoint> pos(g_out.size());
    int x = 0, y = 0, rowH = 0;
    for (int i : order) {
        const QImage& im = g_out[i].img;
        if (x + im.width() > W) { x = 0; y += rowH + 1; rowH = 0; }
        pos[i] = {x, y}; x += im.width() + 1; rowH = qMax(rowH, im.height());
    }
    QImage sheet(W, y + rowH, QImage::Format_ARGB32);
    sheet.fill(0);
    QFile tsv(QString::fromLocal8Bit(argv[1]) + "/tileset.tsv");
    if (!tsv.open(QIODevice::WriteOnly | QIODevice::Truncate)) { qCritical("無法寫入索引檔"); return 1; }
    QTextStream ts(&tsv);
    ts << "#id\tframe\tx\ty\tw\th\tox\toy\tname\tpixels_per_unit\n";
    QPainter p(&sheet);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    for (int i = 0; i < g_out.size(); ++i) {
        const Entry& e = g_out[i];
        p.drawImage(pos[i], e.img);
        ts << e.id << '\t' << e.frame << '\t' << pos[i].x() << '\t' << pos[i].y() << '\t' << e.img.width() << '\t'
           << e.img.height() << '\t' << e.ox << '\t' << e.oy << '\t' << e.name << '\t' << e.density << '\n';
    }
    p.end();
    if (!sheet.save(QString::fromLocal8Bit(argv[1]) + "/tileset.png")) { qCritical("無法寫入圖塊檔"); return 1; }
    qInfo("%d 張圖，%dx%d", int(g_out.size()), sheet.width(), sheet.height());
    return 0;
}
