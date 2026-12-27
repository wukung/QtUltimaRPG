#include "model.h"

namespace tilegen {

namespace {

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

} // namespace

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

} // namespace tilegen
