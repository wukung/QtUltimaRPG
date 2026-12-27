#include "model.h"

namespace tilegen {

struct Hit { int prim = -1; double z = -1e9; V p, n; };

// 沿射線 o + t*d 找最大的 t。鏡頭在 t 大的一側。
static Hit trace(const Model& m, V o, V d, double tMin, double tMax) {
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

QVector<Entry> g_out;

void emitImage(int id, int frame, const QImage& img, int ox, int oy, const QString& name, int density) {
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

static void renderLevel(int id, int frame, const Model& full, const QString& name, bool pit, int level, double lo, double hi);

// 依 TileIds::stackOf 把高物切成數節，每節各自成為一張圖。
void render(int id, int frame, const Model& m, const QString& name, bool pit) {
    const QVector<int> lifts = TileIds::stackOf(id);
    for (int i = 0; i < lifts.size(); ++i) {
        const double hi = m.segment ? 24 : i + 1 < lifts.size() ? lifts[i + 1] : 1e6;
        renderLevel(id + i * TileIds::LevelStep, frame, m, name, pit, i, lifts[i], hi);
    }
}

// 把模型在 lo..hi 之間的部分算成圖。平面體在 hi 切平，露出切面；橢球整顆歸給球心所在的那一節。
// ground=true 時允許 z<0（向下的階梯），且只畫出洞口範圍。
static void renderLevel(int id, int frame, const Model& full, const QString& name, bool pit, int level, double lo, double hi) {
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

void flame(Model& m, V p, double s, int f) {
    const double sway = std::sin(f * PI / 2) * s * 0.25, h = 1 + 0.15 * std::cos(f * PI / 2);
    m.ell(p + V{0, 0, 2.2 * s * h}, {1.5 * s, 1.5 * s, 2.6 * s * h}, flat(glow(240, 118, 34)));
    m.ell(p + V{sway, 0.5 * s, 2.6 * s * h}, {1.0 * s, 1.3 * s, 1.9 * s * h}, flat(glow(254, 196, 70)));
    m.ell(p + V{0, 1.0 * s, 1.4 * s}, {0.6 * s, 1.0 * s, 1.0 * s}, flat(glow(255, 242, 180)));
}

} // namespace tilegen
