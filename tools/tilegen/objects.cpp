#include "model.h"

namespace tilegen {

namespace {

void drawBarrel(Model& m, int) {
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
}

void drawCrate(Model& m, int) {
    m.box(8, 14, 0, 38, 42, 25, [](V p, V nn) {
        const double u = nn.z > .5 ? p.x : std::abs(nn.x) > .5 ? p.y - 6 : p.x, v = nn.z > .5 ? p.y - 14 : p.z;
        const double hi = nn.z > .5 ? 28 : 25;
        if (u < 12 || u > 34 || v < 4 || v > hi - 4) return WOOD_L;
        if (nn.z < .5 && std::abs((u - 12) * 17 / 22 + 4 - v) < 2) return WOOD_L;
        return mul(WOOD, wrap(fl(v), 6) == 0 ? 0.65 : 0.9);
    });
}

void drawSack(Model& m, int) {
    m.ell({23, 29, 8}, {11, 9, 10}, speckle({198, 172, 124}, 4));
    m.prism({23, 28, 16}, 4, 3.5, 7, 1.5, flat({212, 188, 140}), 8);
    m.prism({23, 28, 17}, 4.6, 4.1, 2, 1, flat(WOOD_D), 8);
}

void drawAnvil(Model& m, int) {
    m.prism({24, 29, 0}, 11, 9, 9, 0.95, woodTex(WOOD, true), 12);
    m.box(18, 25, 9, 30, 33, 14, flat(IRON_D));
    m.box(11, 22, 14, 34, 36, 20, flat(IRON));
    m.ell({35, 29, 17.5}, {8, 4, 2.6}, flat(IRON));
}

void drawTableFeast(Model& m, int) {
    m.shadow = false;
    m.prism({17, 23, 0}, 9, 7, 1.5, 1.1, flat({226, 226, 220}), 14);
    m.ell({17, 23, 3}, {6, 4.4, 4}, speckle({200, 138, 72}, 3));
    m.prism({33, 21, 0}, 4, 3.6, 8, 1, woodTex(WOOD, true), 10);
    m.prism({33, 21, 8}, 3.8, 3.4, 2, 0.8, flat({246, 240, 220}), 10);
    m.ell({30, 33, 2}, {3, 3, 3}, flat({196, 52, 48}));
}

void drawTableScrolls(Model& m, int) {
    m.shadow = false;
    m.box(9, 17, 0, 27, 33, 1.5, [](V p, V) { return wrap(fl(p.y), 4) == 0 && p.x > 12 && p.x < 24 ? Col{120, 96, 72} : PAPER; });
    m.rod({30, 18, 2}, {38, 28, 2}, 2.2, flat(PAPER));
    m.prism({32, 34, 0}, 3, 3, 4, 0.8, flat({44, 48, 78}), 8);
    m.rod({32, 34, 4}, {36, 34, 14}, 0.9, flat({244, 244, 240}));
}

void drawBookshelf(Model& m, int) {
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
}

void drawBanner(Model& m, Col c) {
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
}

void drawWeaponRack(Model& m, int) {
    m.box(6, 24, 0, 10, 32, 30, woodTex(WOOD_D, true));
    m.box(38, 24, 0, 42, 32, 30, woodTex(WOOD_D, true));
    m.box(6, 26, 8, 42, 30, 12, woodTex(WOOD)); m.box(6, 26, 24, 42, 30, 28, woodTex(WOOD));
    for (double x : {15.0, 24.0, 33.0}) {
        m.box(x - 1.5, 31, 4, x + 1.5, 32.5, 27, flat({206, 214, 226}));
        m.box(x - 4, 30.5, 27, x + 4, 33, 29.5, flat(GOLD));
        m.box(x - 1, 31, 29, x + 1, 33, 36, flat(WOOD_D));
    }
}

void drawBones(Model& m, int) {
    const Col b{226, 218, 196};
    m.rod({10, 24, 2}, {34, 36, 2}, 1.7, flat(b)); m.rod({12, 37, 2}, {36, 26, 2}, 1.7, flat(b));
    for (V p : {V{10, 24, 2}, V{34, 36, 2}, V{12, 37, 2}, V{36, 26, 2}}) m.ell(p, {2.8, 2.8, 2.6}, flat(b));
    m.ell({23, 26, 7}, {7, 6, 6.4}, [b](V p, V nn) {
        return nn.y > 0.2 && std::abs(std::abs(p.x - 23) - 2.8) < 1.6 && p.z > 5 && p.z < 9 ? INK : b;
    });
}

// Drawn flat on the ground, so it is an image instead of a model.
void drawCrackedRune() {
    QImage img = blank();
    for (int y = 0; y < T; ++y) for (int x = 0; x < T; ++x) {
        const double d = std::hypot(x - 23.5, y - 23.5), a = std::atan2(y - 23.5, x - 23.5);
        if (hash(x / 5, y / 5, 9) < 40) continue;
        if (std::abs(d - 20) < 1 || std::abs(d - 15) < 0.7) put(img, x, y, {110, 206, 238, 230});
        else if (d < 15 && std::abs(d * std::cos(std::fmod(a + 4 * PI, 2 * PI / 7) - PI / 7) - 9) < 0.9) put(img, x, y, {240, 202, 96, 230});
    }
    const QString name = QStringLiteral("cracked_rune");
    emitImage(TileIds::objectId(name), 0, img, 0, 0, name);
}

void drawFlowerBed(Model& m, int) {
    m.shadow = false;
    const Col cs[5] = {{246, 214, 80}, {236, 130, 172}, {250, 248, 240}, {170, 120, 226}, {240, 120, 70}};
    for (int i = 0; i < 11; ++i) {
        const double x = 7 + (i * 13) % 35, y = 12 + (i * 9) % 31, h = 6 + i % 4;
        m.rod({x, y, 0}, {x, y, h}, 0.8, flat({58, 120, 50}));
        m.ell({x + 2, y, 2}, {2.4, 1.4, 1.4}, flat(LEAF));
        m.ell({x, y, h + 1}, {2.6, 2.4, 1.9}, flat(cs[i % 5]));
        m.ell({x, y + 1, h + 2.4}, {0.9, 0.9, 0.9}, flat({250, 236, 150}));
    }
}

void drawPottedPlant(Model& m, int) {
    m.prism({24, 28, 0}, 7, 6, 12, 1.3, flat({184, 98, 62}), 12);
    m.prism({24, 28, 11}, 10, 8.6, 3, 1, flat({206, 118, 78}), 12);
    for (int i = 0; i < 11; ++i) {
        const double a = i * 0.571 * 1.0, r = 11 + i % 3 * 2;
        for (int j = 0; j <= 8; ++j) {
            const double s = j / 8.0;
            m.ell({24 + r * s * std::cos(a), 28 + r * 0.8 * s * std::sin(a), 14 + 17 * s - 11 * s * s * s}, {2.3 - s, 2.3 - s, 1.8 - s * .6}, flat(i % 2 ? LEAF : mul(LEAF, 1.22)));
        }
    }
}

void drawCandelabra(Model& m, int f) {
    m.prism({24, 27, 0}, 6, 5, 3, 0.6, flat(GOLD), 10);
    m.rod({24, 27, 2}, {24, 27, 16}, 1.3, flat(GOLD));
    m.rod({14, 27, 13}, {34, 27, 13}, 1.2, flat(GOLD));
    for (int i = -1; i <= 1; ++i) {
        const double z = i ? 13 : 16;
        m.prism({24.0 + i * 10, 27, z}, 1.8, 1.8, 7, 1, flat({248, 240, 216}), 8);
        flame(m, {24.0 + i * 10, 27, z + 7}, 1.3, f + i + 1);
    }
}

void drawBrazier(Model& m, int f) {
    for (int i = 0; i < 3; ++i) { const double a = i * 2.09 + 0.5; m.rod({24 + 9 * std::cos(a), 28 + 8 * std::sin(a), 0}, {24 + 5 * std::cos(a), 28 + 4 * std::sin(a), 16}, 1.5, flat(IRON_D)); }
    m.prism({24, 28, 14}, 7, 6, 7, 1.6, flat(IRON_D), 12);
    m.prism({24, 28, 20}, 11.6, 10, 2, 1, flat({176, 132, 62}), 12);
    m.prism({24, 28, 21.5}, 9.5, 8, 1, 1, flat(glow(214, 80, 28)), 12);
    flame(m, {24, 28, 22}, 3.8, f); flame(m, {19, 29, 22}, 2.2, f + 1); flame(m, {29, 29, 22}, 2.2, f + 3);
}

void drawPaperLantern(Model& m, int f) {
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
}

void drawWaterJar(Model& m, int) {
    const Tex ceramic = [](V p, V nn) {
        if (nn.z > 0.5) return Col{58, 128, 184};
        return mul({132, 102, 74}, (p.z > 15 && p.z < 18) ? 0.78 : 1.0);
    };
    m.prism({24, 28, 0}, 12.5, 11, 13, 1.15, ceramic, 14);
    m.prism({24, 28, 13}, 14.3, 12.6, 6, 0.9, ceramic, 14);
    m.prism({24, 28, 18}, 11.4, 10, 1.4, 1.0, flat({78, 168, 216}), 14);
    m.rod({19, 28, 20}, {33, 25, 24}, 1.0, flat(WOOD_L));
    m.ell({19, 28, 20}, {2.8, 2.4, 2.0}, flat(WOOD));
}

void drawWineJar(Model& m, int) {
    const Tex clay = [](V p, V nn) {
        if (nn.y > 0.5 && std::abs(p.x - 24) < 3.6 && p.z > 7 && p.z < 17) return Col{196, 44, 44};
        if (nn.z > 0.5) return Col{192, 62, 52};
        return mul({144, 82, 52}, wrap(fl(p.z), 6) == 0 ? 0.82 : 1.0);
    };
    m.prism({24, 28, 0}, 10, 9, 12, 1.18, clay, 14);
    m.prism({24, 28, 12}, 11.8, 10.6, 7, 0.72, clay, 14);
    m.prism({24, 28, 19}, 8.6, 7.6, 3.2, 0.95, flat({204, 48, 44}), 14);
    m.prism({24, 28, 18.5}, 9.0, 8.0, 1.2, 1.0, flat({212, 188, 128}), 14);
}

void drawIncenseBurner(Model& m, int f) {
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
}

void drawHerbCabinet(Model& m, int) {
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
}

void drawRoastFeast(Model& m, int) {
    m.shadow = false;
    m.prism({22, 24, 0}, 12, 9.5, 1.6, 1.12, flat({238, 236, 228}), 14);
    m.ell({21, 24, 4.5}, {7.8, 5.4, 4.4}, speckle({196, 108, 42}, 15, 0.22));
    m.ell({15, 26, 3.2}, {3.2, 2.2, 2.2}, flat({176, 86, 34}));
    m.ell({28, 22, 3.2}, {2.8, 2.0, 2.0}, flat({176, 86, 34}));
    m.prism({36, 29, 0}, 3.6, 3.4, 4.6, 0.9, flat({228, 228, 220}), 10);
    m.rod({30, 32, 1.2}, {41, 34, 1.2}, 0.6, flat(WOOD_D));
}

void drawStoneBench(Model& m, int) {
    m.box(8, 22, 0, 14, 34, 9, blockTex(STONE_D, 6, 9));
    m.box(34, 22, 0, 40, 34, 9, blockTex(STONE_D, 6, 9));
    m.box(4, 20, 9, 44, 36, 14, blockTex({168, 164, 156}, 10, 5));
}

void drawWagon(Model& m, int) {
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
}

void drawSaltLamp(Model& m, int f) {
    const double pulse = 0.9 + 0.1 * std::sin(f * PI / 2);
    m.prism({24, 28, 0}, 6, 5.2, 5, 0.85, flat(STONE_D), 8);
    m.rod({24, 28, 4}, {24, 28, 44}, 2.0, flat(WOOD_D));
    m.box(18, 22, 42, 30, 34, 44, flat(IRON_D));
    m.ell({24, 28, 49}, {4.8, 4.5, 5.4}, flat(glow(int(255 * pulse), int(214 * pulse), int(124 * pulse))));
    m.box(18, 22, 53, 30, 34, 55, flat(IRON_D));
}

void drawAnchorPost(Model& m, int) {
    m.prism({20, 28, 0}, 6, 5.5, 22, 0.92, woodTex(WOOD_D, true), 10);
    m.prism({20, 28, 13}, 6.8, 6.2, 3, 1.0, flat({188, 162, 112}), 10);
    m.rod({30, 30, 4}, {30, 26, 22}, 1.5, flat(IRON_D));
    m.rod({25, 26, 19}, {35, 26, 19}, 1.2, flat(IRON));
    m.ell({30, 30, 5}, {7.2, 2.2, 3.0}, flat(IRON_D));
}

void drawFishRack(Model& m, int) {
    m.rod({10, 28, 0}, {10, 28, 26}, 1.6, flat(WOOD));
    m.rod({38, 28, 0}, {38, 28, 26}, 1.6, flat(WOOD));
    m.rod({8, 28, 24}, {40, 28, 24}, 1.4, flat(WOOD_L));
    for (double x : {16.0, 24.0, 32.0}) {
        m.rod({x, 28, 24}, {x, 28, 18}, 0.5, flat(PAPER));
        m.ell({x, 28, 13}, {2.6, 1.2, 5.8}, flat({176, 196, 212}));
    }
}

void drawMoonLotus(Model& m, int f) {
    const double pulse = 0.85 + 0.15 * std::sin(f * PI / 2);
    m.ell({24, 28, 2}, {15, 12, 1.6}, flat({56, 118, 108}));
    for (int i = 0; i < 6; ++i) {
        const double a = i * (2 * PI / 6) + f * 0.08;
        m.ell({24 + 8 * std::cos(a), 28 + 6.5 * std::sin(a), 6}, {5.2, 3.6, 4.0},
              flat(glow(int(176 * pulse), int(224 * pulse), int(252 * pulse))));
    }
    m.ell({24, 28, 9}, {4.2, 3.8, 3.4}, flat(glow(244, 250, 255)));
}

void drawKnightStatue(Model& m, int) {
    m.box(10, 16, 0, 38, 40, 10, blockTex(STONE_D, 14, 5));
    m.prism({24, 28, 10}, 7.8, 6.4, 26, 0.86, speckle(STONE, 12), 10);
    m.ell({24, 28, 41}, {5.8, 5.4, 6.2}, speckle(STONE, 14));
    m.prism({24, 28, 46}, 6.2, 5.6, 4, 0.4, flat(STONE_D), 8);
    m.rod({24, 34, 10}, {24, 34, 34}, 1.3, flat({188, 190, 196}));
    m.rod({19, 34, 29}, {29, 34, 29}, 1.2, flat(GOLD));
}

void drawJoustDummy(Model& m, int) {
    m.prism({24, 28, 0}, 5.5, 5, 4, 0.8, flat(WOOD_D), 8);
    m.rod({24, 28, 3}, {24, 28, 34}, 2.0, flat(WOOD));
    m.rod({10, 28, 25}, {38, 28, 25}, 1.6, flat(WOOD));
    m.prism({24, 28, 14}, 7.4, 6.2, 16, 0.9, speckle({214, 186, 124}, 9), 10);
    m.ell({13, 30, 24}, {4.8, 1.5, 5.2}, flat({168, 48, 48}));
    m.ell({24, 28, 34}, {4.6, 4.4, 4.6}, flat({224, 198, 142}));
}

void drawForgeHearth(Model& m, int f) {
    m.box(6, 14, 0, 42, 38, 18, blockTex(STONE_D, 12, 6));
    m.box(10, 18, 17, 38, 34, 20, flat(glow(214, 72, 24)));
    m.box(8, 12, 18, 18, 22, 36, blockTex(STONE_D, 10, 6));
    flame(m, {26, 26, 20}, 3.6, f);
    flame(m, {20, 27, 20}, 2.4, f + 1);
    flame(m, {32, 27, 20}, 2.2, f + 2);
}

void drawGlowMushroom(Model& m, int) {
    m.shadow = false;
    const double sh[][4] = {{17, 26, 13, 7}, {28, 22, 18, 9}, {30, 34, 11, 6}, {18, 34, 9, 5}};
    for (auto& s : sh) {
        m.rod({s[0], s[1], 0}, {s[0], s[1], s[2]}, 1.8, flat({188, 204, 188}));
        m.ell({s[0], s[1], s[2] + 1}, {s[3], s[3] * 0.85, s[3] * 0.56}, flat(glow(78, 232, 168)));
    }
}

void drawStalagmite(Model& m, int) {
    const double sp[][4] = {{18, 26, 28, 7}, {28, 24, 34, 8}, {24, 34, 18, 6}};
    for (auto& s : sp) {
        m.prism({s[0], s[1], 0}, s[3], s[3] * 0.85, s[2], 0.12, speckle({118, 116, 128}, 16, 0.2), 7);
    }
}

void drawAstralOrrery(Model& m, int f) {
    const double ang = f * PI / 4;
    m.prism({24, 28, 0}, 9, 7.6, 5, 0.8, flat(mul(GOLD, 0.72)), 10);
    m.rod({24, 28, 5}, {24, 28, 20}, 1.8, flat(GOLD));
    for (int i = 0; i < 16; ++i) {
        const double a = i * (2 * PI / 16) + ang;
        m.ell({24 + 12 * std::cos(a), 28 + 10 * std::sin(a), 26}, {1.6, 1.6, 1.6}, flat(GOLD));
        m.ell({24 + 9 * std::cos(a), 28 + 3 * std::sin(a), 26 + 9 * std::sin(a)}, {1.3, 1.3, 1.3}, flat(GOLD));
    }
    m.ell({24, 28, 26}, {4.6, 4.6, 4.6}, flat(glow(120, 214, 255)));
}

void drawCoralCluster(Model& m, int) {
    const Col cr{222, 86, 108}, tip{255, 168, 178};
    for (int i = 0; i < 6; ++i) {
        const double a = i * 1.047 + 0.3, h = 14 + (i % 3) * 6;
        m.rod({24, 28, 0}, {24 + 10 * std::cos(a), 28 + 8 * std::sin(a), h}, 2.4, flat(cr));
        m.ell({24 + 10 * std::cos(a), 28 + 8 * std::sin(a), h + 1}, {2.8, 2.5, 2.5}, flat(i % 2 ? glow(106, 232, 224) : tip));
    }
}

void drawAbyssalObelisk(Model& m, int f) {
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
}

void drawInnBanner(Model& m, int f) {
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
}

void drawShopPlaque(Model& m, int) {
    m.rod({11, 28, 0}, {11, 28, 28}, 1.8, flat({154, 44, 40}));
    m.rod({37, 28, 0}, {37, 28, 28}, 1.8, flat({154, 44, 40}));
    m.box(6, 26, 20, 42, 31, 34, [](V p, V nn) {
        if (nn.y > 0.5) {
            if (p.x < 8.5 || p.x > 39.5 || p.z < 22 || p.z > 32) return GOLD;
            if (std::abs(p.z - 27) < 1.2 && (wrap(fl(p.x), 8) > 1 && wrap(fl(p.x), 8) < 6) && p.x > 11 && p.x < 37) return GOLD;
        }
        return Col{38, 28, 24};
    });
}

void drawStoneLion(Model& m, int) {
    m.box(12, 16, 0, 36, 40, 8, blockTex({164, 160, 152}, 12, 4));
    m.ell({24, 26, 15}, {8.2, 9.2, 8.2}, speckle({192, 188, 178}, 27, 0.14));
    m.ell({24, 30, 25}, {7.8, 7.2, 7.6}, speckle({206, 202, 192}, 29, 0.16));
    m.ell({24, 35.5, 24}, {4.4, 3.2, 3.4}, flat({178, 174, 164}));
    m.ell({20, 36.2, 27}, {1.3, 1.0, 1.3}, flat({68, 60, 56}));
    m.ell({28, 36.2, 27}, {1.3, 1.0, 1.3}, flat({68, 60, 56}));
    for (double x : {18.5, 29.5}) m.ell({x, 34, 11}, {3.0, 3.6, 3.4}, flat({198, 194, 184}));
}

struct ObjectPainter {
    const char* name;
    void (*draw)(Model& m, int frame); // null for the rune, which is not a model
};

// In the order of TileIds::objects, which also holds the height and the number of frames.
constexpr ObjectPainter painters[] = {
    {"barrel", drawBarrel},
    {"crate", drawCrate},
    {"sack", drawSack},
    {"anvil", drawAnvil},
    {"table_feast", drawTableFeast},
    {"table_scrolls", drawTableScrolls},
    {"bookshelf", drawBookshelf},
    {"banner_red", [](Model& m, int) { drawBanner(m, {180, 44, 48}); }},
    {"banner_blue", [](Model& m, int) { drawBanner(m, {52, 92, 172}); }},
    {"weapon_rack", drawWeaponRack},
    {"bones", drawBones},
    {"cracked_rune", nullptr},
    {"flower_bed", drawFlowerBed},
    {"potted_plant", drawPottedPlant},
    {"candelabra", drawCandelabra},
    {"brazier", drawBrazier},
    {"paper_lantern", drawPaperLantern},
    {"water_jar", drawWaterJar},
    {"wine_jar", drawWineJar},
    {"incense_burner", drawIncenseBurner},
    {"herb_cabinet", drawHerbCabinet},
    {"roast_feast", drawRoastFeast},
    {"stone_bench", drawStoneBench},
    {"wagon", drawWagon},
    {"salt_lamp", drawSaltLamp},
    {"anchor_post", drawAnchorPost},
    {"fish_rack", drawFishRack},
    {"moon_lotus", drawMoonLotus},
    {"knight_statue", drawKnightStatue},
    {"joust_dummy", drawJoustDummy},
    {"forge_hearth", drawForgeHearth},
    {"glow_mushroom", drawGlowMushroom},
    {"stalagmite", drawStalagmite},
    {"astral_orrery", drawAstralOrrery},
    {"coral_cluster", drawCoralCluster},
    {"abyssal_obelisk", drawAbyssalObelisk},
    {"inn_banner", drawInnBanner},
    {"shop_plaque", drawShopPlaque},
    {"stone_lion", drawStoneLion},
};

constexpr bool sameName(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

constexpr bool matchesObjects() {
    if (std::size(painters) != std::size(TileIds::objects)) return false;
    for (std::size_t i = 0; i < std::size(painters); ++i) {
        if (!sameName(painters[i].name, TileIds::objects[i].name)) return false;
    }
    return true;
}
static_assert(matchesObjects(), "Every object in TileIds::objects needs a painter, in the same order");

} // namespace

void makeObjects() {
    for (std::size_t i = 0; i < std::size(painters); ++i) {
        if (!painters[i].draw) {
            drawCrackedRune();
            continue;
        }
        const QString name = QString::fromLatin1(painters[i].name);
        for (int frame = 0; frame < (TileIds::objects[i].animated ? 4 : 1); ++frame) {
            Model m;
            painters[i].draw(m, frame);
            render(TileIds::ObjectBase + int(i), frame, m, name);
        }
    }
}

} // namespace tilegen
