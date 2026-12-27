#include "model.h"

namespace tilegen {

namespace {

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

} // namespace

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

} // namespace tilegen
