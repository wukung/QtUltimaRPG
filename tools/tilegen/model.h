#ifndef TILEGEN_MODEL_H
#define TILEGEN_MODEL_H

// 以簡單的 3D 形體描述圖塊，並用同一個斜投影算成像素圖。
//
// 座標：x 向東、y 向南、z 向上，一格為 48x48。
// Projection: ground (x, y) plus the shared height offset.
#include "TileIds.h"
#include <QImage>
#include <QString>
#include <QVector>
#include <cmath>
#include <functional>

namespace tilegen {

constexpr int T = 48;
constexpr double WALL_H = 48;  // 牆高：兩節，高過人物
constexpr double PI = 3.14159265358979;

struct V { double x = 0, y = 0, z = 0; };
inline V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V operator*(V a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V unit(V a) { return a * (1.0 / std::sqrt(dot(a, a))); }

struct Col { int r = 0, g = 0, b = 0, a = 255; bool glow = false; };
inline Col mul(Col c, double f) {
    auto q = [&](int v) { return qBound(0, int(v * f + 0.5), 255); };
    return {q(c.r), q(c.g), q(c.b), c.a, c.glow};
}
inline Col mix(Col a, Col b, double t) {
    return {int(a.r + (b.r - a.r) * t), int(a.g + (b.g - a.g) * t), int(a.b + (b.b - a.b) * t), a.a, a.glow};
}
inline Col glow(int r, int g, int b, int a = 255) { return {r, g, b, a, true}; }

inline int hash(int x, int y, int seed) {
    unsigned h = unsigned(x) * 374761393u + unsigned(y) * 668265263u + unsigned(seed) * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return int((h ^ (h >> 16)) & 255u);
}
inline int wrap(int v, int m) { return ((v % m) + m) % m; }
inline int fl(double v) { return int(std::floor(v)); }

using Tex = std::function<Col(V p, V n)>;
inline Tex flat(Col c) { return [c](V, V) { return c; }; }
inline Tex speckle(Col c, int seed, double amt = 0.12) {
    return [=](V p, V) { return mul(c, 1.0 + amt * (hash(fl(p.x / 2), fl((p.y + p.z * 3) / 2), seed) - 128) / 128.0); };
}

const Col WOOD{146, 98, 54}, WOOD_D{104, 66, 36}, WOOD_L{178, 128, 76}, IRON{128, 136, 150}, IRON_D{74, 80, 94};
const Col STONE{150, 146, 140}, STONE_D{104, 102, 104}, GOLD{222, 178, 66}, PAPER{232, 218, 180};
const Col SKIN{234, 188, 146}, INK{22, 18, 24}, LEAF{70, 138, 56}, CLEAR{0, 0, 0, 0};

inline Tex woodTex(Col c, bool vertical = false) {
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
inline Tex blockTex(Col c, double cw = 14, double ch = 8) {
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

struct Entry { int id, frame; QImage img; int ox, oy; QString name; int density; };
// Every picture made so far, in the order of the index file.
extern QVector<Entry> g_out;

void emitImage(int id, int frame, const QImage& img, int ox, int oy, const QString& name, int density = 1);
// 依 TileIds::stackOf 把高物切成數節，每節各自成為一張圖。
void render(int id, int frame, const Model& m, const QString& name, bool pit = false);

inline QImage blank() { QImage i(T, T, QImage::Format_ARGB32); i.fill(0); return i; }
inline void put(QImage& i, int x, int y, Col c) { if (i.rect().contains(x, y)) i.setPixel(x, y, qRgba(c.r, c.g, c.b, c.a)); }

void flame(Model& m, V p, double s, int f);
inline void transposeModel(Model& m) { m.xf = [](V p) { return V{p.y, p.x, p.z}; }; }

void makeGround();
void makeWalls();
void makeScenery();
void makeObjects();
void makeActors();

} // namespace tilegen

#endif // TILEGEN_MODEL_H
