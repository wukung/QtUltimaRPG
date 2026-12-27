#include "model.h"

namespace tilegen {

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

} // namespace tilegen
