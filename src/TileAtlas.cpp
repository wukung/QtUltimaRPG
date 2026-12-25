#include "TileAtlas.h"
#include <QHash>
#include <QImage>
#include <algorithm>

namespace {

constexpr int T = TileAtlas::TILE_SIZE;
constexpr int S = TileAtlas::SPRITE_SIZE;
constexpr int P = TileAtlas::PORTRAIT_SIZE;
constexpr int C = TileAtlas::COMMAND_ICON_SIZE;
constexpr int I = TileAtlas::ITEM_ICON_SIZE;
constexpr int N = 16; // Ultima VI native tile resolution

inline int hash2D(int x, int y, int seed = 1337) {
    unsigned int h = static_cast<unsigned int>(x * 374761393 + y * 668265263 + seed * 1442695041);
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<int>((h ^ (h >> 16)) & 0xFFu);
}

inline QRgb rgb(int r, int g, int b, int a = 255) {
    return qRgba(r, g, b, a);
}

// VGA-like palette inspired by Ultima VI's oblique world, drawn as original pixels.
namespace Pal {
const QRgb Clear = rgb(0, 0, 0, 0);
const QRgb Ink = rgb(16, 12, 8);
const QRgb Grass0 = rgb(28, 84, 20);
const QRgb Grass1 = rgb(40, 112, 28);
const QRgb Grass2 = rgb(56, 140, 36);
const QRgb Grass3 = rgb(76, 164, 48);
const QRgb Grass4 = rgb(104, 188, 64);
const QRgb FlowerW = rgb(244, 244, 232);
const QRgb FlowerP = rgb(232, 148, 176);
const QRgb FlowerY = rgb(236, 212, 72);
const QRgb Dirt0 = rgb(92, 64, 36);
const QRgb Dirt1 = rgb(128, 92, 52);
const QRgb Dirt2 = rgb(160, 120, 72);
const QRgb Dirt3 = rgb(188, 148, 92);
const QRgb Sand0 = rgb(176, 148, 88);
const QRgb Sand1 = rgb(204, 176, 112);
const QRgb Sand2 = rgb(224, 200, 140);
const QRgb Sand3 = rgb(240, 220, 168);
const QRgb Water0 = rgb(12, 40, 96);
const QRgb Water1 = rgb(20, 64, 140);
const QRgb Water2 = rgb(28, 92, 176);
const QRgb Water3 = rgb(56, 140, 212);
const QRgb Water4 = rgb(120, 196, 236);
const QRgb Foam = rgb(220, 236, 244);
const QRgb Wood0 = rgb(56, 32, 16);
const QRgb Wood1 = rgb(88, 52, 24);
const QRgb Wood2 = rgb(120, 76, 36);
const QRgb Wood3 = rgb(152, 104, 52);
const QRgb Wood4 = rgb(184, 136, 76);
const QRgb Stone0 = rgb(48, 44, 40);
const QRgb Stone1 = rgb(80, 76, 68);
const QRgb Stone2 = rgb(112, 104, 92);
const QRgb Stone3 = rgb(144, 136, 120);
const QRgb Stone4 = rgb(176, 168, 152);
const QRgb Mortar = rgb(64, 56, 48);
const QRgb Brick0 = rgb(96, 24, 16);
const QRgb Brick1 = rgb(148, 36, 24);
const QRgb Brick2 = rgb(188, 52, 32);
const QRgb Brick3 = rgb(220, 80, 48);
const QRgb BrickM = rgb(196, 176, 148);
const QRgb Roof0 = rgb(88, 20, 16);
const QRgb Roof1 = rgb(140, 32, 24);
const QRgb Roof2 = rgb(180, 48, 32);
const QRgb Roof3 = rgb(212, 76, 48);
const QRgb BlueR0 = rgb(20, 36, 88);
const QRgb BlueR1 = rgb(32, 60, 128);
const QRgb BlueR2 = rgb(48, 88, 168);
const QRgb BlueR3 = rgb(80, 124, 200);
const QRgb Leaf0 = rgb(16, 56, 16);
const QRgb Leaf1 = rgb(24, 84, 24);
const QRgb Leaf2 = rgb(36, 116, 32);
const QRgb Leaf3 = rgb(56, 148, 44);
const QRgb Leaf4 = rgb(88, 176, 56);
const QRgb Pine0 = rgb(12, 44, 24);
const QRgb Pine1 = rgb(20, 72, 36);
const QRgb Pine2 = rgb(32, 104, 48);
const QRgb Pine3 = rgb(52, 136, 64);
const QRgb Skin = rgb(232, 192, 144);
const QRgb SkinD = rgb(196, 148, 104);
const QRgb SkinL = rgb(244, 216, 176);
const QRgb HairBr = rgb(88, 52, 24);
const QRgb HairBk = rgb(32, 24, 20);
const QRgb HairRd = rgb(148, 40, 36);
const QRgb HairBl = rgb(48, 72, 132);
const QRgb HairGy = rgb(196, 192, 184);
const QRgb Gold = rgb(228, 188, 64);
const QRgb GoldD = rgb(156, 112, 28);
const QRgb Iron = rgb(148, 156, 168);
const QRgb IronD = rgb(72, 76, 88);
const QRgb Blood = rgb(176, 28, 32);
const QRgb ClothB = rgb(36, 84, 168);
const QRgb ClothR = rgb(168, 36, 40);
const QRgb ClothG = rgb(40, 120, 56);
const QRgb ClothW = rgb(220, 228, 236);
const QRgb Parchment = rgb(236, 220, 176);
const QRgb FrameD = rgb(72, 44, 16);
const QRgb FrameG = rgb(196, 148, 52);
const QRgb Lava0 = rgb(88, 16, 8);
const QRgb Lava1 = rgb(168, 36, 12);
const QRgb Lava2 = rgb(220, 84, 16);
const QRgb Lava3 = rgb(248, 176, 40);
const QRgb Lava4 = rgb(255, 232, 120);
const QRgb Magic = rgb(96, 196, 236);
const QRgb MagicD = rgb(36, 88, 148);
}

struct Canvas {
    QImage img;
    int w = 0;
    int h = 0;

    explicit Canvas(int size, bool transparent = false)
        : img(size, size, QImage::Format_ARGB32), w(size), h(size) {
        img.fill(transparent ? Pal::Clear : Pal::Ink);
    }

    Canvas(int ww, int hh, bool transparent = false)
        : img(ww, hh, QImage::Format_ARGB32), w(ww), h(hh) {
        img.fill(transparent ? Pal::Clear : Pal::Ink);
    }

    void set(int x, int y, QRgb c) {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        img.setPixel(x, y, c);
    }

    QRgb get(int x, int y) const {
        if (x < 0 || y < 0 || x >= w || y >= h) return Pal::Clear;
        return img.pixel(x, y);
    }

    void fill(QRgb c) { img.fill(c); }

    void rect(int x, int y, int rw, int rh, QRgb c) {
        for (int yy = y; yy < y + rh; ++yy)
            for (int xx = x; xx < x + rw; ++xx)
                set(xx, yy, c);
    }

    void hline(int x0, int x1, int y, QRgb c) {
        if (x0 > x1) std::swap(x0, x1);
        for (int x = x0; x <= x1; ++x) set(x, y, c);
    }

    void vline(int x, int y0, int y1, QRgb c) {
        if (y0 > y1) std::swap(y0, y1);
        for (int y = y0; y <= y1; ++y) set(x, y, c);
    }

    void box(int x, int y, int rw, int rh, QRgb c) {
        hline(x, x + rw - 1, y, c);
        hline(x, x + rw - 1, y + rh - 1, c);
        vline(x, y, y + rh - 1, c);
        vline(x + rw - 1, y, y + rh - 1, c);
    }

    void blit(const char* const* rows, int ox, int oy, const QHash<char, QRgb>& pal) {
        for (int y = 0; rows[y]; ++y) {
            const char* row = rows[y];
            for (int x = 0; row[x]; ++x) {
                const char ch = row[x];
                if (ch == '.' || ch == ' ') continue;
                auto it = pal.constFind(ch);
                if (it != pal.constEnd()) set(ox + x, oy + y, *it);
            }
        }
    }
};

QPixmap scaleNearest(const QImage& src, int outW, int outH) {
    QImage out(outW, outH, QImage::Format_ARGB32);
    for (int y = 0; y < outH; ++y) {
        const int sy = y * src.height() / outH;
        for (int x = 0; x < outW; ++x) {
            const int sx = x * src.width() / outW;
            out.setPixel(x, y, src.pixel(sx, sy));
        }
    }
    return QPixmap::fromImage(out);
}

QPixmap finishTile(const Canvas& c) { return scaleNearest(c.img, T, T); }
QPixmap finishSprite(const Canvas& c) { return scaleNearest(c.img, S, S); }
QPixmap finishPortrait(const Canvas& c) { return scaleNearest(c.img, P, P); }
QPixmap finishCommand(const Canvas& c) { return scaleNearest(c.img, C, C); }
QPixmap finishItem(const Canvas& c) { return scaleNearest(c.img, I, I); }

void ditherFill(Canvas& c, QRgb a, QRgb b, int seed, int density = 90) {
    for (int y = 0; y < c.h; ++y) {
        for (int x = 0; x < c.w; ++x) {
            c.set(x, y, (hash2D(x, y, seed) < density) ? a : b);
        }
    }
}

void drawGrass(Canvas& c, bool tall, int frame) {
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            const int n = hash2D(x, y, 11);
            QRgb col = Pal::Grass2;
            if (n < 40) col = Pal::Grass1;
            else if (n > 210) col = Pal::Grass3;
            if (((x * 3 + y * 5) & 7) == 0 && n > 160) col = Pal::Grass0;
            if (tall) {
                const int sway = (frame & 1) ? 1 : 0;
                if (((x + sway) % 3) == 0 && (y % 2) == 0) col = (n & 1) ? Pal::Grass4 : Pal::Grass1;
            }
            c.set(x, y, col);
        }
    }
    // Static meadow flowers — must not blink across frames.
    c.set(3, 5, Pal::FlowerW);
    c.set(4, 5, Pal::FlowerY);
    c.set(3, 6, Pal::FlowerW);
    c.set(11, 10, Pal::FlowerP);
    c.set(12, 10, Pal::FlowerW);
    c.set(8, 13, Pal::FlowerW);
    if (tall) {
        c.set(6, 3, Pal::Grass4);
        c.set(9, 7, Pal::Grass0);
        c.set(2, 12, Pal::Grass4);
    }
}

void drawPath(Canvas& c) {
    ditherFill(c, Pal::Dirt2, Pal::Dirt1, 41, 170);
    for (int i = 0; i < 18; ++i) {
        const int x = hash2D(i, 2, 55) % N;
        const int y = hash2D(i, 5, 66) % N;
        c.set(x, y, (i & 1) ? Pal::Dirt3 : Pal::Dirt0);
        if (i % 3 == 0) c.set((x + 1) % N, y, Pal::Dirt3);
    }
}

void drawSand(Canvas& c) {
    ditherFill(c, Pal::Sand1, Pal::Sand2, 77, 160);
    for (int y = 2; y < N; y += 4) {
        for (int x = (y / 4) & 1; x < N; x += 3) {
            c.set(x, y, Pal::Sand0);
            c.set((x + 1) % N, y, Pal::Sand3);
        }
    }
}

void drawWoodFloor(Canvas& c) {
    for (int row = 0; row < 4; ++row) {
        const int y0 = row * 4;
        const QRgb base = (row & 1) ? Pal::Wood2 : Pal::Wood3;
        c.rect(0, y0, N, 4, base);
        c.hline(0, N - 1, y0, Pal::Wood4);
        c.hline(0, N - 1, y0 + 3, Pal::Wood0);
        const int joint = (row * 5 + 3) % 12 + 2;
        c.vline(joint, y0, y0 + 2, Pal::Wood0);
        c.set(joint + 1, y0 + 1, Pal::Wood1);
    }
}

void drawStoneFloor(Canvas& c, bool dark) {
    const QRgb mortar = dark ? rgb(18, 16, 22) : Pal::Mortar;
    const QRgb a = dark ? rgb(52, 50, 58) : Pal::Stone2;
    const QRgb b = dark ? rgb(42, 40, 48) : Pal::Stone1;
    const QRgb hi = dark ? rgb(78, 76, 88) : Pal::Stone4;
    c.fill(mortar);
    const int slabs[][4] = {
        {0, 0, 8, 5}, {8, 0, 8, 5},
        {0, 5, 5, 5}, {5, 5, 7, 5}, {12, 5, 4, 5},
        {0, 10, 9, 6}, {9, 10, 7, 6}
    };
    for (int i = 0; i < 7; ++i) {
        const int x = slabs[i][0], y = slabs[i][1], w = slabs[i][2], h = slabs[i][3];
        c.rect(x, y, w, h, (i & 1) ? a : b);
        c.hline(x, x + w - 1, y, hi);
        c.vline(x, y, y + h - 1, hi);
        c.hline(x, x + w - 1, y + h - 1, mortar);
        c.vline(x + w - 1, y, y + h - 1, mortar);
    }
    c.set(6, 7, dark ? rgb(28, 26, 32) : Pal::Stone0);
    c.set(7, 8, dark ? rgb(28, 26, 32) : Pal::Stone0);
}

void drawCobble(Canvas& c) {
    c.fill(Pal::Stone0);
    for (int row = 0; row < 4; ++row) {
        const int y = row * 4;
        const int off = (row & 1) ? 2 : 0;
        for (int col = -1; col < 5; ++col) {
            const int x = col * 4 + off;
            const int n = hash2D(col + 3, row + 2, 91);
            const QRgb base = (n < 80) ? Pal::Stone2 : (n < 160) ? Pal::Stone3 : Pal::Stone1;
            c.rect(x + 1, y + 1, 3, 3, base);
            c.set(x + 1, y + 1, Pal::Stone4);
            c.set(x + 3, y + 3, Pal::Stone0);
        }
    }
}

void drawWater(Canvas& c, bool deep, int frame) {
    const QRgb base = deep ? Pal::Water0 : Pal::Water1;
    const QRgb mid = deep ? Pal::Water1 : Pal::Water2;
    const QRgb crest = deep ? Pal::Water2 : Pal::Water3;
    const QRgb hi = deep ? Pal::Water3 : Pal::Water4;
    c.fill(base);
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            if (hash2D(x, y, deep ? 3 : 5) > 200) c.set(x, y, mid);
        }
    }
    for (int i = 0; i < 4; ++i) {
        const int y = (i * 4 + frame) % N;
        for (int x = 0; x < N; ++x) {
            const int wave = (x + frame * 2 + i * 3) & 7;
            if (wave == 0 || wave == 1) c.set(x, y, crest);
            if (wave == 1) c.set(x, (y + 1) % N, hi);
            if (wave == 4) c.set(x, y, base);
        }
    }
}

void drawLava(Canvas& c, int frame) {
    c.fill(Pal::Lava0);
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            const int n = hash2D(x, y, 19 + frame);
            if (n > 180) c.set(x, y, Pal::Lava1);
        }
    }
    for (int i = 0; i < 4; ++i) {
        const int y = (i * 4 + frame) % N;
        for (int x = 0; x < N; ++x) {
            const int wave = (x + frame + i) & 5;
            if (wave == 0) c.set(x, y, Pal::Lava2);
            if (wave == 1) c.set(x, y, Pal::Lava3);
            if (wave == 1 && (x & 3) == 0) c.set(x, (y + 1) % N, Pal::Lava4);
        }
    }
}

void drawObliqueWall(Canvas& c, QRgb top, QRgb topHi, QRgb front, QRgb frontHi, QRgb mortar, bool wood) {
    // 3/4 wall: a thick top seen from above, then the south face.
    c.rect(0, 0, N, 6, top);
    c.hline(0, N - 1, 0, topHi);
    c.hline(0, N - 1, 1, topHi);
    if (wood) {
        c.vline(4, 0, 5, mortar);
        c.vline(9, 0, 5, mortar);
        c.vline(14, 0, 5, mortar);
    } else {
        c.vline(5, 1, 4, mortar);
        c.vline(11, 1, 4, mortar);
        c.hline(0, N - 1, 3, mortar);
    }
    c.hline(0, N - 1, 5, topHi);
    c.hline(0, N - 1, 6, Pal::Ink);

    c.rect(0, 7, N, 8, front);
    if (wood) {
        c.vline(0, 7, 14, mortar);
        c.vline(5, 7, 14, mortar);
        c.vline(10, 7, 14, mortar);
        c.vline(15, 7, 14, mortar);
        c.hline(0, N - 1, 11, mortar);
        c.rect(11, 8, 3, 3, rgb(236, 204, 96));
        c.box(11, 8, 3, 3, Pal::Wood0);
        c.set(12, 9, rgb(255, 232, 140));
    } else {
        for (int row = 0; row < 4; ++row) {
            const int y = 7 + row * 2;
            c.hline(0, N - 1, y + 1, mortar);
            const int off = (row & 1) ? 3 : 0;
            for (int x = off; x < N; x += 6) {
                c.vline(x, y, y + 1, mortar);
                c.rect(qMin(N - 1, x + 1), y, 3, 1, frontHi);
            }
        }
    }
    c.hline(0, N - 1, 14, mortar);
    c.hline(0, N - 1, 15, Pal::Ink);
}

void drawRoof(Canvas& c, QRgb d, QRgb m, QRgb l, QRgb hi) {
    // Roof plane seen from the south: courses step darker toward the eave.
    c.fill(m);
    for (int row = 0; row < 5; ++row) {
        const int y = row * 2;
        const int off = (row & 1) ? 2 : 0;
        const QRgb course = (row < 2) ? l : m;
        c.hline(0, N - 1, y, (row == 0) ? hi : course);
        c.hline(0, N - 1, y + 1, d);
        for (int x = off; x < N; x += 4) {
            c.vline(x, y, y + 1, d);
            c.set(x + 1, y, (row < 2) ? hi : l);
        }
    }
    // Thick south eave: a lit lip, then the dark underside of the overhang.
    c.rect(0, 10, N, 6, d);
    c.hline(0, N - 1, 10, hi);
    c.hline(0, N - 1, 11, l);
    c.hline(0, N - 1, 12, m);
    c.rect(0, 13, N, 3, Pal::Ink);
    c.hline(0, N - 1, 13, d);
}

void drawTree(Canvas& c) {
    c.fill(Pal::Clear);
    // Trunk under a canopy wider than a person. Crown is lit, underside is shaded.
    c.rect(6, 12, 4, 4, Pal::Wood1);
    c.vline(6, 12, 15, Pal::Wood3);
    c.vline(9, 13, 15, Pal::Wood0);
    c.hline(5, 10, 15, Pal::Wood0);
    const int canopy[][3] = {
        {4, 0, 8}, {2, 1, 12}, {1, 2, 14}, {0, 3, 16}, {0, 4, 16},
        {0, 5, 16}, {0, 6, 16}, {1, 7, 14}, {1, 8, 14}, {2, 9, 12},
        {3, 10, 10}, {5, 11, 6}
    };
    for (const auto& row : canopy) {
        for (int x = row[0]; x < row[0] + row[2]; ++x) {
            QRgb col = Pal::Leaf2;
            if (row[1] <= 3) col = Pal::Leaf3;
            if (x < 8 && row[1] <= 6) col = Pal::Leaf4;
            if (x >= 9 && row[1] >= 6) col = Pal::Leaf1;
            if (x == row[0] || x == row[0] + row[2] - 1) col = Pal::Leaf0;
            if (row[1] >= 9) col = Pal::Leaf1;
            c.set(x, row[1], col);
        }
    }
    c.set(5, 2, Pal::Leaf4);
    c.set(6, 3, Pal::Leaf4);
    c.set(4, 4, Pal::Leaf3);
    c.set(7, 1, Pal::Leaf4);
}

void drawPine(Canvas& c) {
    c.fill(Pal::Clear);
    c.rect(7, 13, 2, 3, Pal::Wood1);
    c.set(7, 15, Pal::Wood0);
    for (int tier = 0; tier < 4; ++tier) {
        const int top = tier * 3;
        const int half = 2 + tier;
        for (int y = 0; y < 4; ++y) {
            const int w = 1 + (y * half) / 3;
            for (int x = 8 - w; x <= 7 + w; ++x) {
                QRgb col = (y == 0) ? Pal::Pine3 : (x < 8 ? Pal::Pine2 : Pal::Pine1);
                if (x == 8 - w || x == 7 + w) col = Pal::Pine0;
                c.set(x, top + y, col);
            }
        }
    }
}

void drawBush(Canvas& c) {
    c.fill(Pal::Clear);
    const int rows[][3] = {{5, 6, 6}, {3, 7, 10}, {2, 8, 12}, {3, 9, 10}, {4, 10, 8}, {6, 11, 4}};
    for (const auto& r : rows) {
        for (int x = r[0]; x < r[0] + r[2]; ++x) {
            QRgb col = Pal::Leaf2;
            if (r[1] <= 7) col = Pal::Leaf3;
            if (x == r[0] || x == r[0] + r[2] - 1) col = Pal::Leaf0;
            c.set(x, r[1], col);
        }
    }
    c.set(5, 8, Pal::Blood);
    c.set(10, 9, Pal::Blood);
    c.set(8, 7, Pal::Leaf4);
}

void drawMountain(Canvas& c) {
    c.fill(Pal::Clear);
    for (int y = 0; y < N; ++y) {
        const int half = y / 2 + 1;
        for (int x = 8 - half; x <= 7 + half; ++x) {
            if (x < 0 || x >= N) continue;
            QRgb col = (x < 8) ? Pal::Stone3 : Pal::Stone1;
            if (x == 8 - half || x == 7 + half) col = Pal::Stone0;
            if (y < 4) col = (x < 8) ? rgb(236, 236, 232) : rgb(188, 188, 184);
            c.set(x, y, col);
        }
    }
    c.set(7, 1, rgb(248, 248, 244));
    c.set(6, 5, Pal::Stone4);
    c.hline(4, 11, 15, Pal::Stone0);
}

void drawFence(Canvas& c) {
    c.fill(Pal::Clear);
    c.rect(0, 6, N, 2, Pal::Wood3);
    c.hline(0, N - 1, 6, Pal::Wood4);
    c.rect(0, 10, N, 2, Pal::Wood2);
    for (int x : {2, 7, 12}) {
        c.rect(x, 3, 2, 11, Pal::Wood1);
        c.set(x, 3, Pal::Wood4);
    }
}

void drawTable(Canvas& c) {
    c.fill(Pal::Clear);
    // Tabletop from above, a darker right edge, then the south apron and legs.
    c.rect(0, 2, 14, 6, Pal::Wood3);
    c.hline(0, 13, 2, Pal::Wood4);
    c.hline(1, 12, 4, Pal::Wood4);
    c.rect(14, 3, 2, 6, Pal::Wood1);
    c.rect(0, 8, 16, 3, Pal::Wood2);
    c.hline(0, 15, 8, Pal::Wood4);
    c.hline(0, 15, 10, Pal::Wood0);
    c.rect(1, 11, 2, 5, Pal::Wood1);
    c.rect(13, 11, 2, 5, Pal::Wood1);
    c.vline(1, 11, 15, Pal::Wood3);
    c.set(2, 15, Pal::Wood0);
    c.set(14, 15, Pal::Wood0);
}

void drawCounter(Canvas& c) {
    c.fill(Pal::Clear);
    c.rect(0, 2, N, 4, Pal::Wood4);
    c.hline(0, N - 1, 2, rgb(220, 176, 104));
    c.hline(0, N - 1, 5, Pal::Wood1);
    c.rect(0, 6, N, 7, Pal::Wood2);
    c.hline(0, N - 1, 6, Pal::Wood0);
    c.vline(0, 6, 12, Pal::Wood1);
    c.vline(15, 6, 12, Pal::Wood0);
    c.hline(0, N - 1, 12, Pal::Wood0);
    c.rect(1, 13, 2, 2, Pal::Wood1);
    c.rect(13, 13, 2, 2, Pal::Wood1);
}

void drawBridge(Canvas& c) {
    c.fill(Pal::Clear);
    c.rect(0, 3, N, 10, Pal::Wood2);
    for (int x = 0; x < N; x += 2) c.vline(x, 3, 12, Pal::Wood0);
    c.rect(0, 2, N, 2, Pal::Wood3);
    c.rect(0, 12, N, 2, Pal::Wood1);
    for (int x : {1, 7, 13}) {
        c.rect(x, 1, 2, 3, Pal::Wood1);
        c.rect(x, 12, 2, 3, Pal::Wood0);
    }
}

void drawPier(Canvas& c) {
    c.fill(Pal::Clear);
    c.rect(2, 0, 12, N, Pal::Wood2);
    for (int y = 0; y < N; y += 2) c.hline(2, 13, y, Pal::Wood0);
    c.rect(1, 0, 2, N, Pal::Wood1);
    c.rect(13, 0, 2, N, Pal::Wood1);
}

void drawCarpet(Canvas& c, bool red) {
    c.fill(Pal::Clear);
    const QRgb base = red ? rgb(140, 28, 32) : rgb(28, 52, 128);
    const QRgb trim = Pal::Gold;
    c.rect(1, 1, 14, 14, base);
    c.box(2, 2, 12, 12, trim);
    if (red) {
        c.set(7, 7, trim); c.set(8, 7, trim); c.set(7, 8, trim); c.set(8, 8, trim);
    } else {
        c.set(8, 7, Pal::Gold); c.set(7, 8, Pal::Parchment);
    }
}

void drawAltar(Canvas& c, int frame) {
    c.fill(Pal::Clear);
    c.rect(2, 4, 12, 10, rgb(72, 20, 32));
    c.box(2, 4, 12, 10, Pal::Gold);
    const QRgb glow = (frame & 1) ? rgb(255, 120, 160) : rgb(255, 196, 96);
    c.rect(6, 7, 4, 4, glow);
    c.set(7, 8, Pal::Parchment);
}

void drawDoor(Canvas& c, bool open) {
    c.fill(Pal::Clear);
    if (open) {
        c.rect(1, 1, 3, 14, Pal::Wood2);
        c.vline(2, 1, 14, Pal::Wood4);
        c.rect(1, 1, 14, 2, Pal::Wood0);
        return;
    }
    c.rect(2, 1, 12, 14, Pal::Wood2);
    c.box(2, 1, 12, 14, Pal::Wood0);
    c.vline(6, 2, 13, Pal::Wood1);
    c.vline(10, 2, 13, Pal::Wood1);
    c.hline(3, 12, 5, Pal::IronD);
    c.hline(3, 12, 10, Pal::IronD);
    c.set(11, 8, Pal::Gold);
}

void drawPortcullis(Canvas& c, bool open) {
    c.fill(Pal::Clear);
    if (open) {
        c.rect(0, 0, N, 2, Pal::IronD);
        return;
    }
    c.rect(0, 1, N, 2, Pal::IronD);
    c.rect(0, 7, N, 2, Pal::IronD);
    c.rect(0, 13, N, 2, Pal::IronD);
    for (int x = 1; x < N; x += 3) {
        c.vline(x, 0, 15, Pal::Iron);
        c.vline(x + 1, 0, 15, Pal::IronD);
    }
}

void drawChest(Canvas& c, bool open) {
    c.fill(Pal::Clear);
    if (open) {
        c.rect(3, 3, 10, 3, Pal::Wood3);
        c.hline(3, 12, 3, Pal::Wood4);
        c.rect(3, 7, 10, 7, Pal::Wood1);
        c.rect(4, 8, 8, 3, Pal::Ink);
        c.hline(3, 12, 7, Pal::Wood4);
        c.vline(3, 7, 13, Pal::GoldD);
        c.vline(12, 7, 13, Pal::GoldD);
        c.hline(3, 12, 13, Pal::Wood0);
        return;
    }
    // Lid seen from above, body face toward the south.
    c.rect(3, 5, 10, 3, Pal::Wood3);
    c.hline(3, 12, 5, Pal::Wood4);
    c.rect(3, 8, 10, 6, Pal::Wood2);
    c.hline(3, 12, 8, Pal::Wood4);
    c.box(3, 5, 10, 9, Pal::Wood0);
    c.hline(3, 12, 8, Pal::Gold);
    c.vline(4, 5, 13, Pal::GoldD);
    c.vline(11, 5, 13, Pal::GoldD);
    c.rect(7, 6, 2, 4, Pal::Gold);
    c.hline(3, 12, 13, Pal::Wood0);
}

void drawFlamePixels(Canvas& c, int cx, int cy, int frame) {
    const int sway = (frame & 1) ? 1 : 0;
    c.set(cx, cy - 3, Pal::Lava4);
    c.set(cx + sway, cy - 2, Pal::Lava3);
    c.set(cx - 1, cy - 1, Pal::Lava2);
    c.set(cx, cy - 1, Pal::Lava4);
    c.set(cx + 1, cy - 1, Pal::Lava3);
    c.set(cx, cy, Pal::Lava2);
    c.set(cx - 1 + sway, cy - 2, Pal::Lava2);
}

void drawTorch(Canvas& c, int frame) {
    c.fill(Pal::Clear);
    c.rect(7, 8, 2, 6, Pal::Wood2);
    c.rect(6, 7, 4, 2, Pal::IronD);
    drawFlamePixels(c, 8, 6, frame);
}

void drawCampfire(Canvas& c, int frame) {
    c.fill(Pal::Clear);
    for (int i = 0; i < 8; ++i) {
        const int x = 4 + (i % 4) * 2;
        const int y = (i < 4) ? 9 : 12;
        c.set(x, y, Pal::Stone2);
        c.set(x + 1, y, Pal::Stone1);
    }
    c.hline(5, 10, 11, Pal::Wood1);
    c.hline(6, 11, 10, Pal::Wood2);
    drawFlamePixels(c, 8, 8, frame);
    drawFlamePixels(c, 7, 9, frame + 1);
}

void drawBed(Canvas& c) {
    c.fill(Pal::Clear);
    // Headboard at the north, mattress top, wooden foot and legs facing south.
    c.rect(2, 0, 12, 3, Pal::Wood2);
    c.hline(2, 13, 0, Pal::Wood4);
    c.rect(2, 3, 12, 9, Pal::Wood1);
    c.rect(3, 3, 10, 3, Pal::Parchment);
    c.hline(3, 12, 3, rgb(248, 236, 204));
    c.rect(3, 6, 10, 5, rgb(156, 36, 40));
    c.hline(3, 12, 6, rgb(220, 196, 140));
    c.rect(13, 4, 1, 7, rgb(112, 24, 28));
    c.rect(2, 12, 12, 2, Pal::Wood2);
    c.hline(2, 13, 12, Pal::Wood4);
    c.hline(2, 13, 13, Pal::Wood0);
    c.rect(2, 14, 2, 2, Pal::Wood1);
    c.rect(12, 14, 2, 2, Pal::Wood1);
}

void drawSign(Canvas& c) {
    c.fill(Pal::Clear);
    c.rect(7, 8, 2, 7, Pal::Wood1);
    c.rect(2, 3, 12, 5, Pal::Wood3);
    c.box(2, 3, 12, 5, Pal::Wood0);
    c.hline(4, 11, 5, Pal::Wood0);
    c.hline(4, 9, 6, Pal::Wood0);
}

void drawBoat(Canvas& c, int frame) {
    c.fill(Pal::Clear);
    c.rect(2, 9, 12, 4, Pal::Wood2);
    c.hline(3, 12, 9, Pal::Wood4);
    c.hline(2, 13, 12, Pal::Wood0);
    c.vline(8, 2, 9, Pal::Wood1);
    const int billow = (frame & 1) ? 1 : 0;
    c.set(9, 3, Pal::Parchment);
    c.rect(9, 4, 3 + billow, 4, Pal::Parchment);
    c.set(9, 8, Pal::Parchment);
}

void drawLever(Canvas& c, bool on) {
    c.fill(Pal::Clear);
    c.rect(3, 10, 10, 4, Pal::Stone1);
    c.box(3, 10, 10, 4, Pal::Ink);
    if (on) {
        c.vline(11, 4, 11, Pal::Iron);
        c.set(11, 3, Pal::ClothG);
    } else {
        c.vline(4, 4, 11, Pal::Iron);
        c.set(4, 3, Pal::Blood);
    }
}

void drawMoonStatue(Canvas& c, bool lit, int frame) {
    c.fill(Pal::Clear);
    c.rect(3, 11, 10, 3, Pal::Stone2);
    c.rect(5, 5, 6, 6, Pal::Stone3);
    c.hline(5, 10, 5, Pal::Stone4);
    const QRgb orb = lit ? ((frame & 1) ? rgb(180, 244, 255) : Pal::Magic) : Pal::Stone1;
    c.rect(6, 2, 4, 3, orb);
    if (lit) {
        c.set(5, 3, Pal::Magic);
        c.set(10, 3, Pal::Magic);
    }
}

void drawPillar(Canvas& c, bool lit, int frame) {
    c.fill(Pal::Clear);
    c.rect(5, 1, 6, 13, Pal::Stone2);
    c.hline(5, 10, 1, Pal::Stone4);
    c.vline(5, 1, 13, Pal::Stone3);
    c.vline(10, 1, 13, Pal::Stone0);
    const QRgb rune = lit ? ((frame & 1) ? rgb(255, 236, 120) : Pal::Gold) : Pal::Stone0;
    c.set(7, 4, rune); c.set(8, 4, rune);
    c.set(7, 7, rune); c.set(8, 7, rune);
    c.set(7, 10, rune); c.set(8, 10, rune);
}

void drawMist(Canvas& c, int frame) {
    c.fill(Pal::Clear);
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            const int n = hash2D(x + frame * 2, y, 44);
            if (n > 90) {
                const int a = 70 + (n % 90);
                c.set(x, y, rgb(176, 208, 236, a));
            }
        }
    }
}

void drawPortal(Canvas& c, int frame) {
    c.fill(Pal::Clear);
    const int r = (frame & 1) ? 6 : 5;
    for (int y = 0; y < N; ++y) {
        for (int x = 0; x < N; ++x) {
            const int dx = x - 8, dy = y - 8;
            const int d2 = dx * dx + dy * dy;
            if (d2 <= r * r) c.set(x, y, (d2 < 6) ? rgb(236, 248, 255) : Pal::Magic);
            else if (d2 <= (r + 1) * (r + 1)) c.set(x, y, rgb(120, 72, 196, 180));
        }
    }
}

void drawStairs(Canvas& c, bool down) {
    c.fill(Pal::Clear);
    c.rect(1, 1, 14, 14, down ? Pal::Ink : Pal::Stone1);
    for (int i = 0; i < 6; ++i) {
        const int shade = down ? (140 - i * 18) : (70 + i * 22);
        c.rect(2, 2 + i * 2, 12, 2, rgb(shade, shade - 4, shade + 4));
        c.hline(2, 13, 2 + i * 2, rgb(qMin(255, shade + 28), qMin(255, shade + 20), qMin(255, shade + 24)));
    }
    c.box(1, 1, 14, 14, Pal::Stone3);
}

QHash<char, QRgb> spritePal(QRgb hair, QRgb tunic, QRgb trim, QRgb pants, QRgb cloak = Pal::Clear) {
    QHash<char, QRgb> pal;
    pal['H'] = hair;
    pal['S'] = Pal::Skin;
    pal['s'] = Pal::SkinD;
    pal['E'] = Pal::Ink;
    pal['T'] = tunic;
    pal['t'] = trim;
    pal['P'] = pants;
    pal['B'] = Pal::Wood0;
    pal['C'] = cloak;
    pal['W'] = Pal::Iron;
    pal['G'] = Pal::Gold;
    pal['O'] = Pal::Ink;
    pal['M'] = Pal::Magic;
    return pal;
}

void drawHumanoid(Canvas& c, int frame, const QHash<char, QRgb>& pal, bool female, bool hood) {
    c.fill(Pal::Clear);
    // 3/4 figure: crown of the head on top, face and chest toward the camera, feet at the tile bottom.
    static const char* male0[] = {
        "......HHHH......",
        ".....HHHHHH.....",
        ".....HSSSSH.....",
        ".....HSEESH.....",
        "......SSSS......",
        ".....tTTTTt.....",
        "....TTTTTTtT....",
        "....T.TTTT.T....",
        "....S.TttT.S....",
        "......TTTT......",
        "......TTTT......",
        "......T..T......",
        "......P..P......",
        "......P..P......",
        "......B..B......",
        nullptr
    };
    static const char* male1[] = {
        "................",
        "......HHHH......",
        ".....HHHHHH.....",
        ".....HSSSSH.....",
        ".....HSEESH.....",
        "......SSSS......",
        ".....tTTTTt.....",
        "....TTTTTTtT....",
        "....S.TttT.S....",
        "......TTTT......",
        "......TTTT......",
        ".....P....P.....",
        ".....P....P.....",
        ".....B....B.....",
        "................",
        nullptr
    };
    static const char* fem0[] = {
        ".....HHHHHH.....",
        "....HHHHHHHH....",
        "....HHSSSSHH....",
        "....HHSEESHH....",
        ".....HSSSSH.....",
        ".....tTTTTt.....",
        "....TTTTTTTT....",
        "....T.TTTT.T....",
        "....S.TttT.S....",
        ".....TTTTTT.....",
        ".....TTTTTT.....",
        ".....TT..TT.....",
        "......P..P......",
        "......P..P......",
        "......B..B......",
        nullptr
    };
    static const char* fem1[] = {
        "................",
        ".....HHHHHH.....",
        "....HHHHHHHH....",
        "....HHSSSSHH....",
        "....HHSEESHH....",
        ".....HSSSSH.....",
        ".....tTTTTt.....",
        "....TTTTTTTT....",
        "....S.TttT.S....",
        ".....TTTTTT.....",
        ".....TTTTTT.....",
        "....PP....PP....",
        "....PP....PP....",
        "....BB....BB....",
        "................",
        nullptr
    };
    static const char* hood0[] = {
        "......CCCC......",
        ".....CCCCCC.....",
        ".....CSSSSC.....",
        ".....CSEESC.....",
        "......SSSS......",
        ".....CTTTTC.....",
        "....CTTTTTTC....",
        "....C.TTTT.C....",
        "....S.TttT.S....",
        "......TTTT......",
        "......TTTT......",
        "......T..T......",
        "......P..P......",
        "......P..P......",
        "......B..B......",
        nullptr
    };
    const char* const* rows = hood ? hood0 : (female ? (frame & 1 ? fem1 : fem0) : (frame & 1 ? male1 : male0));
    c.blit(rows, 0, 0, pal);
    if (frame & 1) {
        // slight step: already encoded in male1/fem1
    }
}

void drawSword(Canvas& c, int frame) {
    const int bob = (frame & 1) ? 1 : 0;
    c.set(12, 8 + bob, Pal::Iron);
    c.set(13, 7 + bob, Pal::Iron);
    c.set(13, 6 + bob, rgb(220, 228, 236));
    c.set(14, 5 + bob, rgb(236, 240, 248));
    c.set(11, 9 + bob, Pal::Gold);
    c.set(12, 9 + bob, Pal::GoldD);
    c.set(12, 10 + bob, Pal::Wood1);
}

void drawStaff(Canvas& c, int frame, QRgb orb) {
    const int bob = (frame & 1) ? 1 : 0;
    c.vline(13, 3 + bob, 13, Pal::Wood2);
    c.set(13, 2 + bob, orb);
    c.set(12, 2 + bob, orb);
    c.set(13, 1 + bob, rgb(236, 248, 255));
}

void drawMonsterBlob(Canvas& c, int frame, QRgb body, QRgb hi, QRgb eye) {
    c.fill(Pal::Clear);
    const int bob = (frame & 1) ? 1 : 0;
    c.rect(4, 5 + bob, 8, 7, body);
    c.rect(5, 4 + bob, 6, 2, hi);
    c.set(6, 7 + bob, eye);
    c.set(9, 7 + bob, eye);
    c.rect(5, 12 + bob, 2, 2, body);
    c.rect(9, 12 + bob, 2, 2, body);
}

void drawPortrait32(Canvas& c, QRgb bg, QRgb skin, QRgb hair, QRgb eyes, QRgb outfit, QRgb trim,
                    bool longHair, bool beard, bool circlet, bool hood, bool spirit) {
    c.fill(bg);
    // Gold VGA frame
    c.box(0, 0, 32, 32, Pal::FrameD);
    c.box(1, 1, 30, 30, Pal::FrameG);
    c.box(2, 2, 28, 28, Pal::FrameD);

    // Shoulders
    c.rect(6, 22, 20, 8, outfit);
    c.hline(8, 23, 22, trim);
    c.set(15, 23, Pal::Gold);
    c.set(16, 23, Pal::Gold);

    if (longHair) {
        c.rect(8, 10, 16, 14, hair);
    }
    if (hood) {
        c.rect(8, 6, 16, 16, outfit);
        c.rect(10, 10, 12, 10, skin);
    }

    // Face
    c.rect(11, 9, 10, 12, skin);
    c.hline(12, 19, 9, skin);
    c.set(10, 12, skin); c.set(21, 12, skin);
    c.set(13, 13, eyes); c.set(18, 13, eyes);
    c.set(13, 12, rgb(244, 244, 236)); c.set(18, 12, rgb(244, 244, 236));
    c.set(15, 16, Pal::SkinD); c.set(16, 16, Pal::SkinD);
    c.hline(14, 17, 18, spirit ? Pal::Magic : rgb(156, 76, 72));

    if (!hood) {
        c.rect(10, 6, 12, 5, hair);
        c.hline(11, 20, 6, hair);
        c.set(10, 10, hair); c.set(21, 10, hair);
        if (longHair) {
            c.rect(9, 10, 2, 10, hair);
            c.rect(21, 10, 2, 10, hair);
        }
    }
    if (beard) {
        c.rect(12, 18, 8, 4, hair);
        c.hline(13, 18, 17, hair);
    }
    if (circlet) {
        c.hline(11, 20, 8, Pal::Gold);
        c.set(15, 7, Pal::Magic);
        c.set(16, 7, Pal::Magic);
    }
}

} // namespace

TileAtlas::TileAtlas() {
    buildTiles();
    buildObjects();
    buildSprites();
    buildPortraits();
    buildCommandIcons();
    buildItemIcons();
}

QPixmap TileAtlas::tilePixmap(TileType type, int animFrame) const {
    int idx = static_cast<int>(type);
    if (idx < 0 || idx >= m_tiles.size() || m_tiles[idx].isEmpty()) {
        return m_tiles.value(0).value(0);
    }
    return m_tiles[idx][qAbs(animFrame) % m_tiles[idx].size()];
}

QPixmap TileAtlas::objectPixmap(const QString& objectId, int animFrame) const {
    auto it = m_objects.constFind(objectId);
    if (it == m_objects.constEnd() || it->isEmpty()) {
        return QPixmap();
    }
    return (*it)[qAbs(animFrame) % it->size()];
}

QPixmap TileAtlas::spritePixmap(const QString& spriteId, int animFrame) const {
    auto it = m_sprites.constFind(spriteId);
    if (it == m_sprites.constEnd() || it->isEmpty()) {
        it = m_sprites.constFind(QStringLiteral("villager"));
    }
    if (it == m_sprites.constEnd() || it->isEmpty()) {
        return QPixmap(S, S);
    }
    return (*it)[qAbs(animFrame) % it->size()];
}

QPixmap TileAtlas::portraitPixmap(const QString& portraitId) const {
    auto it = m_portraits.constFind(portraitId);
    if (it != m_portraits.constEnd()) return *it;
    return m_portraits.value(QStringLiteral("villager"));
}

QPixmap TileAtlas::commandIcon(const QString& iconName) const {
    return m_commandIcons.value(iconName);
}

QPixmap TileAtlas::itemIcon(const QString& iconId) const {
    auto it = m_itemIcons.constFind(iconId);
    if (it != m_itemIcons.constEnd()) return *it;
    return m_itemIcons.value(QStringLiteral("potion_red"));
}

static bool isAnimatedTile(TileType type) {
    switch (type) {
    case TileType::TallGrass:
    case TileType::ShallowWater:
    case TileType::DeepWater:
    case TileType::Lava:
    case TileType::Altar:
    case TileType::TorchWall:
    case TileType::Campfire:
    case TileType::Boat:
    case TileType::MoonStatueOn:
    case TileType::SevenStarPillarOn:
    case TileType::MistBarrier:
    case TileType::Portal:
        return true;
    default:
        return false;
    }
}

void TileAtlas::buildTiles() {
    const int count = static_cast<int>(TileType::Count);
    m_tiles.resize(count);
    for (int i = 0; i < count; ++i) {
        const TileType t = static_cast<TileType>(i);
        const int frames = isAnimatedTile(t) ? 4 : 1;
        m_tiles[i].reserve(frames);
        for (int f = 0; f < frames; ++f) {
            m_tiles[i].append(makeTile(t, f));
        }
    }
}

QPixmap TileAtlas::makeTile(TileType type, int frame) {
    const bool overlay = isOverlayTile(type);
    Canvas c(N, overlay);

    switch (type) {
    case TileType::Grass: drawGrass(c, false, frame); break;
    case TileType::TallGrass: drawGrass(c, true, frame); break;
    case TileType::Path: drawPath(c); break;
    case TileType::Cobble: drawCobble(c); break;
    case TileType::WoodFloor: drawWoodFloor(c); break;
    case TileType::StoneFloor: drawStoneFloor(c, false); break;
    case TileType::DarkFloor: drawStoneFloor(c, true); break;
    case TileType::Sand: drawSand(c); break;
    case TileType::ShallowWater: drawWater(c, false, frame); break;
    case TileType::DeepWater: drawWater(c, true, frame); break;
    case TileType::Bridge: drawBridge(c); break;
    case TileType::Pier: drawPier(c); break;
    case TileType::Lava: drawLava(c, frame); break;
    case TileType::CarpetRed: drawCarpet(c, true); break;
    case TileType::CarpetBlue: drawCarpet(c, false); break;
    case TileType::Altar: drawAltar(c, frame); break;
    case TileType::StoneWall:
    case TileType::LowStoneWall:
        drawObliqueWall(c, rgb(168, 160, 144), rgb(208, 200, 184), rgb(78, 70, 62), rgb(118, 108, 96), rgb(32, 28, 24), false);
        break;
    case TileType::WoodWall:
        drawObliqueWall(c, Pal::Wood3, Pal::Wood4, rgb(220, 204, 172), rgb(236, 220, 188), Pal::Wood0, true);
        break;
    case TileType::DungeonWall:
        drawObliqueWall(c, rgb(72, 68, 80), rgb(104, 98, 114), rgb(48, 44, 56), rgb(70, 64, 80), rgb(18, 16, 22), false);
        c.set(4, 13, Pal::Leaf1);
        c.set(11, 9, Pal::Leaf0);
        break;
    case TileType::RoofRed: drawRoof(c, Pal::Roof0, Pal::Roof1, Pal::Roof2, Pal::Roof3); break;
    case TileType::RoofBlue: drawRoof(c, Pal::BlueR0, Pal::BlueR1, Pal::BlueR2, Pal::BlueR3); break;
    case TileType::Tree: drawTree(c); break;
    case TileType::PineTree: drawPine(c); break;
    case TileType::Bush: drawBush(c); break;
    case TileType::Mountain: drawMountain(c); break;
    case TileType::Fence: drawFence(c); break;
    case TileType::Table: drawTable(c); break;
    case TileType::Counter: drawCounter(c); break;
    case TileType::DoorClosed: drawDoor(c, false); break;
    case TileType::DoorOpen: drawDoor(c, true); break;
    case TileType::PortcullisClosed: drawPortcullis(c, false); break;
    case TileType::PortcullisOpen: drawPortcullis(c, true); break;
    case TileType::ChestClosed: drawChest(c, false); break;
    case TileType::ChestOpen: drawChest(c, true); break;
    case TileType::TorchWall: drawTorch(c, frame); break;
    case TileType::Campfire: drawCampfire(c, frame); break;
    case TileType::Bed: drawBed(c); break;
    case TileType::Signpost: drawSign(c); break;
    case TileType::Boat: drawBoat(c, frame); break;
    case TileType::LeverOff: drawLever(c, false); break;
    case TileType::LeverOn: drawLever(c, true); break;
    case TileType::MoonStatueOff: drawMoonStatue(c, false, frame); break;
    case TileType::MoonStatueOn: drawMoonStatue(c, true, frame); break;
    case TileType::SevenStarPillarOff: drawPillar(c, false, frame); break;
    case TileType::SevenStarPillarOn: drawPillar(c, true, frame); break;
    case TileType::MistBarrier: drawMist(c, frame); break;
    case TileType::Portal: drawPortal(c, frame); break;
    case TileType::StairsDown: drawStairs(c, true); break;
    case TileType::StairsUp: drawStairs(c, false); break;
    case TileType::Count: break;
    }

    return finishTile(c);
}

void TileAtlas::buildSprites() {
    const QStringList ids = {
        QStringLiteral("rowan"), QStringLiteral("lyra"), QStringLiteral("seraphina"),
        QStringLiteral("pippa"), QStringLiteral("innkeeper"), QStringLiteral("sword_saint"),
        QStringLiteral("priestess"), QStringLiteral("ferryman"), QStringLiteral("guard"),
        QStringLiteral("villager"), QStringLiteral("merchant"), QStringLiteral("cultist"),
        QStringLiteral("soul"), QStringLiteral("bramble_sprite"), QStringLiteral("dire_wolf"),
        QStringLiteral("cult_acolyte"), QStringLiteral("crypt_wraith"), QStringLiteral("gargoyle"),
        QStringLiteral("serpent_warden"), QStringLiteral("seraphina_duel"),
        QStringLiteral("inquisitor_archon"), QStringLiteral("malakor"), QStringLiteral("leviathan")
    };
    for (const QString& id : ids) {
        m_sprites[id] = { makeCharacterSprite(id, 0), makeCharacterSprite(id, 1) };
    }
}

QPixmap TileAtlas::makeCharacterSprite(const QString& id, int frame) {
    Canvas c(N, true);

    if (id == QStringLiteral("rowan")) {
        drawHumanoid(c, frame, spritePal(Pal::HairBr, Pal::ClothB, Pal::Gold, rgb(56, 44, 32), rgb(24, 56, 112)), false, false);
        drawSword(c, frame);
    } else if (id == QStringLiteral("lyra")) {
        drawHumanoid(c, frame, spritePal(Pal::HairBl, Pal::ClothW, Pal::Magic, rgb(64, 96, 148), rgb(96, 176, 220)), true, false);
        drawStaff(c, frame, Pal::Magic);
    } else if (id == QStringLiteral("seraphina") || id == QStringLiteral("seraphina_duel")) {
        drawHumanoid(c, frame, spritePal(Pal::HairRd, Pal::ClothR, Pal::Gold, rgb(80, 28, 32), rgb(112, 20, 28)), true, false);
        drawSword(c, frame);
    } else if (id == QStringLiteral("pippa")) {
        drawHumanoid(c, frame, spritePal(rgb(148, 88, 32), Pal::ClothG, Pal::Gold, rgb(68, 48, 28), rgb(28, 84, 40)), true, false);
        drawStaff(c, frame, rgb(96, 220, 112));
    } else if (id == QStringLiteral("innkeeper")) {
        drawHumanoid(c, frame, spritePal(rgb(128, 84, 52), rgb(156, 84, 48), Pal::Parchment, rgb(72, 48, 32)), true, false);
    } else if (id == QStringLiteral("sword_saint")) {
        drawHumanoid(c, frame, spritePal(Pal::HairGy, rgb(104, 76, 48), Pal::Gold, rgb(56, 40, 28), rgb(72, 52, 32)), false, false);
        drawSword(c, frame);
    } else if (id == QStringLiteral("priestess")) {
        drawHumanoid(c, frame, spritePal(Pal::HairGy, rgb(216, 204, 168), Pal::Gold, rgb(140, 124, 96), rgb(88, 64, 124)), true, false);
        drawStaff(c, frame, Pal::Gold);
    } else if (id == QStringLiteral("ferryman")) {
        drawHumanoid(c, frame, spritePal(rgb(84, 68, 52), rgb(44, 84, 116), Pal::GoldD, rgb(48, 40, 36)), false, false);
    } else if (id == QStringLiteral("guard")) {
        drawHumanoid(c, frame, spritePal(Pal::Iron, Pal::Iron, Pal::ClothR, Pal::IronD), false, false);
        drawSword(c, frame);
    } else if (id == QStringLiteral("merchant")) {
        drawHumanoid(c, frame, spritePal(Pal::HairBr, rgb(136, 96, 40), Pal::Gold, rgb(68, 48, 28)), false, false);
    } else if (id == QStringLiteral("cultist") || id == QStringLiteral("cult_acolyte")) {
        drawHumanoid(c, frame, spritePal(Pal::HairBk, rgb(68, 24, 60), Pal::ClothR, rgb(32, 16, 36), rgb(48, 16, 44)), false, true);
    } else if (id == QStringLiteral("soul")) {
        drawMonsterBlob(c, frame, rgb(120, 196, 228), rgb(196, 236, 248), Pal::Water0);
    } else if (id == QStringLiteral("bramble_sprite")) {
        drawMonsterBlob(c, frame, Pal::Leaf2, Pal::Leaf4, Pal::FlowerY);
        c.set(8, 3 + ((frame & 1) ? 1 : 0), Pal::Blood);
    } else if (id == QStringLiteral("dire_wolf")) {
        c.fill(Pal::Clear);
        const int bob = (frame & 1) ? 1 : 0;
        c.rect(3, 7 + bob, 8, 4, rgb(88, 84, 92));
        c.rect(10, 5 + bob, 4, 4, rgb(72, 68, 76));
        c.set(13, 6 + bob, Pal::Blood);
        c.set(11, 4 + bob, rgb(64, 60, 68));
        c.rect(4, 11 + bob, 2, 3, rgb(72, 68, 76));
        c.rect(8, 11 + bob, 2, 3, rgb(72, 68, 76));
    } else if (id == QStringLiteral("crypt_wraith")) {
        drawMonsterBlob(c, frame, rgb(56, 40, 84), rgb(88, 68, 120), rgb(148, 244, 255));
        drawSword(c, frame);
    } else if (id == QStringLiteral("gargoyle")) {
        c.fill(Pal::Clear);
        const int bob = (frame & 1) ? 1 : 0;
        c.rect(5, 5 + bob, 6, 7, rgb(96, 92, 104));
        c.rect(6, 3 + bob, 4, 3, rgb(120, 116, 128));
        c.set(7, 5 + bob, rgb(255, 84, 48));
        c.set(9, 5 + bob, rgb(255, 84, 48));
        c.set(3, 6 + bob, rgb(80, 76, 88));
        c.set(2, 5 + bob, rgb(80, 76, 88));
        c.set(12, 6 + bob, rgb(80, 76, 88));
        c.set(13, 5 + bob, rgb(80, 76, 88));
        c.rect(6, 12 + bob, 2, 2, rgb(80, 76, 88));
        c.rect(9, 12 + bob, 2, 2, rgb(80, 76, 88));
    } else if (id == QStringLiteral("serpent_warden")) {
        c.fill(Pal::Clear);
        const int sway = (frame & 1) ? 1 : 0;
        c.rect(4, 10, 8, 4, rgb(32, 108, 84));
        c.rect(6 + sway, 5, 4, 6, rgb(48, 148, 112));
        c.rect(6 + sway, 3, 4, 3, rgb(56, 160, 120));
        c.set(7 + sway, 4, Pal::FlowerY);
        c.set(9 + sway, 4, Pal::FlowerY);
        drawStaff(c, frame, rgb(208, 96, 236));
    } else if (id == QStringLiteral("inquisitor_archon")) {
        drawHumanoid(c, frame, spritePal(Pal::HairBk, rgb(96, 20, 52), Pal::Gold, rgb(44, 12, 32), rgb(64, 12, 36)), false, false);
        drawSword(c, frame);
    } else if (id == QStringLiteral("malakor")) {
        drawHumanoid(c, frame, spritePal(Pal::HairGy, rgb(68, 12, 44), Pal::Gold, rgb(36, 8, 24), rgb(44, 8, 32)), false, false);
        drawStaff(c, frame, rgb(255, 64, 108));
    } else if (id == QStringLiteral("leviathan")) {
        c.fill(Pal::Clear);
        const int wave = (frame & 1) ? 1 : 0;
        c.rect(3, 6 + wave, 10, 7, rgb(28, 108, 148));
        c.rect(4, 5 + wave, 8, 2, rgb(72, 168, 188));
        c.set(5, 8 + wave, rgb(255, 84, 48));
        c.set(10, 8 + wave, rgb(255, 84, 48));
        c.rect(5, 11 + wave, 6, 2, Pal::Ink);
        c.set(2, 7 + wave, rgb(80, 188, 204));
        c.set(13, 7 + wave, rgb(80, 188, 204));
    } else {
        drawHumanoid(c, frame, spritePal(Pal::HairBr, rgb(84, 112, 68), Pal::GoldD, rgb(60, 48, 36)), false, false);
    }

    return finishSprite(c);
}

void TileAtlas::buildPortraits() {
    const QStringList ids = {
        QStringLiteral("rowan"), QStringLiteral("lyra"), QStringLiteral("seraphina"),
        QStringLiteral("pippa"), QStringLiteral("aldous"), QStringLiteral("marta"),
        QStringLiteral("evelyn"), QStringLiteral("malakor"), QStringLiteral("ferryman"),
        QStringLiteral("merchant"), QStringLiteral("guard"), QStringLiteral("villager"),
        QStringLiteral("cultist"), QStringLiteral("soul")
    };
    for (const QString& id : ids) {
        m_portraits[id] = makePortrait(id);
    }
}

QPixmap TileAtlas::makePortrait(const QString& id) {
    Canvas c(32, false);
    if (id == QStringLiteral("rowan")) {
        drawPortrait32(c, rgb(28, 52, 92), Pal::Skin, Pal::HairBr, rgb(36, 84, 148), Pal::ClothB, Pal::Gold, false, false, false, false, false);
    } else if (id == QStringLiteral("lyra")) {
        drawPortrait32(c, rgb(32, 64, 104), Pal::SkinL, Pal::HairBl, Pal::Magic, Pal::ClothW, Pal::Magic, true, false, true, false, false);
    } else if (id == QStringLiteral("seraphina")) {
        drawPortrait32(c, rgb(88, 28, 32), Pal::SkinL, Pal::HairRd, rgb(128, 52, 36), Pal::ClothR, Pal::Gold, true, false, false, false, false);
    } else if (id == QStringLiteral("pippa")) {
        drawPortrait32(c, rgb(28, 68, 40), Pal::Skin, rgb(148, 88, 32), Pal::ClothG, Pal::ClothG, Pal::Gold, true, false, false, false, false);
    } else if (id == QStringLiteral("aldous")) {
        drawPortrait32(c, rgb(68, 48, 28), Pal::SkinD, Pal::HairGy, Pal::HairBr, rgb(96, 72, 48), Pal::Gold, false, true, false, false, false);
    } else if (id == QStringLiteral("marta")) {
        drawPortrait32(c, rgb(80, 52, 32), Pal::Skin, rgb(140, 100, 68), Pal::HairBr, rgb(148, 80, 48), Pal::Parchment, true, false, false, false, false);
    } else if (id == QStringLiteral("evelyn")) {
        drawPortrait32(c, rgb(56, 40, 80), Pal::SkinL, Pal::HairGy, rgb(104, 88, 156), rgb(208, 196, 160), Pal::Gold, true, false, true, false, false);
    } else if (id == QStringLiteral("malakor")) {
        drawPortrait32(c, rgb(64, 12, 32), rgb(208, 196, 196), Pal::HairGy, rgb(255, 56, 72), rgb(68, 12, 44), Pal::Gold, false, true, true, false, false);
    } else if (id == QStringLiteral("ferryman")) {
        drawPortrait32(c, rgb(28, 52, 76), Pal::SkinD, rgb(84, 68, 52), rgb(44, 80, 104), rgb(44, 80, 108), Pal::GoldD, false, true, false, false, false);
    } else if (id == QStringLiteral("merchant")) {
        drawPortrait32(c, rgb(80, 60, 24), Pal::Skin, Pal::HairBr, Pal::HairBr, rgb(132, 92, 36), Pal::Gold, false, true, false, false, false);
    } else if (id == QStringLiteral("guard")) {
        drawPortrait32(c, rgb(52, 56, 68), Pal::Skin, Pal::Iron, rgb(52, 64, 84), Pal::Iron, Pal::ClothR, false, false, false, false, false);
    } else if (id == QStringLiteral("cultist")) {
        drawPortrait32(c, rgb(48, 16, 40), rgb(208, 196, 196), Pal::HairBk, rgb(220, 64, 84), rgb(64, 24, 56), Pal::ClothR, false, false, false, true, false);
    } else if (id == QStringLiteral("soul")) {
        drawPortrait32(c, rgb(16, 48, 72), rgb(156, 220, 240), rgb(112, 196, 228), rgb(244, 252, 255), rgb(64, 148, 188), Pal::Magic, true, false, false, false, true);
    } else {
        drawPortrait32(c, rgb(48, 60, 40), Pal::Skin, Pal::HairBr, Pal::HairBr, rgb(80, 108, 64), Pal::GoldD, false, false, false, false, false);
    }
    return finishPortrait(c);
}

void TileAtlas::buildCommandIcons() {
    const QStringList ids = {
        QStringLiteral("attack"), QStringLiteral("cast"), QStringLiteral("talk"),
        QStringLiteral("look"), QStringLiteral("get"), QStringLiteral("use"),
        QStringLiteral("inventory"), QStringLiteral("rest"), QStringLiteral("save"),
        QStringLiteral("journal")
    };
    for (const QString& id : ids) {
        m_commandIcons[id] = makeCommandIcon(id);
    }
}

QPixmap TileAtlas::makeCommandIcon(const QString& id) {
    Canvas c(N, true);
    c.rect(1, 1, 14, 14, rgb(48, 32, 16));
    c.box(1, 1, 14, 14, Pal::GoldD);
    if (id == QStringLiteral("attack")) {
        c.set(4, 11, Pal::Wood1); c.set(5, 10, Pal::Gold);
        c.set(6, 9, Pal::Iron); c.set(7, 8, Pal::Iron);
        c.set(8, 7, rgb(220, 228, 236)); c.set(9, 6, rgb(236, 240, 248));
        c.set(10, 5, rgb(248, 252, 255)); c.set(11, 4, Pal::Iron);
    } else if (id == QStringLiteral("cast")) {
        c.vline(8, 3, 12, Pal::Gold);
        c.hline(3, 12, 8, Pal::Gold);
        c.set(8, 8, Pal::Magic);
        c.set(7, 7, Pal::Magic); c.set(9, 9, Pal::Magic);
    } else if (id == QStringLiteral("talk")) {
        c.rect(3, 4, 10, 6, Pal::Parchment);
        c.box(3, 4, 10, 6, Pal::Wood1);
        c.set(5, 10, Pal::Parchment); c.set(4, 11, Pal::Parchment);
        c.hline(5, 10, 6, Pal::Wood1);
        c.hline(5, 8, 8, Pal::Wood1);
    } else if (id == QStringLiteral("look")) {
        c.rect(3, 6, 10, 4, Pal::Parchment);
        c.set(7, 7, Pal::ClothB); c.set(8, 7, Pal::ClothB);
        c.set(7, 8, Pal::Ink); c.set(8, 8, Pal::Ink);
    } else if (id == QStringLiteral("get")) {
        c.set(8, 3, Pal::Gold); c.set(7, 4, Pal::Gold); c.set(9, 4, Pal::Gold);
        c.rect(6, 5, 5, 4, Pal::Gold);
        c.set(8, 6, rgb(255, 236, 140));
        c.hline(4, 11, 12, Pal::Parchment);
    } else if (id == QStringLiteral("use")) {
        c.rect(4, 6, 4, 4, Pal::Gold);
        c.hline(8, 12, 8, Pal::Gold);
        c.set(11, 9, Pal::Gold); c.set(12, 9, Pal::Gold);
    } else if (id == QStringLiteral("inventory")) {
        c.rect(4, 6, 8, 6, Pal::Wood2);
        c.box(4, 6, 8, 6, Pal::Wood0);
        c.hline(6, 9, 5, Pal::Gold);
        c.set(7, 8, Pal::Gold); c.set(8, 8, Pal::Gold);
    } else if (id == QStringLiteral("rest")) {
        c.rect(5, 4, 5, 5, Pal::Gold);
        c.set(9, 5, rgb(48, 32, 16)); c.set(10, 6, rgb(48, 32, 16));
        c.hline(4, 11, 12, Pal::Lava2);
    } else if (id == QStringLiteral("save")) {
        c.rect(5, 3, 6, 10, Pal::Parchment);
        c.box(5, 3, 6, 10, Pal::Wood1);
        c.hline(6, 9, 5, Pal::Wood1);
        c.set(8, 9, Pal::Blood);
    } else if (id == QStringLiteral("journal")) {
        c.rect(3, 4, 10, 8, Pal::ClothR);
        c.box(3, 4, 10, 8, Pal::Gold);
        c.rect(4, 5, 4, 6, Pal::Parchment);
        c.rect(8, 5, 4, 6, Pal::Parchment);
    }
    return finishCommand(c);
}

void TileAtlas::buildItemIcons() {
    const QStringList ids = {
        QStringLiteral("potion_red"), QStringLiteral("potion_blue"),
        QStringLiteral("elixir"), QStringLiteral("ale"),
        QStringLiteral("sword"), QStringLiteral("shield"),
        QStringLiteral("helm"), QStringLiteral("armor"),
        QStringLiteral("ring"), QStringLiteral("key"),
        QStringLiteral("torch")
    };
    for (const QString& id : ids) {
        m_itemIcons[id] = makeItemIcon(id);
    }
}

QPixmap TileAtlas::makeItemIcon(const QString& id) {
    Canvas c(12, true);
    if (id == QStringLiteral("potion_red") || id == QStringLiteral("potion_blue") || id == QStringLiteral("elixir")) {
        const QRgb liquid = (id == QStringLiteral("potion_red")) ? Pal::Blood
                          : (id == QStringLiteral("potion_blue")) ? Pal::ClothB
                                                                  : rgb(48, 188, 180);
        c.rect(5, 1, 2, 2, Pal::Wood3);
        c.rect(3, 3, 6, 7, liquid);
        c.box(3, 3, 6, 7, Pal::Parchment);
        c.set(4, 4, rgb(255, 220, 220));
    } else if (id == QStringLiteral("ale")) {
        c.rect(3, 3, 5, 7, Pal::Wood2);
        c.rect(3, 2, 5, 2, Pal::Parchment);
        c.set(8, 5, Pal::Wood3); c.set(9, 6, Pal::Wood3); c.set(8, 7, Pal::Wood3);
    } else if (id == QStringLiteral("sword")) {
        c.set(3, 9, Pal::Wood1); c.set(4, 8, Pal::Gold);
        c.set(5, 7, Pal::Iron); c.set(6, 6, Pal::Iron);
        c.set(7, 5, rgb(220, 228, 236)); c.set(8, 4, rgb(236, 240, 248));
        c.set(9, 3, Pal::Iron);
    } else if (id == QStringLiteral("shield")) {
        c.rect(3, 2, 6, 6, Pal::Iron);
        c.set(4, 8, Pal::Iron); c.set(7, 8, Pal::Iron); c.set(5, 9, Pal::IronD); c.set(6, 9, Pal::IronD);
        c.box(3, 2, 6, 6, Pal::Gold);
    } else if (id == QStringLiteral("helm")) {
        c.rect(3, 3, 6, 5, Pal::Iron);
        c.hline(3, 8, 3, Pal::Stone4);
        c.rect(5, 5, 2, 2, Pal::Ink);
        c.set(5, 2, Pal::Gold); c.set(6, 2, Pal::Gold);
    } else if (id == QStringLiteral("armor")) {
        c.rect(4, 2, 4, 8, Pal::Wood2);
        c.rect(2, 3, 2, 3, Pal::Wood2);
        c.rect(8, 3, 2, 3, Pal::Wood2);
        c.box(4, 2, 4, 8, Pal::GoldD);
    } else if (id == QStringLiteral("ring")) {
        c.box(3, 4, 6, 5, Pal::Gold);
        c.set(5, 3, Pal::Magic); c.set(6, 3, Pal::Magic);
    } else if (id == QStringLiteral("key")) {
        c.box(2, 4, 4, 4, Pal::Gold);
        c.hline(6, 10, 6, Pal::Gold);
        c.set(9, 7, Pal::Gold); c.set(10, 7, Pal::Gold);
    } else if (id == QStringLiteral("torch")) {
        c.rect(5, 5, 2, 6, Pal::Wood2);
        drawFlamePixels(c, 6, 4, 0);
    }
    return finishItem(c);
}

void TileAtlas::buildObjects() {
    const QStringList staticIds = {
        QStringLiteral("barrel"), QStringLiteral("crate"), QStringLiteral("sack"),
        QStringLiteral("anvil"), QStringLiteral("table_feast"), QStringLiteral("table_scrolls"),
        QStringLiteral("bookshelf"), QStringLiteral("banner_red"), QStringLiteral("banner_blue"),
        QStringLiteral("weapon_rack"), QStringLiteral("bones"), QStringLiteral("cracked_rune"),
        QStringLiteral("flower_bed"), QStringLiteral("potted_plant")
    };
    for (const QString& id : staticIds) {
        m_objects[id] = { makeObject(id, 0) };
    }
    const QStringList animIds = { QStringLiteral("candelabra"), QStringLiteral("brazier") };
    for (const QString& id : animIds) {
        QVector<QPixmap> frames;
        frames.reserve(4);
        for (int f = 0; f < 4; ++f) frames.append(makeObject(id, f));
        m_objects[id] = frames;
    }
}

QPixmap TileAtlas::makeObject(const QString& id, int frame) {
    Canvas c(N, true);
    if (id == QStringLiteral("barrel")) {
        // Lid from above, then the stave body and a darker south face.
        c.rect(4, 2, 8, 4, Pal::Wood4);
        c.hline(5, 10, 2, rgb(208, 164, 96));
        c.hline(4, 11, 5, Pal::Wood1);
        c.rect(3, 6, 10, 8, Pal::Wood2);
        c.vline(3, 6, 13, Pal::Wood3);
        c.vline(12, 6, 13, Pal::Wood0);
        c.hline(3, 12, 8, Pal::IronD);
        c.hline(3, 12, 12, Pal::IronD);
        c.hline(3, 12, 13, Pal::Wood0);
        c.box(3, 2, 10, 12, Pal::Wood0);
    } else if (id == QStringLiteral("crate")) {
        c.rect(2, 3, 12, 4, Pal::Wood4);
        c.hline(2, 13, 3, rgb(220, 176, 104));
        c.hline(2, 13, 6, Pal::Wood1);
        c.rect(2, 7, 12, 7, Pal::Wood3);
        c.vline(2, 7, 13, Pal::Wood4);
        c.vline(13, 7, 13, Pal::Wood1);
        c.box(2, 3, 12, 11, Pal::Wood0);
        c.hline(2, 13, 7, Pal::Wood0);
        c.vline(8, 7, 13, Pal::Wood1);
        c.set(4, 9, Pal::Wood0); c.set(11, 12, Pal::Wood0);
    } else if (id == QStringLiteral("sack")) {
        c.rect(4, 6, 8, 8, Pal::Sand1);
        c.rect(5, 3, 6, 3, Pal::Sand2);
        c.hline(5, 10, 3, Pal::Sand3);
        c.hline(5, 10, 6, Pal::Wood1);
        c.vline(11, 7, 13, Pal::Dirt0);
        c.box(4, 6, 8, 8, Pal::Dirt0);
    } else if (id == QStringLiteral("anvil")) {
        c.rect(5, 10, 6, 3, Pal::Wood1);
        c.rect(3, 6, 10, 3, Pal::IronD);
        c.rect(4, 5, 8, 2, Pal::Iron);
        c.set(12, 7, Pal::Iron);
    } else if (id == QStringLiteral("candelabra")) {
        c.vline(8, 6, 12, Pal::Gold);
        c.hline(5, 11, 12, Pal::GoldD);
        c.set(5, 6, Pal::Parchment); c.set(8, 5, Pal::Parchment); c.set(11, 6, Pal::Parchment);
        drawFlamePixels(c, 5, 5, frame);
        drawFlamePixels(c, 8, 4, frame + 1);
        drawFlamePixels(c, 11, 5, frame + 2);
    } else if (id == QStringLiteral("brazier")) {
        c.vline(5, 10, 14, Pal::IronD);
        c.vline(10, 10, 14, Pal::IronD);
        c.rect(4, 8, 8, 3, Pal::IronD);
        c.hline(4, 11, 8, Pal::GoldD);
        drawFlamePixels(c, 8, 7, frame);
    } else if (id == QStringLiteral("table_feast")) {
        c.rect(3, 7, 4, 3, Pal::Parchment);
        c.set(4, 8, Pal::Wood3);
        c.rect(8, 6, 3, 4, Pal::Wood2);
        c.hline(8, 10, 6, Pal::Parchment);
        c.set(7, 10, Pal::Blood);
    } else if (id == QStringLiteral("table_scrolls")) {
        c.rect(3, 6, 6, 4, Pal::Parchment);
        c.hline(4, 7, 7, Pal::Wood1);
        c.hline(4, 6, 8, Pal::Wood1);
        c.set(10, 8, Pal::Ink);
        c.set(11, 6, Pal::Parchment); c.set(12, 4, Pal::Parchment);
    } else if (id == QStringLiteral("bookshelf")) {
        c.rect(2, 2, 12, 12, Pal::Wood1);
        c.rect(3, 3, 10, 4, Pal::Wood0);
        c.rect(3, 8, 10, 4, Pal::Wood0);
        const QRgb spines[6] = { Pal::ClothR, Pal::ClothB, Pal::ClothG, Pal::Gold, rgb(112, 52, 132), Pal::Wood3 };
        for (int i = 0; i < 5; ++i) {
            c.rect(3 + i * 2, 3, 2, 4, spines[i]);
            c.rect(3 + i * 2, 8, 2, 4, spines[(i + 2) % 6]);
        }
    } else if (id == QStringLiteral("banner_red") || id == QStringLiteral("banner_blue")) {
        const bool red = id == QStringLiteral("banner_red");
        c.vline(8, 2, 14, Pal::Wood2);
        c.hline(5, 11, 3, Pal::Gold);
        c.rect(5, 4, 6, 7, red ? Pal::ClothR : Pal::ClothB);
        c.set(7, 7, Pal::Gold); c.set(8, 7, Pal::Gold);
    } else if (id == QStringLiteral("weapon_rack")) {
        c.vline(3, 3, 13, Pal::Wood1);
        c.vline(12, 3, 13, Pal::Wood1);
        c.hline(3, 12, 5, Pal::Wood2);
        c.hline(3, 12, 11, Pal::Wood2);
        for (int x : {5, 8, 11}) {
            c.vline(x, 2, 12, Pal::Iron);
            c.hline(x - 1, x + 1, 10, Pal::Gold);
        }
    } else if (id == QStringLiteral("bones")) {
        c.hline(4, 11, 9, Pal::Parchment);
        c.hline(5, 10, 7, Pal::Stone4);
        c.rect(8, 6, 3, 3, Pal::Parchment);
        c.set(8, 7, Pal::Ink); c.set(10, 7, Pal::Ink);
    } else if (id == QStringLiteral("cracked_rune")) {
        c.box(3, 4, 10, 8, Pal::Magic);
        c.set(8, 5, Pal::Gold); c.set(6, 10, Pal::Gold); c.set(10, 10, Pal::Gold);
        c.hline(6, 10, 10, Pal::Gold);
    } else if (id == QStringLiteral("flower_bed")) {
        const int xs[] = {3, 7, 11, 5, 9, 12};
        const int ys[] = {5, 4, 6, 10, 11, 9};
        const QRgb cols[] = { Pal::FlowerY, Pal::FlowerP, Pal::Magic, Pal::Lava3, Pal::FlowerW, rgb(196, 120, 220) };
        for (int i = 0; i < 6; ++i) {
            c.set(xs[i], ys[i] + 1, Pal::Leaf1);
            c.set(xs[i], ys[i], cols[i]);
        }
    } else if (id == QStringLiteral("potted_plant")) {
        c.rect(5, 9, 6, 5, rgb(156, 76, 44));
        c.hline(4, 11, 9, rgb(184, 92, 52));
        c.rect(6, 4, 4, 5, Pal::Leaf2);
        c.set(5, 6, Pal::Leaf3); c.set(10, 6, Pal::Leaf1); c.set(8, 3, Pal::Leaf4);
    }
    return finishTile(c);
}
