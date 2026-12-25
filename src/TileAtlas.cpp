#include "TileAtlas.h"
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPolygon>
#include <QRadialGradient>
#include <cmath>
#include <functional>

namespace {

constexpr int T = TileAtlas::TILE_SIZE;           // 48
constexpr int S = TileAtlas::SPRITE_SIZE;         // 48
constexpr int P = TileAtlas::PORTRAIT_SIZE;       // 64
constexpr int C = TileAtlas::COMMAND_ICON_SIZE;   // 32
constexpr int I = TileAtlas::ITEM_ICON_SIZE;      // 24

// Fast deterministic integer hash returning 0..255 for subtle natural pixel grain.
inline int hash2D(int x, int y, int seed = 1337) {
    unsigned int h = static_cast<unsigned int>(x * 374761393 + y * 668265263 + seed * 1442695041);
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<int>((h ^ (h >> 16)) & 0xFFu);
}

inline QColor vary(const QColor& base, int delta) {
    return QColor(
        qBound(0, base.red() + delta, 255),
        qBound(0, base.green() + delta, 255),
        qBound(0, base.blue() + delta, 255),
        base.alpha());
}

inline void paintNoisyRect(QImage& img, int rx, int ry, int rw, int rh,
                           const QColor& base, int amp, int seed = 1) {
    const int x0 = qMax(0, rx);
    const int y0 = qMax(0, ry);
    const int x1 = qMin(img.width(), rx + rw);
    const int y1 = qMin(img.height(), ry + rh);
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            int n = (hash2D(x, y, seed) % (amp * 2 + 1)) - amp;
            img.setPixelColor(x, y, vary(base, n));
        }
    }
}

void drawGrassBase(QImage& img, bool tall = false, int frame = 0) {
    const QColor base(60, 108, 46);
    paintNoisyRect(img, 0, 0, T, T, base, 9, 11);

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    // Subtle organic moss/clover patches
    for (int i = 0; i < 10; ++i) {
        int px = hash2D(i, 3, 21) % (T - 6) + 3;
        int py = hash2D(i, 7, 29) % (T - 6) + 3;
        int r = 3 + (hash2D(i, 11, 37) % 5);
        QColor patch = (i % 2 == 0) ? QColor(74, 126, 52, 95) : QColor(42, 82, 34, 90);
        p.setPen(Qt::NoPen);
        p.setBrush(patch);
        p.drawEllipse(QPointF(px, py), r, r * 0.72);
    }

    // Fine grass blades
    const int bladeCount = tall ? 46 : 22;
    const double sway = tall ? std::sin(frame * M_PI * 0.5) * 1.4 : 0.0;
    for (int i = 0; i < bladeCount; ++i) {
        int bx = hash2D(i, 1, 71) % (T - 4) + 2;
        int by = hash2D(i, 2, 83) % (T - 5) + 4;
        int bh = tall ? (5 + hash2D(i, 5, 97) % 6) : (3 + hash2D(i, 5, 97) % 3);
        int tilt = ((hash2D(i, 8, 101) % 5) - 2);
        QColor bc = (i % 3 == 0) ? QColor(96, 152, 62, 180)
                  : (i % 3 == 1) ? QColor(44, 86, 34, 165)
                                 : QColor(76, 134, 50, 175);
        p.setPen(QPen(bc, tall ? 1.2 : 1.0));
        p.drawLine(QPointF(bx, by), QPointF(bx + tilt + sway, by - bh));
    }

    // Tiny meadow wildflowers on plain grass
    if (!tall) {
        const QPointF f1(11, 16), f2(35, 31);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(238, 226, 160, 165));
        p.drawEllipse(f1, 1.3, 1.3);
        p.setBrush(QColor(220, 182, 206, 140));
        p.drawEllipse(f2, 1.1, 1.1);
    }
}

void drawPathBase(QImage& img) {
    paintNoisyRect(img, 0, 0, T, T, QColor(148, 118, 78), 11, 41);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    // Warm worn patches
    for (int i = 0; i < 8; ++i) {
        int x = hash2D(i, 1, 55) % T;
        int y = hash2D(i, 2, 66) % T;
        p.setBrush(i % 2 ? QColor(168, 136, 92, 90) : QColor(120, 92, 58, 85));
        p.drawEllipse(QPointF(x, y), 6, 4);
    }
    // Small pebbles with subtle highlight
    for (int i = 0; i < 16; ++i) {
        int x = hash2D(i, 9, 123) % (T - 4) + 2;
        int y = hash2D(i, 4, 137) % (T - 4) + 2;
        double rx = 1.2 + (hash2D(i, 6, 149) % 3) * 0.6;
        p.setBrush(QColor(92, 70, 48, 150));
        p.drawEllipse(QPointF(x + 0.5, y + 0.7), rx, rx * 0.75);
        p.setBrush(QColor(186, 162, 126, 180));
        p.drawEllipse(QPointF(x, y), rx * 0.85, rx * 0.65);
    }
}

void drawWoodFloorBase(QImage& img) {
    const int plankH = 12;
    const QColor plankShades[4] = {
        QColor(122, 84, 48), QColor(108, 72, 42),
        QColor(116, 78, 46), QColor(102, 68, 38)
    };
    paintNoisyRect(img, 0, 0, T, T, QColor(112, 76, 44), 6, 202);
    for (int row = 0; row < 4; ++row) {
        paintNoisyRect(img, 0, row * plankH, T, plankH, plankShades[row], 5, 210 + row);
    }
    QPainter p(&img);
    for (int row = 0; row < 4; ++row) {
        int y = row * plankH;
        // Subtle horizontal wood grain streaks
        for (int g = 0; g < 6; ++g) {
            int gy = y + 2 + ((g * 2) % (plankH - 3));
            p.setPen(QPen(QColor(78, 48, 24, 65), 1.0));
            p.drawLine(0, gy, T, gy + ((g % 2) ? 0 : 1));
        }
        // Top highlight bevel & bottom seam groove
        p.setPen(QColor(152, 108, 66, 120));
        p.drawLine(0, y + 1, T, y + 1);
        p.setPen(QColor(52, 32, 16, 210));
        p.drawLine(0, y + plankH - 1, T, y + plankH - 1);

        // Staggered vertical plank joint + tiny iron nails
        int jx = (row * 17 + 11) % (T - 6) + 3;
        p.setPen(QColor(52, 32, 16, 210));
        p.drawLine(jx, y, jx, y + plankH - 1);
        p.setPen(QColor(148, 106, 66, 95));
        p.drawLine(jx + 1, y + 1, jx + 1, y + plankH - 2);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(48, 36, 28, 190));
        p.drawRect(jx - 3, y + 3, 2, 2);
        p.drawRect(jx - 3, y + plankH - 5, 2, 2);
        p.drawRect(jx + 3, y + 3, 2, 2);
        p.drawRect(jx + 3, y + plankH - 5, 2, 2);
    }
}

void drawStoneFloorBase(QImage& img, bool dark = false) {
    const QColor mortar = dark ? QColor(22, 20, 26) : QColor(68, 62, 54);
    const QColor sA = dark ? QColor(58, 56, 64) : QColor(128, 118, 104);
    const QColor sB = dark ? QColor(49, 47, 55) : QColor(114, 104, 90);
    const QColor sC = dark ? QColor(66, 62, 72) : QColor(138, 128, 114);
    const QColor hi = dark ? QColor(92, 90, 104, 140) : QColor(178, 168, 152, 155);
    const QColor sh = dark ? QColor(14, 12, 18, 175) : QColor(48, 42, 34, 150);

    paintNoisyRect(img, 0, 0, T, T, mortar, 4, dark ? 301 : 302);
    struct Slab { int x, y, w, h; QColor c; };
    const Slab slabs[] = {
        {1, 1, 22, 14, sA}, {25, 1, 22, 14, sB},
        {1, 17, 13, 14, sC}, {16, 17, 20, 14, sA}, {38, 17, 9, 14, sB},
        {1, 33, 26, 14, sB}, {29, 33, 18, 14, sC}
    };
    for (int i = 0; i < 7; ++i) {
        const auto& sl = slabs[i];
        paintNoisyRect(img, sl.x, sl.y, sl.w, sl.h, sl.c, 6, 320 + i);
    }
    QPainter p(&img);
    for (int i = 0; i < 7; ++i) {
        const auto& sl = slabs[i];
        p.setPen(hi);
        p.drawLine(sl.x, sl.y, sl.x + sl.w - 1, sl.y);
        p.drawLine(sl.x, sl.y, sl.x, sl.y + sl.h - 1);
        p.setPen(sh);
        p.drawLine(sl.x, sl.y + sl.h - 1, sl.x + sl.w - 1, sl.y + sl.h - 1);
        p.drawLine(sl.x + sl.w - 1, sl.y, sl.x + sl.w - 1, sl.y + sl.h - 1);
    }
    // Fine crack & moss hint
    p.setPen(QPen(dark ? QColor(20, 18, 24, 160) : QColor(58, 52, 42, 130), 1.0));
    p.drawLine(19, 20, 23, 24);
    p.drawLine(23, 24, 21, 28);
    if (dark) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(56, 78, 48, 80));
        p.drawEllipse(QPointF(24, 16), 4, 2);
    }
}

void drawCobbleBase(QImage& img) {
    paintNoisyRect(img, 0, 0, T, T, QColor(78, 70, 58), 5, 401);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QColor tones[4] = {
        QColor(148, 138, 122), QColor(134, 124, 108),
        QColor(158, 148, 130), QColor(124, 114, 98)
    };
    for (int row = 0; row < 4; ++row) {
        int y = row * 12;
        int off = (row % 2) ? 6 : 0;
        for (int col = -1; col < 5; ++col) {
            int x = col * 12 + off;
            QRectF stone(x + 1, y + 1, 10, 10);
            QColor base = tones[hash2D(col + 3, row + 5, 411) % 4];
            QLinearGradient g(stone.topLeft(), stone.bottomRight());
            g.setColorAt(0.0, base.lighter(118));
            g.setColorAt(1.0, base.darker(118));
            p.setBrush(g);
            p.setPen(QPen(QColor(54, 48, 40, 180), 0.9));
            p.drawRoundedRect(stone, 3.0, 3.0);
        }
    }
}

void drawObliqueWallBase(QImage& img, const QColor& topBase, const QColor& frontBase,
                         const QColor& mortar, const QColor& hi, bool mossy = false) {
    // 3/4 oblique wall: top cap (0..18), sculpted cornice (18..21), front face (21..48)
    paintNoisyRect(img, 0, 0, T, 18, topBase, 7, 501);
    paintNoisyRect(img, 0, 20, T, T - 20, frontBase, 7, 502);
    QPainter p(&img);

    // Top capstone joints & bevel
    p.setPen(QPen(mortar, 1.0));
    p.drawLine(0, 9, T, 9);
    p.drawLine(16, 0, 16, 9);
    p.drawLine(36, 0, 36, 9);
    p.drawLine(8, 9, 8, 18);
    p.drawLine(28, 9, 28, 18);
    p.setPen(hi);
    p.drawLine(0, 1, T, 1);
    p.drawLine(0, 10, T, 10);

    // Cornice overhang lip separating top from vertical face
    p.fillRect(0, 17, T, 2, hi.lighter(108));
    p.fillRect(0, 19, T, 2, mortar.darker(120));
    p.fillRect(0, 21, T, 2, QColor(0, 0, 0, 75)); // cast crease under lip

    // Detailed front ashlar masonry rows
    const int rowY[4] = {21, 28, 35, 42};
    for (int r = 0; r < 4; ++r) {
        int ry = rowY[r];
        int rh = (r == 3) ? 6 : 7;
        p.fillRect(0, ry + rh - 1, T, 1, mortar);
        p.fillRect(0, ry, T, 1, QColor(255, 248, 228, 32));
        int off = (r % 2) ? 8 : 0;
        for (int bx = off; bx < T; bx += 16) {
            QColor stoneTint = vary(frontBase, ((hash2D(bx, ry, 513) % 19) - 9));
            p.fillRect(bx + 1, ry + 1, qMin(14, T - bx - 1), rh - 2, stoneTint);
            p.fillRect(bx, ry, 1, rh, mortar);
        }
    }
    p.fillRect(0, T - 2, T, 2, QColor(0, 0, 0, 95)); // ground AO

    if (mossy) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(52, 86, 44, 130));
        p.drawEllipse(QPointF(10, 44), 6, 3);
        p.drawEllipse(QPointF(38, 23), 5, 2.5);
        p.drawEllipse(QPointF(24, 39), 4, 2);
        // Rusty wall iron ring
        p.setPen(QPen(QColor(34, 32, 36), 1.6));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(24, 31), 3.0, 3.0);
        p.fillRect(23, 27, 2, 3, QColor(72, 68, 72));
    }
}

void drawShingleRoof(QImage& img, const QColor& base, const QColor& light, const QColor& dark) {
    paintNoisyRect(img, 0, 0, T, T, base, 6, 601);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    const int rows = 6;
    const int rh = T / rows;
    for (int r = 0; r < rows; ++r) {
        int y = r * rh;
        int off = (r % 2) ? 6 : 0;
        for (int c = -1; c < 5; ++c) {
            int x = c * 12 + off;
            QColor sc = vary(base, (hash2D(c + 2, r + 3, 619) % 16) - 8);
            QLinearGradient g(x, y, x, y + rh + 2);
            g.setColorAt(0.0, light.lighter(102));
            g.setColorAt(0.35, sc);
            g.setColorAt(1.0, dark);
            p.setBrush(g);
            p.setPen(QPen(dark.darker(130), 0.9));
            p.drawRoundedRect(QRectF(x, y - 1, 12, rh + 2), 2.5, 3.5);
        }
        // Subtle eaves shadow line between rows
        p.fillRect(0, y + rh - 1, T, 2, QColor(0, 0, 0, 52));
    }
    // Top ridge highlight sheen
    QLinearGradient sheen(0, 0, 0, T);
    sheen.setColorAt(0.0, QColor(255, 240, 210, 42));
    sheen.setColorAt(0.5, QColor(0, 0, 0, 0));
    sheen.setColorAt(1.0, QColor(0, 0, 0, 58));
    p.fillRect(0, 0, T, T, sheen);
}

void drawWaterTile(QImage& img, bool deep, int frame) {
    const QColor base = deep ? QColor(22, 58, 108) : QColor(42, 114, 168);
    paintNoisyRect(img, 0, 0, T, T, base, 6, deep ? 701 : 702);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    const double phase = frame * (M_PI * 0.5);
    const QColor crest = deep ? QColor(88, 146, 206, 150) : QColor(148, 218, 248, 175);
    const QColor trough = deep ? QColor(12, 34, 72, 130) : QColor(26, 78, 128, 120);

    for (int i = 0; i < 6; ++i) {
        double y = i * 8.0 + 4.0;
        double dx = std::sin(phase + i * 1.1) * 5.0;
        QPainterPath wave;
        wave.moveTo(dx - 8, y);
        wave.cubicTo(dx + 6, y - 3.0, dx + 18, y + 3.0, dx + 32, y);
        wave.cubicTo(dx + 40, y - 2.0, dx + 48, y + 2.0, dx + 56, y);
        p.setPen(QPen(trough, 2.4));
        p.drawPath(wave.translated(0, 1.5));
        p.setPen(QPen(crest, 1.5));
        p.drawPath(wave);
    }

    // Gentle sunlit sparkles
    p.setPen(Qt::NoPen);
    for (int s = 0; s < 5; ++s) {
        int sx = (hash2D(s, frame, 733) % (T - 6)) + 3;
        int sy = (hash2D(s, frame + 4, 741) % (T - 6)) + 3;
        p.setBrush(QColor(224, 246, 255, deep ? 110 : 165));
        p.drawEllipse(QPointF(sx, sy), 1.8, 0.9);
    }
}

void drawFlame(QPainter& p, double cx, double cy, double scale, int frame) {
    const double sway = std::sin(frame * M_PI * 0.5) * 1.6 * scale;
    const double stretch = (frame % 2 == 0) ? 1.0 : 1.14;

    QRadialGradient halo(QPointF(cx, cy - 3 * scale), 12 * scale);
    halo.setColorAt(0.0, QColor(255, 198, 72, 130));
    halo.setColorAt(0.5, QColor(255, 118, 28, 60));
    halo.setColorAt(1.0, QColor(255, 92, 16, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(halo);
    p.drawEllipse(QPointF(cx, cy - 3 * scale), 12 * scale, 11 * scale);

    auto drawDrop = [&](double w, double h, const QColor& col, double ox) {
        QPainterPath path;
        path.moveTo(cx, cy + h * 0.25);
        path.cubicTo(cx - w, cy + h * 0.1, cx - w * 0.8, cy - h * 0.5, cx + ox, cy - h * stretch);
        path.cubicTo(cx + w * 0.8, cy - h * 0.5, cx + w, cy + h * 0.1, cx, cy + h * 0.25);
        p.setBrush(col);
        p.drawPath(path);
    };
    drawDrop(5.5 * scale, 10.5 * scale, QColor(224, 72, 18), sway);
    drawDrop(3.8 * scale, 7.8 * scale, QColor(255, 168, 38), sway * 0.7);
    drawDrop(2.1 * scale, 4.6 * scale, QColor(255, 248, 196), sway * 0.4);

    // Rising spark dots
    p.setBrush(QColor(255, 232, 128, 220));
    p.drawEllipse(QPointF(cx + sway * 1.4 - 2.0, cy - (10 + (frame * 3) % 8) * scale), 1.0, 1.0);
    p.drawEllipse(QPointF(cx - sway + 3.0, cy - (12 + ((frame + 2) * 3) % 8) * scale), 0.9, 0.9);
}

void drawFineHumanoid(QImage& img, int frame, const QColor& hair, const QColor& skin,
                      const QColor& tunic, const QColor& trim, const QColor& pants,
                      const QColor& cloak = QColor(), bool longHair = false,
                      bool hasHood = false, const QColor& hatColor = QColor(),
                      bool female = false) {
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    const double bob = (frame & 1) ? -1.2 : 0.0;
    const double stride = (frame & 1) ? 2.2 : -1.0;

    // Ground contact shadow
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 105));
    p.drawEllipse(QPointF(24, 42.5), 11.5, 4.0);

    // Flowing back cloak
    if (cloak.isValid()) {
        QPainterPath cp;
        cp.moveTo(15, 18 + bob);
        cp.lineTo(33, 18 + bob);
        cp.quadTo(37 + (frame & 1), 32 + bob, 35, 39 + bob);
        cp.lineTo(13, 39 + bob);
        cp.quadTo(11 - (frame & 1), 32 + bob, 15, 18 + bob);
        QLinearGradient cg(14, 18, 34, 39);
        cg.setColorAt(0.0, cloak.lighter(110));
        cg.setColorAt(1.0, cloak.darker(140));
        p.setBrush(cg);
        p.setPen(QPen(cloak.darker(180), 1.0));
        p.drawPath(cp);
    }

    // Long hair falling behind shoulders
    if (longHair) {
        p.setBrush(hair.darker(120));
        p.setPen(QPen(hair.darker(175), 0.9));
        p.drawRoundedRect(QRectF(15, 10 + bob, 18, 16), 5, 5);
    }

    // Legs & leather boots
    auto drawLeg = [&](double lx, double shiftY) {
        p.setBrush(pants);
        p.setPen(QPen(pants.darker(160), 0.9));
        p.drawRoundedRect(QRectF(lx, 30 + bob, 6.2, 9 + shiftY * 0.4), 2, 2);
        p.setBrush(QColor(68, 44, 28));
        p.setPen(QPen(QColor(30, 18, 10), 0.9));
        p.drawRoundedRect(QRectF(lx - 0.5, 37.5 + bob + shiftY * 0.4, 7.2, 5.2), 2, 2);
    };
    drawLeg(16.8, stride * 0.5);
    drawLeg(25.0, -stride * 0.5);

    // Torso tunic / armor / dress
    if (female) {
        QPainterPath torso;
        torso.moveTo(16, 18 + bob);
        torso.lineTo(32, 18 + bob);
        torso.lineTo(34, 35 + bob);
        torso.lineTo(14, 35 + bob);
        torso.closeSubpath();
        QLinearGradient tg(14, 18 + bob, 34, 35 + bob);
        tg.setColorAt(0.0, tunic.lighter(120));
        tg.setColorAt(1.0, tunic.darker(125));
        p.setBrush(tg);
        p.setPen(QPen(tunic.darker(185), 1.0));
        p.drawPath(torso);
    } else {
        QLinearGradient tg(15, 17 + bob, 33, 33 + bob);
        tg.setColorAt(0.0, tunic.lighter(118));
        tg.setColorAt(1.0, tunic.darker(125));
        p.setBrush(tg);
        p.setPen(QPen(tunic.darker(185), 1.0));
        p.drawRoundedRect(QRectF(15, 17 + bob, 18, 15.5), 3.5, 3.5);
    }

    // Center embroidered sash / belt & brass buckle
    p.fillRect(QRectF(15.5, 27 + bob, 17, 2.8), trim.darker(115));
    p.setBrush(QColor(242, 206, 98));
    p.setPen(QPen(QColor(112, 76, 22), 0.7));
    p.drawRect(QRectF(22, 26.8 + bob, 4, 3.2));
    p.fillRect(QRectF(22.5, 18 + bob, 3, 8.8), trim);

    // Shoulder pads & sleeves + hands
    for (int side : { -1, 1 }) {
        double sx = side < 0 ? 11.2 : 31.2;
        p.setBrush(tunic.darker(108));
        p.setPen(QPen(tunic.darker(185), 0.9));
        p.drawRoundedRect(QRectF(sx, 18 + bob + (side < 0 ? stride * 0.2 : -stride * 0.2), 5.6, 10), 2.5, 2.5);
        p.setBrush(skin);
        p.setPen(QPen(skin.darker(150), 0.8));
        p.drawEllipse(QPointF(sx + 2.8, 28.5 + bob + (side < 0 ? stride * 0.2 : -stride * 0.2)), 2.5, 2.4);
    }

    // Head with soft shading
    if (hasHood) {
        p.setBrush(hatColor.isValid() ? hatColor : tunic.darker(125));
        p.setPen(QPen(QColor(22, 14, 24), 1.0));
        p.drawEllipse(QPointF(24, 11.2 + bob), 9.0, 9.5);
    }

    QRadialGradient fg(QPointF(22.5, 10 + bob), 8.5);
    fg.setColorAt(0.0, skin.lighter(110));
    fg.setColorAt(1.0, skin.darker(115));
    p.setBrush(fg);
    p.setPen(QPen(skin.darker(160), 0.9));
    p.drawEllipse(QPointF(24, 12.0 + bob), 6.8, 7.2);

    // Eyes & expression
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(248, 245, 238));
    p.drawEllipse(QPointF(21.4, 12.4 + bob), 1.4, 1.1);
    p.drawEllipse(QPointF(26.6, 12.4 + bob), 1.4, 1.1);
    p.setBrush(QColor(28, 20, 14));
    p.drawEllipse(QPointF(21.5, 12.4 + bob), 0.85, 0.95);
    p.drawEllipse(QPointF(26.7, 12.4 + bob), 0.85, 0.95);
    p.setPen(QPen(QColor(156, 86, 74, 180), 0.9));
    p.drawLine(QPointF(22.8, 15.8 + bob), QPointF(25.2, 15.8 + bob));

    // Hair cap & bangs
    if (!hasHood) {
        QPainterPath hp;
        hp.moveTo(16.5, 11.5 + bob);
        hp.cubicTo(16.0, 3.0 + bob, 32.0, 3.0 + bob, 31.5, 11.5 + bob);
        hp.quadTo(28, 8.2 + bob, 24, 9.2 + bob);
        hp.quadTo(20, 8.2 + bob, 16.5, 11.5 + bob);
        QLinearGradient hg(17, 4 + bob, 31, 13 + bob);
        hg.setColorAt(0.0, hair.lighter(128));
        hg.setColorAt(1.0, hair.darker(125));
        p.setBrush(hg);
        p.setPen(QPen(hair.darker(180), 0.9));
        p.drawPath(hp);
    }

    // Optional hat / helm brim
    if (hatColor.isValid() && !hasHood) {
        p.setBrush(hatColor);
        p.setPen(QPen(hatColor.darker(170), 0.9));
        p.drawRoundedRect(QRectF(15, 5.2 + bob, 18, 4.2), 2, 2);
        p.drawEllipse(QPointF(24, 5.2 + bob), 7.5, 3.8);
    }
}

void drawSpriteSword(QImage& img, int frame, const QColor& blade, const QColor& hilt) {
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    const double bob = (frame & 1) ? -1.2 : 0.0;
    // Blade
    QPainterPath b;
    b.moveTo(35, 27 + bob);
    b.lineTo(42, 10 + bob);
    b.lineTo(43.5, 7.5 + bob);
    b.lineTo(40.5, 9 + bob);
    b.lineTo(33.5, 26 + bob);
    b.closeSubpath();
    QLinearGradient bg(34, 27 + bob, 43, 8 + bob);
    bg.setColorAt(0.0, blade.darker(115));
    bg.setColorAt(0.5, blade.lighter(120));
    bg.setColorAt(1.0, QColor(255, 255, 255));
    p.setBrush(bg);
    p.setPen(QPen(QColor(52, 58, 68), 0.8));
    p.drawPath(b);
    // Crossguard & grip
    p.setPen(QPen(hilt, 2.6, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(31.5, 25.0 + bob), QPointF(38.0, 27.5 + bob));
    p.setPen(QPen(hilt.darker(150), 2.2));
    p.drawLine(QPointF(34.5, 26.5 + bob), QPointF(33.2, 30.5 + bob));
}

void drawSpriteStaff(QImage& img, int frame, const QColor& wood, const QColor& orb) {
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    const double bob = (frame & 1) ? -1.2 : 0.0;
    p.setPen(QPen(wood.darker(135), 3.0, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(37.5, 8.5 + bob), QPointF(39.0, 42.0));
    p.setPen(QPen(wood.lighter(120), 1.0));
    p.drawLine(QPointF(37.0, 9.0 + bob), QPointF(38.4, 41.0));

    QRadialGradient glow(QPointF(37.5, 8.0 + bob), 7.5);
    glow.setColorAt(0.0, orb.lighter(140));
    glow.setColorAt(0.5, QColor(orb.red(), orb.green(), orb.blue(), 120));
    glow.setColorAt(1.0, QColor(orb.red(), orb.green(), orb.blue(), 0));
    p.setPen(Qt::NoPen);
    p.setBrush(glow);
    p.drawEllipse(QPointF(37.5, 8.0 + bob), 7.5, 7.5);

    p.setBrush(orb);
    p.setPen(QPen(QColor(255, 255, 255, 220), 0.8));
    p.drawEllipse(QPointF(37.5, 8.0 + bob), 3.4, 3.4);
    p.setBrush(Qt::white);
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(36.5, 7.0 + bob), 1.1, 1.1);
}

void drawPortraitFrame(QImage& img, const QColor& bgTop, const QColor& bgBot) {
    QPainter p(&img);
    QLinearGradient bg(0, 0, 0, P);
    bg.setColorAt(0.0, bgTop);
    bg.setColorAt(1.0, bgBot);
    p.fillRect(0, 0, P, P, bg);

    // Subtle radial spotlight behind head
    QRadialGradient spot(QPointF(P / 2.0, P * 0.42), P * 0.48);
    spot.setColorAt(0.0, QColor(255, 240, 200, 48));
    spot.setColorAt(1.0, QColor(0, 0, 0, 95));
    p.fillRect(0, 0, P, P, spot);

    // Double-beveled carved bronze & gold Ultima VI frame
    p.setPen(QPen(QColor(62, 42, 18), 2));
    p.drawRect(1, 1, P - 2, P - 2);
    p.setPen(QPen(QColor(208, 162, 72), 1.5));
    p.drawRect(3, 3, P - 6, P - 6);
    p.setPen(QColor(248, 220, 132));
    p.drawLine(3, 3, P - 4, 3);
    p.drawLine(3, 3, 3, P - 4);
    p.setPen(QColor(112, 78, 30));
    p.drawLine(3, P - 4, P - 4, P - 4);
    p.drawLine(P - 4, 3, P - 4, P - 4);
}

void drawPortraitBust(QImage& img, const QColor& skin, const QColor& hair,
                      const QColor& eyes, const QColor& outfit, const QColor& trim,
                      bool longHair = false, bool beard = false, bool circlet = false,
                      bool hood = false, bool spirit = false, bool elfEars = false) {
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    // Keep painting inside inner bevel frame
    p.setClipRect(4, 4, P - 8, P - 8);

    // Shoulders & layered garment folds
    QLinearGradient og(12, 42, 52, 62);
    og.setColorAt(0.0, outfit.lighter(118));
    og.setColorAt(0.6, outfit);
    og.setColorAt(1.0, outfit.darker(145));
    p.setBrush(og);
    p.setPen(QPen(outfit.darker(190), 1.2));
    p.drawEllipse(QPointF(32, 60), 25, 19);

    // Neck & collar trim
    QLinearGradient ng(25, 42, 39, 52);
    ng.setColorAt(0.0, skin.darker(108));
    ng.setColorAt(1.0, skin.darker(128));
    p.setBrush(ng);
    p.setPen(QPen(skin.darker(160), 0.8));
    p.drawRoundedRect(QRectF(26, 41, 12, 11), 3, 3);

    p.setBrush(trim);
    p.setPen(QPen(trim.darker(160), 0.9));
    QPainterPath collar;
    collar.moveTo(20, 48);
    collar.quadTo(32, 57, 44, 48);
    collar.lineTo(42, 54);
    collar.quadTo(32, 62, 22, 54);
    collar.closeSubpath();
    p.drawPath(collar);
    // Clasp gem
    p.setBrush(QColor(246, 212, 102));
    p.setPen(QPen(QColor(112, 74, 22), 0.8));
    p.drawEllipse(QPointF(32, 53), 3.2, 3.2);
    p.setBrush(spirit ? QColor(148, 244, 255) : QColor(206, 56, 66));
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(32, 53), 1.6, 1.6);

    // Back long hair
    if (longHair) {
        QLinearGradient hbg(16, 20, 48, 56);
        hbg.setColorAt(0.0, hair.darker(108));
        hbg.setColorAt(1.0, hair.darker(150));
        p.setBrush(hbg);
        p.setPen(QPen(hair.darker(190), 1.0));
        p.drawRoundedRect(QRectF(15, 20, 34, 34), 10, 12);
    }

    // Back hood
    if (hood) {
        QRadialGradient hdg(QPointF(32, 28), 21);
        hdg.setColorAt(0.0, outfit);
        hdg.setColorAt(1.0, outfit.darker(175));
        p.setBrush(hdg);
        p.setPen(QPen(QColor(18, 12, 22), 1.2));
        p.drawEllipse(QPointF(32, 28), 19.5, 21.5);
    }

    // Optional elf ears
    if (elfEars) {
        p.setBrush(skin);
        p.setPen(QPen(skin.darker(145), 0.9));
        QPolygonF le, re;
        le << QPointF(19, 28) << QPointF(12, 25) << QPointF(18, 34);
        re << QPointF(45, 28) << QPointF(52, 25) << QPointF(46, 34);
        p.drawPolygon(le);
        p.drawPolygon(re);
    }

    // Face oval with soft volumetric shading
    QRadialGradient fg(QPointF(29, 27), 16.5);
    fg.setColorAt(0.0, skin.lighter(112));
    fg.setColorAt(0.65, skin);
    fg.setColorAt(1.0, skin.darker(122));
    p.setBrush(fg);
    p.setPen(QPen(skin.darker(158), 1.0));
    p.drawEllipse(QPointF(32, 30.5), 13.5, 15.2);

    // Subtle cheek blush
    if (!spirit) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(218, 118, 112, 48));
        p.drawEllipse(QPointF(23.5, 34.5), 3.6, 2.2);
        p.drawEllipse(QPointF(40.5, 34.5), 3.6, 2.2);
    }

    // Sculpted nose
    p.setPen(QPen(skin.darker(136), 1.1, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(32, 28), QPointF(31.2, 34.0));
    p.drawLine(QPointF(30.2, 34.6), QPointF(33.2, 34.6));

    // Expressive detailed eyes
    for (double ex : { 26.0, 38.0 }) {
        p.setBrush(QColor(250, 248, 244));
        p.setPen(QPen(QColor(62, 40, 28), 0.9));
        p.drawEllipse(QPointF(ex, 28.5), 3.2, 2.2);
        p.setBrush(eyes);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(ex, 28.6), 1.8, 1.9);
        p.setBrush(QColor(18, 14, 14));
        p.drawEllipse(QPointF(ex, 28.6), 0.9, 1.0);
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(ex - 0.8, 27.9), 0.65, 0.65);
    }
    // Brows
    p.setPen(QPen(hair.darker(140), 1.7, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(22.5, 25.0), QPointF(29.2, 24.4));
    p.drawLine(QPointF(34.8, 24.4), QPointF(41.5, 25.0));

    // Lips
    p.setPen(QPen(spirit ? QColor(126, 206, 232) : QColor(156, 76, 72), 1.8, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(28.5, 39.2), QPointF(35.5, 39.2));

    // Beard & mustache
    if (beard) {
        QLinearGradient bg(24, 38, 40, 50);
        bg.setColorAt(0.0, hair.lighter(115));
        bg.setColorAt(1.0, hair.darker(125));
        p.setBrush(bg);
        p.setPen(QPen(hair.darker(165), 0.9));
        QPainterPath bp;
        bp.moveTo(19, 34);
        bp.quadTo(22, 49, 32, 50);
        bp.quadTo(42, 49, 45, 34);
        bp.quadTo(39, 40, 32, 39);
        bp.quadTo(25, 40, 19, 34);
        p.drawPath(bp);
        p.setPen(QPen(hair.darker(120), 2.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(26.5, 37.5), QPointF(37.5, 37.5));
    }

    // Top hair strands & glossy highlight
    if (!hood) {
        QPainterPath hp;
        hp.moveTo(17.5, 27);
        hp.cubicTo(15.5, 8, 48.5, 8, 46.5, 27);
        hp.quadTo(41, 18, 32, 20.5);
        hp.quadTo(23, 18, 17.5, 27);
        QLinearGradient hg(18, 10, 46, 28);
        hg.setColorAt(0.0, hair.lighter(134));
        hg.setColorAt(0.45, hair);
        hg.setColorAt(1.0, hair.darker(135));
        p.setBrush(hg);
        p.setPen(QPen(hair.darker(185), 1.0));
        p.drawPath(hp);
        // Gloss sheen arc
        p.setPen(QPen(hair.lighter(155), 1.4, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(22, 13, 20, 10, 30 * 16, 115 * 16);
    }

    // Ornate circlet / crown
    if (circlet) {
        p.setPen(QPen(QColor(242, 206, 98), 2.2));
        p.drawArc(19, 14, 26, 12, 15 * 16, 150 * 16);
        p.setBrush(QColor(112, 232, 255));
        p.setPen(QPen(QColor(255, 245, 200), 1.0));
        QPolygonF gem;
        gem << QPointF(32, 15.5) << QPointF(35, 19.5) << QPointF(32, 23.5) << QPointF(29, 19.5);
        p.drawPolygon(gem);
    }

    // Corner gold rivets on frame
    p.setClipping(false);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(252, 224, 136));
    p.drawEllipse(QPointF(4, 4), 1.8, 1.8);
    p.drawEllipse(QPointF(P - 4, 4), 1.8, 1.8);
    p.drawEllipse(QPointF(4, P - 4), 1.8, 1.8);
    p.drawEllipse(QPointF(P - 4, P - 4), 1.8, 1.8);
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
    QImage img(T, T, QImage::Format_ARGB32);
    img.fill(Qt::transparent);

    switch (type) {
    case TileType::Grass:
        drawGrassBase(img, false, frame);
        break;
    case TileType::TallGrass:
        drawGrassBase(img, true, frame);
        break;
    case TileType::Path:
        drawPathBase(img);
        break;
    case TileType::Cobble:
        drawCobbleBase(img);
        break;
    case TileType::WoodFloor:
        drawWoodFloorBase(img);
        break;
    case TileType::StoneFloor:
        drawStoneFloorBase(img, false);
        break;
    case TileType::DarkFloor:
        drawStoneFloorBase(img, true);
        break;
    case TileType::Sand: {
        paintNoisyRect(img, 0, 0, T, T, QColor(214, 190, 134), 9, 801);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        for (int i = 0; i < 4; ++i) {
            double y = i * 12.0 + 5.0;
            p.setPen(QPen(QColor(186, 158, 102, 115), 1.3));
            p.drawArc(QRectF(-4, y - 3, 28, 7), 0, 180 * 16);
            p.drawArc(QRectF(22, y + 1, 30, 7), 180 * 16, 180 * 16);
        }
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(238, 224, 182, 160));
        p.drawEllipse(QPointF(15, 22), 2.2, 1.4);
        break;
    }
    case TileType::ShallowWater:
        drawWaterTile(img, false, frame);
        break;
    case TileType::DeepWater:
        drawWaterTile(img, true, frame);
        break;
    case TileType::Bridge: {
        paintNoisyRect(img, 0, 8, T, 32, QColor(138, 96, 54), 7, 811);
        QPainter p(&img);
        // Side shadow over transparent water underneath
        p.fillRect(0, 39, T, 5, QColor(0, 0, 0, 78));
        // Timber bridge deck planks
        for (int x = 0; x < T; x += 6) {
            p.fillRect(x, 8, 1, 32, QColor(68, 42, 20, 210));
            p.fillRect(x + 1, 8, 1, 32, QColor(172, 126, 74, 120));
        }
        // Top and bottom handrails + posts
        p.fillRect(0, 5, T, 5, QColor(168, 122, 68));
        p.fillRect(0, 9, T, 2, QColor(82, 52, 26));
        p.fillRect(0, 37, T, 5, QColor(126, 84, 44));
        p.fillRect(0, 41, T, 2, QColor(68, 42, 20));
        for (int px = 4; px < T; px += 20) {
            p.fillRect(px, 3, 5, 9, QColor(98, 64, 32));
            p.fillRect(px + 1, 4, 2, 7, QColor(168, 122, 68));
            p.fillRect(px, 35, 5, 9, QColor(86, 54, 26));
            p.fillRect(px + 1, 36, 2, 7, QColor(148, 102, 54));
        }
        break;
    }
    case TileType::Pier: {
        paintNoisyRect(img, 5, 0, 38, T, QColor(126, 88, 48), 7, 821);
        QPainter p(&img);
        // Pilings standing in water underneath
        p.fillRect(2, 0, 5, T, QColor(58, 36, 18));
        p.fillRect(41, 0, 5, T, QColor(58, 36, 18));
        for (int y = 0; y < T; y += 6) {
            p.fillRect(5, y, 38, 1, QColor(64, 40, 20, 210));
            p.fillRect(5, y + 1, 38, 1, QColor(164, 118, 68, 115));
        }
        // Mooring bollards
        for (int by : { 6, 36 }) {
            p.setBrush(QColor(96, 62, 32));
            p.setPen(QPen(QColor(42, 24, 12), 1.0));
            p.drawRoundedRect(QRectF(2, by, 7, 8), 2, 2);
            p.drawRoundedRect(QRectF(39, by, 7, 8), 2, 2);
        }
        break;
    }
    case TileType::Lava: {
        paintNoisyRect(img, 0, 0, T, T, QColor(112, 24, 12), 10, 831);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        double off = frame * 3.0;
        for (int i = 0; i < 6; ++i) {
            double y = i * 9.0 + 3.0;
            QPainterPath vein;
            vein.moveTo(0, y);
            vein.cubicTo(14 + off, y - 5, 30 - off, y + 5, T, y);
            p.setPen(QPen(QColor(238, 92, 22, 210), 4.0));
            p.drawPath(vein);
            p.setPen(QPen(QColor(255, 204, 68, 225), 1.8));
            p.drawPath(vein);
        }
        break;
    }
    case TileType::CarpetRed: {
        paintNoisyRect(img, 3, 3, T - 6, T - 6, QColor(138, 28, 34), 6, 841);
        QPainter p(&img);
        p.setPen(QPen(QColor(226, 188, 92), 2.0));
        p.drawRect(6, 6, T - 12, T - 12);
        p.setPen(QPen(QColor(186, 48, 52), 1.0));
        p.drawRect(9, 9, T - 18, T - 18);
        p.setBrush(QColor(238, 202, 102));
        p.setPen(Qt::NoPen);
        QPolygonF d; d << QPointF(24, 16) << QPointF(32, 24) << QPointF(24, 32) << QPointF(16, 24);
        p.drawPolygon(d);
        p.setBrush(QColor(148, 28, 36));
        QPolygonF d2; d2 << QPointF(24, 20) << QPointF(28, 24) << QPointF(24, 28) << QPointF(20, 24);
        p.drawPolygon(d2);
        break;
    }
    case TileType::CarpetBlue: {
        paintNoisyRect(img, 3, 3, T - 6, T - 6, QColor(34, 64, 126), 6, 851);
        QPainter p(&img);
        p.setPen(QPen(QColor(216, 224, 242), 2.0));
        p.drawRect(6, 6, T - 12, T - 12);
        p.setBrush(QColor(232, 208, 126));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(24, 24), 6.5, 6.5);
        p.setBrush(QColor(34, 64, 126));
        p.drawEllipse(QPointF(26, 22.5), 5.2, 5.2);
        break;
    }
    case TileType::Altar: {
        paintNoisyRect(img, 4, 6, 40, 34, QColor(78, 22, 38), 6, 861);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setBrush(QColor(0, 0, 0, 120));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(4, 40, 40, 5), 3, 3);
        p.setPen(QPen(QColor(214, 162, 72), 2.0));
        p.drawRect(6, 8, 36, 30);
        QColor pulse = (frame % 2 == 0) ? QColor(246, 98, 146) : QColor(255, 198, 108);
        QRadialGradient g(QPointF(24, 23), 13);
        g.setColorAt(0.0, pulse);
        g.setColorAt(0.55, QColor(168, 28, 68, 160));
        g.setColorAt(1.0, QColor(120, 18, 46, 0));
        p.setBrush(g);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(24, 23), 13, 13);
        // Eclipse crescent sigil
        p.setBrush(QColor(255, 228, 168));
        p.drawEllipse(QPointF(24, 23), 6, 6);
        p.setBrush(QColor(34, 12, 24));
        p.drawEllipse(QPointF(26.5, 21.5), 5.0, 5.0);
        break;
    }
    case TileType::StoneWall:
        drawObliqueWallBase(img, QColor(156, 144, 126), QColor(112, 102, 86), QColor(52, 46, 38), QColor(196, 184, 164), false);
        break;
    case TileType::WoodWall: {
        // Tudor-style timber-framed plaster wall (classic Ultima VI village building!)
        drawObliqueWallBase(img, QColor(138, 92, 52), QColor(216, 202, 174), QColor(62, 40, 22), QColor(172, 120, 72), false);
        QPainter p(&img);
        // Dark oak cross-beams on front plaster
        p.fillRect(0, 21, 5, 27, QColor(92, 58, 30));
        p.fillRect(43, 21, 5, 27, QColor(92, 58, 30));
        p.fillRect(21, 21, 5, 27, QColor(92, 58, 30));
        p.fillRect(0, 32, T, 4, QColor(92, 58, 30));
        p.fillRect(0, 44, T, 4, QColor(78, 48, 24));
        // Diagonal Tudor braces
        p.setPen(QPen(QColor(84, 52, 26), 3.0));
        p.drawLine(5, 32, 20, 22);
        p.drawLine(42, 32, 27, 22);
        // Tiny warm leaded window pane on upper-right bay
        p.fillRect(28, 23, 12, 8, QColor(246, 208, 118));
        p.setPen(QPen(QColor(72, 44, 22), 1.2));
        p.drawRect(28, 23, 12, 8);
        p.drawLine(34, 23, 34, 31);
        p.drawLine(28, 27, 40, 27);
        break;
    }
    case TileType::DungeonWall:
        drawObliqueWallBase(img, QColor(76, 72, 84), QColor(52, 48, 58), QColor(20, 18, 24), QColor(108, 102, 118), true);
        break;
    case TileType::RoofRed:
        drawShingleRoof(img, QColor(138, 48, 34), QColor(178, 72, 50), QColor(78, 24, 18));
        break;
    case TileType::RoofBlue:
        drawShingleRoof(img, QColor(44, 72, 122), QColor(78, 116, 174), QColor(24, 42, 76));
        break;
    case TileType::Tree: {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        // Dappled ground shadow
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 95));
        p.drawEllipse(QPointF(26, 41), 16, 6.5);
        // Gnarled oak trunk
        QLinearGradient tr(19, 28, 29, 42);
        tr.setColorAt(0.0, QColor(134, 88, 48));
        tr.setColorAt(1.0, QColor(72, 44, 22));
        p.setBrush(tr);
        p.setPen(QPen(QColor(42, 24, 12), 1.0));
        QPainterPath tk;
        tk.moveTo(20, 26); tk.lineTo(28, 26); tk.lineTo(30, 42); tk.lineTo(18, 42); tk.closeSubpath();
        p.drawPath(tk);
        // Rich multi-cluster oak canopy
        const struct Cluster { double x, y, r; QColor c; } clusters[] = {
            {15, 22, 11, QColor(28, 72, 28)}, {33, 22, 11, QColor(26, 68, 26)},
            {24, 24, 13, QColor(34, 84, 34)}, {17, 16, 11, QColor(46, 108, 42)},
            {31, 16, 10, QColor(42, 98, 38)}, {24, 12, 12, QColor(58, 126, 48)},
            {20, 10, 7.5, QColor(88, 156, 62)}, {28, 11, 6.5, QColor(76, 144, 56)}
        };
        for (const auto& cl : clusters) {
            p.setBrush(cl.c);
            p.setPen(QPen(cl.c.darker(145), 0.7));
            p.drawEllipse(QPointF(cl.x, cl.y), cl.r, cl.r * 0.86);
        }
        break;
    }
    case TileType::PineTree: {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 95));
        p.drawEllipse(QPointF(26, 42), 14, 5.5);
        p.setBrush(QColor(92, 56, 30));
        p.drawRect(21, 34, 6, 9);
        for (int tier = 0; tier < 4; ++tier) {
            double topY = 3.0 + tier * 7.5;
            double botY = topY + 14.0;
            double halfW = 8.0 + tier * 4.5;
            QPolygonF tri;
            tri << QPointF(24, topY) << QPointF(24 - halfW, botY) << QPointF(24 + halfW, botY);
            QLinearGradient pg(24 - halfW, topY, 24 + halfW, botY);
            pg.setColorAt(0.0, QColor(68, 124, 74));
            pg.setColorAt(0.5, QColor(36, 82, 48));
            pg.setColorAt(1.0, QColor(18, 48, 30));
            p.setBrush(pg);
            p.setPen(QPen(QColor(14, 34, 20), 0.9));
            p.drawPolygon(tri);
        }
        break;
    }
    case TileType::Bush: {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 80));
        p.drawEllipse(QPointF(25, 36), 14, 5);
        p.setBrush(QColor(28, 72, 30));
        p.drawEllipse(QPointF(17, 29), 9, 8);
        p.drawEllipse(QPointF(31, 29), 9, 8);
        p.setBrush(QColor(48, 112, 44));
        p.drawEllipse(QPointF(24, 24), 11, 9);
        p.setBrush(QColor(78, 148, 60));
        p.drawEllipse(QPointF(21, 21), 6, 4.5);
        // Wild berries
        p.setBrush(QColor(218, 56, 68));
        for (const QPointF& bp : { QPointF(17, 26), QPointF(29, 23), QPointF(24, 30), QPointF(33, 30) }) {
            p.drawEllipse(bp, 1.8, 1.8);
        }
        break;
    }
    case TileType::Mountain: {
        paintNoisyRect(img, 0, 0, T, T, QColor(68, 62, 54), 8, 871);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        QPolygonF left, right, snow;
        left << QPointF(24, 2) << QPointF(1, 47) << QPointF(26, 47);
        right << QPointF(24, 2) << QPointF(26, 47) << QPointF(47, 47);
        QLinearGradient lg(4, 2, 24, 47);
        lg.setColorAt(0.0, QColor(156, 146, 132));
        lg.setColorAt(1.0, QColor(88, 80, 68));
        p.setBrush(lg); p.setPen(QPen(QColor(48, 42, 36), 0.9)); p.drawPolygon(left);
        QLinearGradient rg(24, 2, 47, 47);
        rg.setColorAt(0.0, QColor(92, 84, 74));
        rg.setColorAt(1.0, QColor(48, 42, 36));
        p.setBrush(rg); p.drawPolygon(right);
        snow << QPointF(24, 2) << QPointF(15, 18) << QPointF(21, 14) << QPointF(25, 20) << QPointF(32, 16);
        p.setBrush(QColor(228, 228, 224)); p.setPen(Qt::NoPen); p.drawPolygon(snow);
        break;
    }
    case TileType::Fence: {
        QPainter p(&img);
        p.fillRect(0, 34, T, 4, QColor(0, 0, 0, 65));
        p.fillRect(0, 19, T, 5, QColor(148, 102, 56));
        p.fillRect(0, 19, T, 2, QColor(186, 138, 82));
        p.fillRect(0, 29, T, 5, QColor(128, 86, 46));
        for (int fx : { 6, 22, 38 }) {
            p.fillRect(fx, 11, 5, 29, QColor(112, 74, 38));
            p.fillRect(fx + 1, 11, 2, 29, QColor(168, 120, 68));
        }
        break;
    }
    case TileType::Table: {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(4, 36, 40, 6, QColor(0, 0, 0, 80));
        // Legs
        p.fillRect(6, 30, 5, 11, QColor(82, 48, 24));
        p.fillRect(37, 30, 5, 11, QColor(82, 48, 24));
        // Bare tabletop so MapObjects and MapItems stack cleanly on top
        QLinearGradient tg(4, 10, 44, 30);
        tg.setColorAt(0.0, QColor(178, 122, 68));
        tg.setColorAt(1.0, QColor(128, 82, 42));
        p.setBrush(tg);
        p.setPen(QPen(QColor(68, 42, 18), 1.2));
        p.drawRoundedRect(QRectF(4, 10, 40, 21), 2.5, 2.5);
        p.setPen(QPen(QColor(112, 70, 34, 95), 0.9));
        p.drawLine(6, 17, 42, 17);
        p.drawLine(6, 24, 42, 24);
        break;
    }
    case TileType::Counter: {
        paintNoisyRect(img, 0, 14, T, 24, QColor(102, 64, 34), 5, 881);
        paintNoisyRect(img, 0, 10, T, 10, QColor(168, 118, 66), 5, 882);
        QPainter p(&img);
        p.fillRect(0, 19, T, 2, QColor(58, 34, 16));
        p.fillRect(0, 36, T, 5, QColor(0, 0, 0, 82));
        break;
    }
    case TileType::DoorClosed: {
        {
            QPainter frameP(&img);
            frameP.setRenderHint(QPainter::Antialiasing, true);
            frameP.setBrush(QColor(72, 46, 24));
            frameP.setPen(QPen(QColor(34, 20, 10), 1.2));
            frameP.drawRoundedRect(QRectF(5, 2, 38, 44), 6, 6);
        }
        paintNoisyRect(img, 9, 5, 30, 39, QColor(134, 86, 42), 6, 891);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        for (int sx : { 16, 24, 32 }) p.fillRect(sx, 5, 1, 39, QColor(72, 42, 18));
        // Forged iron straps + brass ring handle
        p.fillRect(8, 14, 32, 4, QColor(56, 56, 64));
        p.fillRect(8, 32, 32, 4, QColor(56, 56, 64));
        p.setBrush(QColor(238, 196, 82));
        p.setPen(QPen(QColor(98, 66, 18), 1.0));
        p.drawEllipse(QPointF(33, 25), 3.6, 3.6);
        break;
    }
    case TileType::DoorOpen: {
        QPainter p(&img);
        p.fillRect(2, 2, 9, 44, QColor(118, 76, 36));
        p.fillRect(4, 2, 2, 44, QColor(168, 118, 68));
        p.fillRect(2, 2, 44, 5, QColor(68, 44, 22));
        break;
    }
    case TileType::PortcullisClosed: {
        QPainter p(&img);
        p.fillRect(0, 4, T, 5, QColor(52, 54, 64));
        p.fillRect(0, 22, T, 5, QColor(52, 54, 64));
        p.fillRect(0, 38, T, 5, QColor(52, 54, 64));
        for (int x = 5; x < T; x += 9) {
            p.fillRect(x, 0, 5, T, QColor(74, 78, 92));
            p.fillRect(x + 1, 0, 2, T, QColor(142, 148, 166));
        }
        break;
    }
    case TileType::PortcullisOpen: {
        QPainter p(&img);
        p.fillRect(0, 2, T, 5, QColor(92, 96, 112));
        break;
    }
    case TileType::ChestClosed: {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 105));
        p.drawEllipse(QPointF(24, 39), 17, 5.5);
        // Domed oak chest
        QLinearGradient cg(9, 14, 9, 38);
        cg.setColorAt(0.0, QColor(178, 118, 56));
        cg.setColorAt(0.5, QColor(138, 86, 36));
        cg.setColorAt(1.0, QColor(92, 54, 22));
        p.setBrush(cg);
        p.setPen(QPen(QColor(52, 28, 10), 1.3));
        p.drawRoundedRect(QRectF(8, 15, 32, 24), 4, 4);
        // Brass bands & keyhole clasp
        p.fillRect(8, 25, 32, 3, QColor(226, 184, 78));
        p.fillRect(11, 15, 3, 24, QColor(216, 174, 68));
        p.fillRect(34, 15, 3, 24, QColor(216, 174, 68));
        p.setBrush(QColor(250, 218, 98));
        p.setPen(QPen(QColor(112, 76, 18), 1.0));
        p.drawRoundedRect(QRectF(21, 22, 6, 9), 1.5, 1.5);
        p.fillRect(23, 25, 2, 4, QColor(42, 26, 12));
        break;
    }
    case TileType::ChestOpen: {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setBrush(QColor(102, 62, 28));
        p.setPen(QPen(QColor(48, 28, 12), 1.1));
        p.drawRoundedRect(QRectF(8, 8, 32, 13), 3, 3);
        p.setBrush(QColor(82, 48, 20));
        p.drawRect(QRectF(8, 21, 32, 17));
        p.fillRect(11, 23, 26, 10, QColor(22, 14, 8));
        p.fillRect(8, 21, 3, 17, QColor(212, 172, 66));
        p.fillRect(37, 21, 3, 17, QColor(212, 172, 66));
        break;
    }
    case TileType::TorchWall: {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        // Wrought-iron sconce + wooden torch overlaid transparently onto any wall
        p.setBrush(QColor(0, 0, 0, 90));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(24, 38), 5.0, 2.5);
        p.fillRect(22, 24, 4, 15, QColor(122, 76, 36));
        p.fillRect(20, 22, 8, 4, QColor(62, 58, 66));
        drawFlame(p, 24.0, 21.0, 0.92, frame);
        break;
    }
    case TileType::Campfire: {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        // Subtle alpha ground shadow under firepit ring
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 80));
        p.drawEllipse(QPointF(24, 31), 17, 10.5);
        // Ring of river stones
        for (int i = 0; i < 8; ++i) {
            double a = i * (M_PI * 0.25);
            double sx = 24 + std::cos(a) * 14;
            double sy = 28 + std::sin(a) * 9;
            p.setBrush(vary(QColor(118, 110, 98), (i % 2) * 14));
            p.setPen(QPen(QColor(52, 46, 38), 0.9));
            p.drawEllipse(QPointF(sx, sy), 4.6, 3.6);
        }
        // Charred pit & crossed logs
        p.setBrush(QColor(42, 28, 18));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(24, 28), 11, 6.5);
        p.setPen(QPen(QColor(118, 72, 36), 4.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(14, 31, 34, 25);
        p.drawLine(14, 25, 34, 31);
        drawFlame(p, 24.0, 26.0, 1.35, frame);
        break;
    }
    case TileType::Bed: {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(6, 4, 36, 42, QColor(92, 56, 28));
        p.setBrush(QColor(242, 238, 228));
        p.setPen(QPen(QColor(156, 146, 128), 0.9));
        p.drawRoundedRect(QRectF(9, 7, 30, 11), 3, 3);
        QLinearGradient blk(9, 18, 9, 43);
        blk.setColorAt(0.0, QColor(174, 54, 58));
        blk.setColorAt(1.0, QColor(116, 30, 34));
        p.setBrush(blk);
        p.setPen(QPen(QColor(72, 18, 20), 1.0));
        p.drawRoundedRect(QRectF(9, 18, 30, 25), 2.5, 2.5);
        p.fillRect(9, 18, 30, 6, QColor(232, 204, 146));
        break;
    }
    case TileType::Signpost: {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setBrush(QColor(0, 0, 0, 80));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(25, 41), 10, 4);
        p.fillRect(21, 20, 6, 22, QColor(98, 62, 32));
        p.setBrush(QColor(168, 120, 68));
        p.setPen(QPen(QColor(68, 42, 18), 1.1));
        p.drawRoundedRect(QRectF(6, 9, 36, 16), 2, 2);
        p.setPen(QPen(QColor(72, 46, 22), 1.5));
        p.drawLine(11, 14, 37, 14);
        p.drawLine(11, 19, 31, 19);
        break;
    }
    case TileType::Boat: {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setBrush(QColor(0, 0, 0, 80));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(25, 34), 20, 9);
        QLinearGradient hull(6, 22, 42, 38);
        hull.setColorAt(0.0, QColor(156, 106, 56));
        hull.setColorAt(1.0, QColor(92, 58, 28));
        p.setBrush(hull);
        p.setPen(QPen(QColor(48, 28, 12), 1.2));
        p.drawEllipse(QPointF(24, 30), 19, 10);
        p.setBrush(QColor(186, 134, 78));
        p.drawEllipse(QPointF(24, 28), 15, 7);
        p.fillRect(22, 6, 4, 23, QColor(88, 56, 26));
        double billow = std::sin(frame * M_PI * 0.5) * 2.0;
        QPainterPath sail;
        sail.moveTo(26, 7);
        sail.quadTo(42 + billow, 14, 39, 25);
        sail.lineTo(26, 25);
        sail.closeSubpath();
        p.setBrush(QColor(246, 238, 218));
        p.setPen(QPen(QColor(158, 138, 108), 1.0));
        p.drawPath(sail);
        break;
    }
    case TileType::LeverOff:
    case TileType::LeverOn: {
        bool on = (type == TileType::LeverOn);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setBrush(QColor(92, 90, 98));
        p.setPen(QPen(QColor(32, 30, 36), 1.2));
        p.drawRoundedRect(QRectF(10, 28, 28, 13), 3, 3);
        p.fillRect(16, 31, 16, 4, QColor(28, 26, 32));
        double tx = on ? 34.0 : 14.0;
        p.setPen(QPen(QColor(198, 202, 212), 4.0, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(24, 32), QPointF(tx, 14));
        p.setBrush(on ? QColor(92, 238, 146) : QColor(226, 72, 68));
        p.setPen(QPen(QColor(42, 42, 48), 1.0));
        p.drawEllipse(QPointF(tx, 13), 5.2, 5.2);
        break;
    }
    case TileType::MoonStatueOff:
    case TileType::MoonStatueOn: {
        bool lit = (type == TileType::MoonStatueOn);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 95));
        p.drawEllipse(QPointF(25, 41), 15, 5.5);
        // Marble pedestal & obelisk
        p.setBrush(QColor(138, 142, 152));
        p.setPen(QPen(QColor(68, 72, 82), 1.1));
        p.drawRoundedRect(QRectF(10, 31, 28, 11), 2, 2);
        QLinearGradient mg(14, 8, 34, 32);
        mg.setColorAt(0.0, QColor(196, 202, 216));
        mg.setColorAt(1.0, QColor(126, 134, 150));
        p.setBrush(mg);
        p.drawRoundedRect(QRectF(15, 13, 18, 20), 4, 4);
        if (lit) {
            QRadialGradient aura(QPointF(24, 12), 16 + (frame % 2) * 2);
            aura.setColorAt(0.0, QColor(172, 246, 255, 220));
            aura.setColorAt(0.5, QColor(92, 198, 255, 100));
            aura.setColorAt(1.0, QColor(92, 198, 255, 0));
            p.setBrush(aura);
            p.setPen(Qt::NoPen);
            p.drawEllipse(QPointF(24, 12), 16, 16);
        }
        p.setBrush(lit ? QColor(148, 242, 255) : QColor(74, 82, 100));
        p.setPen(QPen(lit ? Qt::white : QColor(42, 46, 58), 1.0));
        p.drawEllipse(QPointF(24, 12), 7.2, 7.2);
        break;
    }
    case TileType::SevenStarPillarOff:
    case TileType::SevenStarPillarOn: {
        bool lit = (type == TileType::SevenStarPillarOn);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 115));
        p.drawEllipse(QPointF(25, 42), 14, 5.5);
        QLinearGradient pg(13, 4, 35, 42);
        pg.setColorAt(0.0, QColor(156, 152, 174));
        pg.setColorAt(0.5, QColor(108, 104, 126));
        pg.setColorAt(1.0, QColor(68, 64, 82));
        p.setBrush(pg);
        p.setPen(QPen(QColor(34, 30, 44), 1.2));
        p.drawRoundedRect(QRectF(14, 4, 20, 37), 3, 3);
        if (lit) {
            QRadialGradient aura(QPointF(24, 20), 18);
            aura.setColorAt(0.0, QColor(255, 224, 96, 150));
            aura.setColorAt(1.0, QColor(255, 186, 52, 0));
            p.setBrush(aura);
            p.setPen(Qt::NoPen);
            p.drawEllipse(QPointF(24, 20), 18, 18);
        }
        const QColor rune = lit ? ((frame % 2 == 0) ? QColor(255, 232, 112) : QColor(255, 250, 206))
                                : QColor(58, 52, 74);
        p.setBrush(rune);
        p.setPen(Qt::NoPen);
        for (double ry : { 11.0, 20.0, 29.0 }) {
            QPolygonF star;
            star << QPointF(24, ry - 3.5) << QPointF(27.5, ry) << QPointF(24, ry + 3.5) << QPointF(20.5, ry);
            p.drawPolygon(star);
        }
        break;
    }
    case TileType::MistBarrier: {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        // Translucent swirling mist barrier with transparent edges so ground peeks through
        QRadialGradient baseFog(QPointF(24, 24), 25);
        baseFog.setColorAt(0.0, QColor(186, 214, 242, 165));
        baseFog.setColorAt(0.7, QColor(148, 186, 224, 115));
        baseFog.setColorAt(1.0, QColor(148, 186, 224, 0));
        p.fillRect(0, 0, T, T, baseFog);
        double shift = frame * 6.0;
        for (int i = 0; i < 6; ++i) {
            double cx = std::fmod(i * 14.0 + shift, 56.0) - 4.0;
            double cy = 8.0 + (i % 3) * 14.0;
            QRadialGradient mg(QPointF(cx, cy), 14);
            mg.setColorAt(0.0, QColor(238, 246, 255, 175));
            mg.setColorAt(1.0, QColor(168, 208, 242, 0));
            p.setBrush(mg);
            p.setPen(Qt::NoPen);
            p.drawEllipse(QPointF(cx, cy), 14, 10);
        }
        break;
    }
    case TileType::Portal: {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        double pulse = (frame % 2 == 0) ? 1.0 : 0.88;
        QRadialGradient pg(QPointF(24, 24), 21 * pulse);
        pg.setColorAt(0.0, QColor(246, 250, 255, 255));
        pg.setColorAt(0.35, QColor(112, 208, 255, 235));
        pg.setColorAt(0.7, QColor(138, 92, 242, 165));
        pg.setColorAt(1.0, QColor(88, 48, 186, 0));
        p.setBrush(pg);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(24, 24), 21 * pulse, 18 * pulse);
        p.setPen(QPen(QColor(218, 244, 255, 200), 1.6));
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(9, 11, 30, 26), frame * 90 * 16, 240 * 16);
        break;
    }
    case TileType::StairsDown: {
        QPainter p(&img);
        p.fillRect(5, 5, 38, 38, QColor(14, 12, 18));
        for (int i = 0; i < 6; ++i) {
            int shade = 128 - i * 19;
            p.fillRect(7, 6 + i * 6, 34, 5, QColor(shade, shade - 2, shade + 6));
            p.fillRect(7, 6 + i * 6, 34, 1, QColor(shade + 24, shade + 22, shade + 28));
        }
        p.setPen(QPen(QColor(96, 92, 108), 1.5));
        p.drawRect(5, 5, 38, 38);
        break;
    }
    case TileType::StairsUp: {
        QPainter p(&img);
        for (int i = 0; i < 6; ++i) {
            int shade = 68 + i * 24;
            p.fillRect(7, 6 + i * 6, 34, 5, QColor(shade, shade - 6, shade - 14));
            p.fillRect(7, 6 + i * 6, 34, 1, QColor(qMin(255, shade + 28), qMin(255, shade + 20), qMin(255, shade + 10)));
        }
        p.setPen(QPen(QColor(156, 146, 130), 1.5));
        p.drawRect(5, 5, 38, 38);
        break;
    }
    case TileType::Count:
        break;
    }

    return QPixmap::fromImage(img);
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
    QImage img(S, S, QImage::Format_ARGB32);
    img.fill(Qt::transparent);

    const QColor skin(236, 196, 158);
    const QColor fairSkin(244, 210, 180);
    const QColor paleSkin(220, 210, 206);

    if (id == QStringLiteral("rowan")) {
        drawFineHumanoid(img, frame, QColor(82, 50, 26), skin, QColor(44, 98, 172), QColor(224, 186, 82), QColor(68, 52, 38), QColor(30, 72, 128));
        drawSpriteSword(img, frame, QColor(216, 232, 248), QColor(232, 190, 78));
    } else if (id == QStringLiteral("lyra")) {
        drawFineHumanoid(img, frame, QColor(44, 68, 128), fairSkin, QColor(218, 234, 248), QColor(112, 204, 238), QColor(72, 112, 168), QColor(126, 198, 238), true, false, QColor(), true);
        drawSpriteStaff(img, frame, QColor(186, 154, 108), QColor(118, 232, 255));
    } else if (id == QStringLiteral("seraphina") || id == QStringLiteral("seraphina_duel")) {
        drawFineHumanoid(img, frame, QColor(172, 44, 48), fairSkin, QColor(176, 36, 44), QColor(242, 202, 86), QColor(92, 30, 38), QColor(128, 22, 34), true, false, QColor(), true);
        drawSpriteSword(img, frame, QColor(244, 228, 164), QColor(224, 168, 56));
    } else if (id == QStringLiteral("pippa")) {
        drawFineHumanoid(img, frame, QColor(152, 92, 36), skin, QColor(52, 134, 70), QColor(226, 194, 88), QColor(78, 56, 32), QColor(36, 96, 48), true, false, QColor(), true);
        drawSpriteStaff(img, frame, QColor(118, 82, 38), QColor(122, 246, 142));
    } else if (id == QStringLiteral("innkeeper")) {
        drawFineHumanoid(img, frame, QColor(136, 92, 60), skin, QColor(162, 92, 58), QColor(238, 228, 204), QColor(82, 56, 38), QColor(), true, false, QColor(), true);
    } else if (id == QStringLiteral("sword_saint")) {
        drawFineHumanoid(img, frame, QColor(206, 202, 196), skin, QColor(106, 80, 54), QColor(216, 182, 96), QColor(62, 46, 32), QColor(76, 56, 38));
        drawSpriteSword(img, frame, QColor(198, 236, 255), QColor(206, 168, 76));
    } else if (id == QStringLiteral("priestess")) {
        drawFineHumanoid(img, frame, QColor(224, 226, 236), fairSkin, QColor(224, 212, 178), QColor(208, 166, 68), QColor(148, 132, 102), QColor(96, 72, 136), true, false, QColor(), true);
        drawSpriteStaff(img, frame, QColor(218, 188, 112), QColor(255, 232, 136));
    } else if (id == QStringLiteral("ferryman")) {
        drawFineHumanoid(img, frame, QColor(92, 74, 58), skin.darker(108), QColor(52, 92, 124), QColor(192, 162, 96), QColor(54, 46, 40), QColor(), false, false, QColor(98, 68, 40));
    } else if (id == QStringLiteral("guard")) {
        drawFineHumanoid(img, frame, QColor(126, 132, 148), skin, QColor(148, 156, 172), QColor(196, 62, 54), QColor(86, 92, 104), QColor(), false, false, QColor(172, 180, 198));
        drawSpriteSword(img, frame, QColor(214, 222, 236), QColor(186, 148, 62));
    } else if (id == QStringLiteral("merchant")) {
        drawFineHumanoid(img, frame, QColor(84, 52, 32), skin, QColor(142, 100, 44), QColor(242, 208, 92), QColor(74, 52, 34), QColor(), false, false, QColor(122, 42, 48));
    } else if (id == QStringLiteral("cultist") || id == QStringLiteral("cult_acolyte")) {
        drawFineHumanoid(img, frame, QColor(36, 22, 44), paleSkin, QColor(72, 28, 66), QColor(204, 58, 82), QColor(34, 18, 38), QColor(48, 18, 48), false, true, QColor(58, 22, 54));
    } else if (id == QStringLiteral("soul")) {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        double bob = (frame & 1) ? -2.0 : 0.0;
        QRadialGradient g(QPointF(24, 24 + bob), 18);
        g.setColorAt(0.0, QColor(220, 250, 255, 240));
        g.setColorAt(0.5, QColor(96, 204, 242, 170));
        g.setColorAt(1.0, QColor(48, 132, 196, 0));
        p.setBrush(g); p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(24, 24 + bob), 16, 19);
        p.setBrush(QColor(22, 72, 118));
        p.drawEllipse(QPointF(20, 19 + bob), 2.0, 2.2);
        p.drawEllipse(QPointF(28, 19 + bob), 2.0, 2.2);
    } else if (id == QStringLiteral("bramble_sprite")) {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        double bob = (frame & 1) ? -1.5 : 0.0;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 95));
        p.drawEllipse(QPointF(24, 41), 12, 4);
        p.setBrush(QColor(46, 128, 52)); p.setPen(QPen(QColor(22, 62, 26), 1.0));
        p.drawEllipse(QPointF(24, 25 + bob), 13, 12);
        p.setBrush(QColor(92, 186, 76));
        p.drawEllipse(QPointF(22, 21 + bob), 8, 7);
        p.setBrush(QColor(255, 224, 72)); p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(19, 24 + bob), 2.2, 2.2);
        p.drawEllipse(QPointF(29, 24 + bob), 2.2, 2.2);
        p.setBrush(QColor(228, 62, 88));
        p.drawEllipse(QPointF(24, 11 + bob), 4.5, 3.0);
    } else if (id == QStringLiteral("dire_wolf")) {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        double bob = (frame & 1) ? -1.2 : 0.0;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 100));
        p.drawEllipse(QPointF(24, 40), 16, 4.5);
        p.setBrush(QColor(92, 88, 98)); p.setPen(QPen(QColor(34, 32, 38), 1.1));
        p.drawEllipse(QPointF(22, 26 + bob), 13, 8.5);
        p.drawEllipse(QPointF(34, 19 + bob), 7.5, 6.8);
        p.drawRect(QRectF(13, 30 + bob, 4.5, 10));
        p.drawRect(QRectF(27, 30 + bob, 4.5, 10));
        p.setBrush(QColor(250, 78, 62)); p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(36.5, 17.5 + bob), 1.6, 1.6);
        QPolygonF ear; ear << QPointF(30, 14 + bob) << QPointF(32, 7 + bob) << QPointF(35, 13 + bob);
        p.setBrush(QColor(72, 68, 78)); p.drawPolygon(ear);
    } else if (id == QStringLiteral("crypt_wraith")) {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        double bob = (frame & 1) ? -2.0 : 0.0;
        QLinearGradient wg(12, 6 + bob, 36, 44 + bob);
        wg.setColorAt(0.0, QColor(68, 52, 96, 235));
        wg.setColorAt(1.0, QColor(28, 18, 46, 195));
        p.setBrush(wg); p.setPen(QPen(QColor(18, 12, 30), 1.1));
        p.drawEllipse(QPointF(24, 24 + bob), 13, 17);
        p.setBrush(QColor(152, 248, 255)); p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(20, 16 + bob), 2.2, 2.0);
        p.drawEllipse(QPointF(28, 16 + bob), 2.2, 2.0);
        p.end();
        drawSpriteSword(img, frame, QColor(156, 232, 255), QColor(92, 74, 136));
    } else if (id == QStringLiteral("gargoyle")) {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        double bob = (frame & 1) ? -1.5 : 0.0;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 105));
        p.drawEllipse(QPointF(24, 42), 14, 4.5);
        p.setBrush(QColor(86, 80, 94)); p.setPen(QPen(QColor(34, 30, 40), 1.1));
        QPolygonF lw, rw;
        lw << QPointF(16, 22 + bob) << QPointF(3, 10 + bob) << QPointF(7, 30 + bob);
        rw << QPointF(32, 22 + bob) << QPointF(45, 10 + bob) << QPointF(41, 30 + bob);
        p.drawPolygon(lw); p.drawPolygon(rw);
        p.setBrush(QColor(126, 120, 134));
        p.drawRoundedRect(QRectF(15, 14 + bob, 18, 24), 5, 5);
        p.drawEllipse(QPointF(24, 12 + bob), 7.5, 6.5);
        p.setBrush(QColor(255, 92, 58)); p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(21.5, 12 + bob), 1.8, 1.5);
        p.drawEllipse(QPointF(26.5, 12 + bob), 1.8, 1.5);
    } else if (id == QStringLiteral("serpent_warden")) {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        double sway = (frame & 1) ? 1.8 : -1.2;
        p.setBrush(QColor(0, 0, 0, 110)); p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(24, 41), 16, 5);
        p.setBrush(QColor(38, 118, 94)); p.setPen(QPen(QColor(16, 52, 40), 1.2));
        p.drawEllipse(QPointF(24, 33), 15, 9);
        p.setBrush(QColor(56, 162, 124));
        p.drawRoundedRect(QRectF(18 + sway, 14, 12, 20), 5, 5);
        p.drawEllipse(QPointF(24 + sway, 12), 9, 8);
        p.setBrush(QColor(255, 224, 68)); p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(21 + sway, 11), 2.0, 1.8);
        p.drawEllipse(QPointF(27 + sway, 11), 2.0, 1.8);
        p.end();
        drawSpriteStaff(img, frame, QColor(72, 96, 62), QColor(224, 108, 255));
    } else if (id == QStringLiteral("inquisitor_archon")) {
        drawFineHumanoid(img, frame, QColor(42, 26, 52), paleSkin, QColor(102, 22, 56), QColor(242, 202, 86), QColor(48, 16, 36), QColor(68, 12, 38), false, false, QColor(126, 28, 62));
        drawSpriteSword(img, frame, QColor(255, 118, 152), QColor(242, 202, 76));
    } else if (id == QStringLiteral("malakor")) {
        drawFineHumanoid(img, frame, QColor(228, 224, 238), paleSkin, QColor(74, 16, 50), QColor(252, 208, 86), QColor(38, 10, 28), QColor(48, 8, 34));
        drawSpriteStaff(img, frame, QColor(88, 36, 62), QColor(255, 72, 118));
    } else if (id == QStringLiteral("leviathan")) {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        double wave = (frame & 1) ? -1.5 : 1.0;
        p.setBrush(QColor(16, 56, 108, 190)); p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(24, 39), 21, 7);
        QLinearGradient lg(6, 6, 42, 38);
        lg.setColorAt(0.0, QColor(52, 152, 188));
        lg.setColorAt(1.0, QColor(20, 72, 112));
        p.setBrush(lg); p.setPen(QPen(QColor(12, 38, 68), 1.4));
        p.drawEllipse(QPointF(24, 24 + wave), 17, 15);
        // Crest fins
        QPolygonF lf, rf;
        lf << QPointF(10, 20 + wave) << QPointF(3, 8 + wave) << QPointF(14, 12 + wave);
        rf << QPointF(38, 20 + wave) << QPointF(45, 8 + wave) << QPointF(34, 12 + wave);
        p.setBrush(QColor(96, 208, 224)); p.drawPolygon(lf); p.drawPolygon(rf);
        p.setBrush(QColor(255, 92, 62)); p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(18, 20 + wave), 3.0, 2.4);
        p.drawEllipse(QPointF(30, 20 + wave), 3.0, 2.4);
        p.setBrush(QColor(18, 22, 36));
        p.drawRoundedRect(QRectF(16, 27 + wave, 16, 6), 2, 2);
        p.setBrush(Qt::white);
        for (int tx = 18; tx <= 29; tx += 4) p.drawRect(tx, 27 + wave, 2, 3);
    } else {
        drawFineHumanoid(img, frame, QColor(102, 72, 42), skin, QColor(92, 122, 74), QColor(192, 162, 92), QColor(68, 56, 42));
    }

    return QPixmap::fromImage(img);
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
    QImage img(P, P, QImage::Format_ARGB32);
    img.fill(Qt::transparent);

    const QColor skin(236, 196, 158);
    const QColor fairSkin(244, 212, 184);
    const QColor paleSkin(220, 210, 208);

    if (id == QStringLiteral("rowan")) {
        drawPortraitFrame(img, QColor(36, 62, 98), QColor(18, 32, 54));
        drawPortraitBust(img, skin, QColor(82, 50, 26), QColor(42, 98, 162), QColor(46, 98, 168), QColor(226, 186, 82));
    } else if (id == QStringLiteral("lyra")) {
        drawPortraitFrame(img, QColor(44, 78, 118), QColor(20, 42, 72));
        drawPortraitBust(img, fairSkin, QColor(46, 72, 134), QColor(68, 168, 218), QColor(214, 232, 248), QColor(112, 196, 232), true, false, true, false, false, true);
    } else if (id == QStringLiteral("seraphina")) {
        drawPortraitFrame(img, QColor(98, 34, 38), QColor(44, 16, 22));
        drawPortraitBust(img, fairSkin, QColor(168, 42, 48), QColor(138, 62, 42), QColor(162, 34, 44), QColor(238, 198, 86), true);
    } else if (id == QStringLiteral("pippa")) {
        drawPortraitFrame(img, QColor(38, 76, 48), QColor(18, 42, 26));
        drawPortraitBust(img, skin, QColor(156, 92, 36), QColor(58, 146, 72), QColor(52, 126, 68), QColor(228, 196, 96), true, false, false, false, false, true);
    } else if (id == QStringLiteral("aldous")) {
        drawPortraitFrame(img, QColor(78, 56, 36), QColor(38, 24, 14));
        drawPortraitBust(img, skin.darker(104), QColor(206, 202, 196), QColor(68, 54, 42), QColor(102, 78, 52), QColor(204, 168, 88), false, true);
    } else if (id == QStringLiteral("marta")) {
        drawPortraitFrame(img, QColor(88, 58, 40), QColor(42, 28, 18));
        drawPortraitBust(img, skin, QColor(148, 108, 78), QColor(78, 56, 36), QColor(156, 86, 56), QColor(232, 222, 200), true);
    } else if (id == QStringLiteral("evelyn")) {
        drawPortraitFrame(img, QColor(68, 52, 92), QColor(32, 22, 48));
        drawPortraitBust(img, fairSkin, QColor(224, 226, 236), QColor(112, 98, 168), QColor(216, 204, 172), QColor(218, 176, 72), true, false, true);
    } else if (id == QStringLiteral("malakor")) {
        drawPortraitFrame(img, QColor(74, 16, 38), QColor(28, 8, 18));
        drawPortraitBust(img, paleSkin, QColor(218, 214, 228), QColor(255, 68, 86), QColor(74, 16, 48), QColor(248, 204, 82), false, true, true);
    } else if (id == QStringLiteral("ferryman")) {
        drawPortraitFrame(img, QColor(34, 62, 86), QColor(18, 34, 52));
        drawPortraitBust(img, skin.darker(110), QColor(92, 74, 58), QColor(52, 88, 112), QColor(52, 88, 118), QColor(186, 158, 92), false, true);
    } else if (id == QStringLiteral("merchant")) {
        drawPortraitFrame(img, QColor(88, 68, 32), QColor(42, 30, 14));
        drawPortraitBust(img, skin, QColor(78, 48, 28), QColor(92, 62, 34), QColor(138, 96, 42), QColor(242, 206, 92), false, true);
    } else if (id == QStringLiteral("guard")) {
        drawPortraitFrame(img, QColor(62, 68, 82), QColor(30, 34, 42));
        drawPortraitBust(img, skin, QColor(118, 124, 138), QColor(62, 72, 92), QColor(138, 146, 162), QColor(188, 62, 54));
    } else if (id == QStringLiteral("cultist")) {
        drawPortraitFrame(img, QColor(56, 20, 48), QColor(24, 10, 22));
        drawPortraitBust(img, paleSkin, QColor(42, 24, 46), QColor(232, 72, 96), QColor(68, 28, 62), QColor(196, 56, 78), false, false, false, true);
    } else if (id == QStringLiteral("soul")) {
        drawPortraitFrame(img, QColor(20, 56, 78), QColor(10, 28, 42));
        drawPortraitBust(img, QColor(168, 232, 250), QColor(122, 212, 242), QColor(255, 255, 255), QColor(72, 168, 208), QColor(198, 244, 255), true, false, false, false, true);
    } else {
        drawPortraitFrame(img, QColor(58, 72, 48), QColor(28, 36, 22));
        drawPortraitBust(img, skin, QColor(102, 72, 42), QColor(68, 52, 34), QColor(88, 118, 72), QColor(186, 156, 86));
    }

    return QPixmap::fromImage(img);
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
    QImage img(C, C, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    if (id == QStringLiteral("attack")) {
        QLinearGradient bg(6, 26, 26, 6);
        bg.setColorAt(0.0, QColor(162, 174, 192));
        bg.setColorAt(1.0, QColor(246, 250, 255));
        p.setPen(QPen(QBrush(bg), 3.6, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(8, 24, 25, 7);
        p.setPen(QPen(QColor(238, 192, 76), 3.4, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(8, 18, 15, 25);
        p.setPen(QPen(QColor(112, 72, 32), 3.0, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(6, 26, 11, 21);
    } else if (id == QStringLiteral("cast")) {
        QRadialGradient glow(QPointF(16, 16), 13);
        glow.setColorAt(0.0, QColor(224, 250, 255));
        glow.setColorAt(0.45, QColor(78, 186, 255, 220));
        glow.setColorAt(1.0, QColor(68, 122, 246, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(glow);
        p.drawEllipse(QPointF(16, 16), 13, 13);
        p.setPen(QPen(QColor(255, 226, 118), 2.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(16, 3, 16, 29);
        p.drawLine(3, 16, 29, 16);
    } else if (id == QStringLiteral("talk")) {
        p.setBrush(QColor(248, 234, 198));
        p.setPen(QPen(QColor(122, 84, 38), 2.0));
        p.drawRoundedRect(QRectF(4, 5, 24, 16), 4, 4);
        QPolygonF tail; tail << QPointF(10, 21) << QPointF(8, 28) << QPointF(16, 21);
        p.drawPolygon(tail);
        p.setPen(QPen(QColor(102, 68, 32), 1.8));
        p.drawLine(9, 10, 23, 10);
        p.drawLine(9, 15, 19, 15);
    } else if (id == QStringLiteral("look")) {
        p.setBrush(QColor(246, 242, 232));
        p.setPen(QPen(QColor(218, 174, 72), 2.2));
        p.drawEllipse(QRectF(3, 9, 26, 14));
        p.setBrush(QColor(48, 146, 212)); p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(16, 16), 5.6, 5.6);
        p.setBrush(QColor(16, 24, 38));
        p.drawEllipse(QPointF(16, 16), 2.6, 2.6);
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(14.5, 14.3), 1.2, 1.2);
    } else if (id == QStringLiteral("get")) {
        QLinearGradient gg(10, 4, 22, 22);
        gg.setColorAt(0.0, QColor(255, 238, 142));
        gg.setColorAt(1.0, QColor(216, 148, 32));
        p.setBrush(gg);
        p.setPen(QPen(QColor(112, 68, 18), 1.6));
        QPolygonF gem; gem << QPointF(16, 4) << QPointF(25, 13) << QPointF(16, 22) << QPointF(7, 13);
        p.drawPolygon(gem);
        p.setPen(QPen(QColor(238, 214, 156), 3.0, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(6, 26, 26, 26);
    } else if (id == QStringLiteral("use")) {
        p.setPen(QPen(QColor(244, 206, 86), 3.0, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(10, 16), 5.5, 5.5);
        p.drawLine(QPointF(15.5, 16), QPointF(27, 16));
        p.drawLine(23, 16, 23, 21);
        p.drawLine(27, 16, 27, 20);
    } else if (id == QStringLiteral("inventory")) {
        p.setBrush(QColor(156, 98, 48));
        p.setPen(QPen(QColor(82, 48, 20), 2.0));
        p.drawRoundedRect(QRectF(6, 10, 20, 17), 4, 4);
        p.setPen(QPen(QColor(238, 198, 84), 2.4));
        p.drawArc(QRectF(10, 4, 12, 12), 0, 180 * 16);
        p.fillRect(14, 17, 4, 5, QColor(246, 208, 92));
    } else if (id == QStringLiteral("rest")) {
        p.setBrush(QColor(250, 218, 98)); p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(16, 13), 8.5, 8.5);
        p.setBrush(QColor(61, 45, 30));
        p.drawEllipse(QPointF(20, 10.5), 7.5, 7.5);
        p.setPen(QPen(QColor(255, 142, 52), 2.6, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(8, 26, 24, 26);
    } else if (id == QStringLiteral("save")) {
        p.setBrush(QColor(244, 226, 182));
        p.setPen(QPen(QColor(112, 78, 36), 2.0));
        p.drawRoundedRect(QRectF(7, 4, 18, 24), 2, 2);
        p.setBrush(QColor(192, 46, 46)); p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(16, 20), 4.5, 4.5);
        p.setPen(QPen(QColor(112, 78, 36), 1.6));
        p.drawLine(10, 9, 22, 9);
        p.drawLine(10, 13, 19, 13);
    } else if (id == QStringLiteral("journal")) {
        p.setBrush(QColor(132, 44, 36));
        p.setPen(QPen(QColor(226, 186, 86), 1.8));
        p.drawRoundedRect(QRectF(3, 6, 26, 20), 2, 2);
        p.fillRect(6, 9, 9, 14, QColor(248, 234, 198));
        p.fillRect(17, 9, 9, 14, QColor(248, 234, 198));
    }

    return QPixmap::fromImage(img);
}

void TileAtlas::buildItemIcons() {
    auto make = [](const std::function<void(QPainter&)>& fn) {
        QImage img(I, I, QImage::Format_ARGB32);
        img.fill(Qt::transparent);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        fn(p);
        return QPixmap::fromImage(img);
    };

    m_itemIcons[QStringLiteral("potion_red")] = make([](QPainter& p) {
        p.fillRect(9, 2, 6, 5, QColor(186, 142, 82));
        QRadialGradient g(QPointF(10, 12), 8);
        g.setColorAt(0.0, QColor(255, 118, 126)); g.setColorAt(1.0, QColor(168, 22, 32));
        p.setBrush(g); p.setPen(QPen(QColor(242, 222, 212), 1.2));
        p.drawEllipse(QRectF(4, 7, 16, 14));
    });
    m_itemIcons[QStringLiteral("potion_blue")] = make([](QPainter& p) {
        p.fillRect(9, 2, 6, 5, QColor(186, 142, 82));
        QRadialGradient g(QPointF(10, 12), 8);
        g.setColorAt(0.0, QColor(142, 212, 255)); g.setColorAt(1.0, QColor(26, 78, 186));
        p.setBrush(g); p.setPen(QPen(QColor(222, 240, 255), 1.2));
        p.drawEllipse(QRectF(4, 7, 16, 14));
    });
    m_itemIcons[QStringLiteral("elixir")] = make([](QPainter& p) {
        p.fillRect(9, 1, 6, 5, QColor(246, 206, 86));
        QRadialGradient g(QPointF(12, 13), 9);
        g.setColorAt(0.0, QColor(218, 255, 248)); g.setColorAt(1.0, QColor(48, 198, 192));
        p.setBrush(g); p.setPen(QPen(Qt::white, 1.3));
        p.drawEllipse(QRectF(4, 6, 16, 16));
    });
    m_itemIcons[QStringLiteral("ale")] = make([](QPainter& p) {
        p.setBrush(QColor(178, 106, 38)); p.setPen(QPen(QColor(86, 48, 16), 1.3));
        p.drawRoundedRect(QRectF(5, 7, 13, 14), 2, 2);
        p.setBrush(QColor(248, 240, 216));
        p.drawRoundedRect(QRectF(5, 4, 13, 5), 2, 2);
        p.setPen(QPen(QColor(138, 86, 32), 2.0)); p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(15, 10, 6, 8), -90 * 16, 180 * 16);
    });
    m_itemIcons[QStringLiteral("sword")] = make([](QPainter& p) {
        p.setPen(QPen(QColor(226, 236, 248), 3.0, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(5, 19, 20, 4);
        p.setPen(QPen(QColor(238, 194, 78), 2.8, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(5, 13, 11, 19);
    });
    m_itemIcons[QStringLiteral("shield")] = make([](QPainter& p) {
        QLinearGradient g(4, 3, 20, 21);
        g.setColorAt(0.0, QColor(186, 194, 212)); g.setColorAt(1.0, QColor(96, 104, 122));
        p.setBrush(g); p.setPen(QPen(QColor(228, 186, 78), 1.6));
        QPolygonF sh; sh << QPointF(4, 4) << QPointF(20, 4) << QPointF(18, 14) << QPointF(12, 21) << QPointF(6, 14);
        p.drawPolygon(sh);
    });
    m_itemIcons[QStringLiteral("helm")] = make([](QPainter& p) {
        p.setBrush(QColor(174, 182, 196)); p.setPen(QPen(QColor(72, 76, 88), 1.3));
        p.drawChord(QRectF(4, 4, 16, 18), 0, 180 * 16);
        p.fillRect(9, 11, 6, 6, QColor(40, 44, 54));
        p.fillRect(10, 4, 4, 3, QColor(232, 192, 82));
    });
    m_itemIcons[QStringLiteral("armor")] = make([](QPainter& p) {
        p.setBrush(QColor(138, 104, 68)); p.setPen(QPen(QColor(224, 188, 92), 1.3));
        p.drawRoundedRect(QRectF(6, 4, 12, 16), 2, 2);
        p.drawRoundedRect(QRectF(2, 4, 4, 8), 1.5, 1.5);
        p.drawRoundedRect(QRectF(18, 4, 4, 8), 1.5, 1.5);
    });
    m_itemIcons[QStringLiteral("ring")] = make([](QPainter& p) {
        p.setPen(QPen(QColor(246, 206, 78), 2.8)); p.setBrush(Qt::NoBrush);
        p.drawEllipse(QRectF(5, 7, 14, 13));
        p.setBrush(QColor(118, 236, 255)); p.setPen(QPen(Qt::white, 0.8));
        p.drawEllipse(QPointF(12, 6), 3.0, 3.0);
    });
    m_itemIcons[QStringLiteral("key")] = make([](QPainter& p) {
        p.setPen(QPen(QColor(246, 208, 86), 2.6, Qt::SolidLine, Qt::RoundCap)); p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(7, 12), 4.2, 4.2);
        p.drawLine(11, 12, 21, 12);
        p.drawLine(18, 12, 18, 17);
        p.drawLine(21, 12, 21, 16);
    });
    m_itemIcons[QStringLiteral("torch")] = make([](QPainter& p) {
        p.fillRect(10, 9, 4, 13, QColor(138, 88, 42));
        drawFlame(p, 12.0, 9.0, 0.85, 0);
    });
}

void TileAtlas::buildObjects() {
    const QStringList staticIds = {
        QStringLiteral("barrel"),
        QStringLiteral("crate"),
        QStringLiteral("sack"),
        QStringLiteral("anvil"),
        QStringLiteral("table_feast"),
        QStringLiteral("table_scrolls"),
        QStringLiteral("bookshelf"),
        QStringLiteral("banner_red"),
        QStringLiteral("banner_blue"),
        QStringLiteral("weapon_rack"),
        QStringLiteral("bones"),
        QStringLiteral("cracked_rune"),
        QStringLiteral("flower_bed"),
        QStringLiteral("potted_plant")
    };
    for (const QString& id : staticIds) {
        m_objects[id] = { makeObject(id, 0) };
    }
    const QStringList animIds = {
        QStringLiteral("candelabra"),
        QStringLiteral("brazier")
    };
    for (const QString& id : animIds) {
        QVector<QPixmap> frames;
        frames.reserve(4);
        for (int f = 0; f < 4; ++f) frames.append(makeObject(id, f));
        m_objects[id] = frames;
    }
}

QPixmap TileAtlas::makeObject(const QString& id, int frame) {
    QImage img(T, T, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    if (id == QStringLiteral("barrel")) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 95));
        p.drawEllipse(QPointF(24, 40), 12, 4.5);
        QLinearGradient bg(13, 14, 35, 14);
        bg.setColorAt(0.0, QColor(96, 62, 32));
        bg.setColorAt(0.4, QColor(156, 106, 56));
        bg.setColorAt(1.0, QColor(82, 50, 24));
        p.setBrush(bg);
        p.setPen(QPen(QColor(46, 26, 12), 1.1));
        p.drawRoundedRect(QRectF(13, 14, 22, 26), 6, 8);
        p.setBrush(QColor(138, 92, 48));
        p.drawEllipse(QPointF(24, 15.5), 10.5, 4.2);
        p.setPen(QPen(QColor(52, 54, 62), 2.4));
        p.drawLine(14, 22, 34, 22);
        p.drawLine(14, 33, 34, 33);
    } else if (id == QStringLiteral("crate")) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 95));
        p.drawRect(11, 38, 28, 5);
        QLinearGradient cg(10, 14, 38, 38);
        cg.setColorAt(0.0, QColor(172, 124, 68));
        cg.setColorAt(1.0, QColor(112, 74, 36));
        p.setBrush(cg);
        p.setPen(QPen(QColor(56, 34, 16), 1.2));
        p.drawRect(QRectF(10, 14, 28, 25));
        p.setPen(QPen(QColor(82, 52, 24), 1.8));
        p.drawLine(12, 22, 36, 22);
        p.drawLine(12, 31, 36, 31);
        p.drawLine(11, 15, 37, 38);
    } else if (id == QStringLiteral("sack")) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 88));
        p.drawEllipse(QPointF(24, 39), 11, 4);
        QRadialGradient sg(QPointF(21, 28), 13);
        sg.setColorAt(0.0, QColor(208, 178, 126));
        sg.setColorAt(1.0, QColor(138, 108, 66));
        p.setBrush(sg);
        p.setPen(QPen(QColor(78, 56, 30), 1.1));
        p.drawEllipse(QPointF(24, 29), 10.5, 10.0);
        p.setBrush(QColor(186, 154, 104));
        QPolygonF top; top << QPointF(20, 19) << QPointF(28, 19) << QPointF(30, 13) << QPointF(18, 13);
        p.drawPolygon(top);
        p.setPen(QPen(QColor(102, 70, 36), 2.0));
        p.drawLine(20, 19, 28, 19);
    } else if (id == QStringLiteral("anvil")) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 100));
        p.drawEllipse(QPointF(24, 39), 14, 4.5);
        p.setBrush(QColor(92, 62, 34));
        p.setPen(QPen(QColor(42, 26, 12), 1.0));
        p.drawRect(QRectF(15, 29, 18, 10));
        QLinearGradient ag(10, 16, 38, 29);
        ag.setColorAt(0.0, QColor(136, 142, 156));
        ag.setColorAt(0.6, QColor(78, 82, 92));
        ag.setColorAt(1.0, QColor(42, 44, 52));
        p.setBrush(ag);
        p.setPen(QPen(QColor(28, 30, 36), 1.1));
        QPainterPath av;
        av.moveTo(9, 20); av.lineTo(36, 20); av.lineTo(39, 23); av.lineTo(31, 26);
        av.lineTo(31, 31); av.lineTo(17, 31); av.lineTo(17, 25); av.lineTo(9, 22);
        av.closeSubpath();
        p.drawPath(av);
    } else if (id == QStringLiteral("candelabra")) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 70));
        p.drawEllipse(QPointF(24, 34), 9, 3.0);
        p.setPen(QPen(QColor(218, 178, 76), 2.4, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(24, 18, 24, 33);
        p.drawLine(17, 33, 31, 33);
        p.drawArc(QRectF(16, 18, 16, 10), 180 * 16, 180 * 16);
        p.drawLine(16, 19, 16, 23);
        p.drawLine(32, 19, 32, 23);
        for (double cx : { 16.0, 24.0, 32.0 }) {
            p.fillRect(QRectF(cx - 1.5, 13, 3, 6), QColor(246, 238, 212));
            drawFlame(p, cx, 12.0, 0.42, (frame + static_cast<int>(cx)) % 4);
        }
    } else if (id == QStringLiteral("brazier")) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 95));
        p.drawEllipse(QPointF(24, 41), 12, 4.2);
        p.setPen(QPen(QColor(52, 50, 58), 2.6, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(17, 29, 14, 40);
        p.drawLine(31, 29, 34, 40);
        p.drawLine(24, 30, 24, 41);
        p.setBrush(QColor(68, 62, 72));
        p.setPen(QPen(QColor(186, 142, 62), 1.2));
        p.drawChord(QRectF(12, 18, 24, 17), 180 * 16, 180 * 16);
        drawFlame(p, 24.0, 23.0, 1.05, frame);
    } else if (id == QStringLiteral("table_feast")) {
        // Wooden plate, loaf of bread, and ale tankard stacked on a tabletop
        p.setBrush(QColor(238, 232, 216));
        p.setPen(QPen(QColor(142, 124, 96), 0.9));
        p.drawEllipse(QPointF(19, 25), 6.5, 4.5);
        p.setBrush(QColor(208, 142, 66));
        p.setPen(QPen(QColor(126, 74, 28), 0.9));
        p.drawEllipse(QPointF(19, 24), 4.2, 2.8);
        p.setBrush(QColor(172, 102, 42));
        p.setPen(QPen(QColor(82, 44, 16), 0.9));
        p.drawRoundedRect(QRectF(29, 18, 7, 10), 1.5, 1.5);
        p.fillRect(29, 17, 7, 2, QColor(246, 238, 214));
        p.setBrush(QColor(198, 66, 62));
        p.drawEllipse(QPointF(26, 28), 2.5, 2.2);
    } else if (id == QStringLiteral("table_scrolls")) {
        // Unrolled parchment scroll, inkwell & feather quill
        p.setBrush(QColor(244, 228, 186));
        p.setPen(QPen(QColor(138, 102, 54), 1.0));
        p.drawRoundedRect(QRectF(12, 19, 17, 12), 2, 2);
        p.setPen(QPen(QColor(112, 78, 36), 0.8));
        p.drawLine(15, 23, 25, 23);
        p.drawLine(15, 27, 23, 27);
        p.setBrush(QColor(34, 42, 58));
        p.setPen(QPen(QColor(192, 168, 92), 0.8));
        p.drawEllipse(QPointF(33, 25), 3.6, 3.6);
        p.setPen(QPen(QColor(248, 242, 226), 1.8, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(33, 24), QPointF(39, 13));
    } else if (id == QStringLiteral("bookshelf")) {
        p.setBrush(QColor(0, 0, 0, 90)); p.setPen(Qt::NoPen);
        p.fillRect(6, 38, 36, 5, QColor(0, 0, 0, 90));
        p.setBrush(QColor(102, 62, 30));
        p.setPen(QPen(QColor(46, 26, 12), 1.2));
        p.drawRect(QRectF(6, 5, 36, 36));
        p.fillRect(9, 9, 30, 12, QColor(42, 24, 12));
        p.fillRect(9, 25, 30, 12, QColor(42, 24, 12));
        const QColor spines[6] = {
            QColor(172, 46, 48), QColor(46, 98, 162), QColor(56, 138, 72),
            QColor(186, 146, 48), QColor(126, 62, 148), QColor(168, 86, 44)
        };
        for (int i = 0; i < 6; ++i) {
            p.fillRect(10 + i * 5, 11 + (i % 2), 4, 10 - (i % 2), spines[i]);
            p.fillRect(10 + i * 5, 27 + ((i + 1) % 2), 4, 10 - ((i + 1) % 2), spines[(i + 3) % 6]);
        }
    } else if (id == QStringLiteral("banner_red") || id == QStringLiteral("banner_blue")) {
        bool red = (id == QStringLiteral("banner_red"));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 80));
        p.drawEllipse(QPointF(24, 41), 8, 3);
        p.fillRect(22, 6, 4, 35, QColor(112, 78, 42));
        p.fillRect(14, 8, 20, 3, QColor(218, 178, 76));
        QPainterPath flag;
        flag.moveTo(15, 11); flag.lineTo(33, 11); flag.lineTo(33, 30);
        flag.lineTo(24, 35); flag.lineTo(15, 30); flag.closeSubpath();
        p.setBrush(red ? QColor(168, 32, 38) : QColor(36, 72, 142));
        p.setPen(QPen(QColor(238, 198, 84), 1.4));
        p.drawPath(flag);
        p.setBrush(QColor(246, 212, 98));
        p.setPen(Qt::NoPen);
        QPolygonF emblem; emblem << QPointF(24, 16) << QPointF(28, 22) << QPointF(24, 28) << QPointF(20, 22);
        p.drawPolygon(emblem);
    } else if (id == QStringLiteral("weapon_rack")) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 85));
        p.fillRect(8, 38, 32, 4, QColor(0, 0, 0, 85));
        p.setPen(QPen(QColor(96, 60, 30), 3.0));
        p.drawLine(10, 12, 10, 39);
        p.drawLine(38, 12, 38, 39);
        p.drawLine(9, 16, 39, 16);
        p.drawLine(9, 32, 39, 32);
        for (int sx : { 17, 24, 31 }) {
            p.setPen(QPen(QColor(218, 228, 242), 2.4));
            p.drawLine(sx, 8, sx, 34);
            p.setPen(QPen(QColor(226, 186, 76), 2.2));
            p.drawLine(sx - 3, 28, sx + 3, 28);
        }
    } else if (id == QStringLiteral("bones")) {
        p.setPen(QPen(QColor(218, 210, 192, 225), 2.6, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(14, 30, 32, 18);
        p.drawLine(16, 20, 30, 32);
        p.setBrush(QColor(232, 224, 206, 235));
        p.setPen(QPen(QColor(112, 104, 88), 0.9));
        p.drawEllipse(QPointF(26, 23), 5.5, 5.2);
        p.setBrush(QColor(42, 36, 32));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(24, 23), 1.3, 1.3);
        p.drawEllipse(QPointF(28, 23), 1.3, 1.3);
    } else if (id == QStringLiteral("cracked_rune")) {
        p.setPen(QPen(QColor(168, 196, 238, 145), 1.6));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(24, 24), 17, 13);
        p.setPen(QPen(QColor(238, 202, 108, 165), 1.2));
        QPolygonF tri; tri << QPointF(24, 12) << QPointF(36, 31) << QPointF(12, 31);
        p.drawPolygon(tri);
    } else if (id == QStringLiteral("flower_bed")) {
        p.setPen(Qt::NoPen);
        const struct Fl { double x, y; QColor c; } fls[] = {
            {12, 16, QColor(246, 224, 96)}, {22, 13, QColor(238, 112, 142)},
            {34, 18, QColor(148, 212, 252)}, {16, 30, QColor(246, 168, 86)},
            {28, 32, QColor(244, 238, 218)}, {36, 28, QColor(218, 138, 242)}
        };
        for (const auto& f : fls) {
            p.setBrush(QColor(42, 92, 36, 190));
            p.drawEllipse(QPointF(f.x, f.y + 2), 4.0, 2.5);
            p.setBrush(f.c);
            p.drawEllipse(QPointF(f.x, f.y), 2.8, 2.6);
            p.setBrush(QColor(255, 248, 196));
            p.drawEllipse(QPointF(f.x, f.y), 1.0, 1.0);
        }
    } else if (id == QStringLiteral("potted_plant")) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 88));
        p.drawEllipse(QPointF(24, 41), 10, 3.8);
        p.setBrush(QColor(168, 86, 52));
        p.setPen(QPen(QColor(92, 42, 22), 1.0));
        QPolygonF pot; pot << QPointF(16, 27) << QPointF(32, 27) << QPointF(29, 40) << QPointF(19, 40);
        p.drawPolygon(pot);
        p.fillRect(15, 25, 18, 4, QColor(192, 102, 62));
        for (int i = -2; i <= 2; ++i) {
            p.setBrush(QColor(52, 138, 56 + (i + 2) * 8));
            p.setPen(QPen(QColor(24, 72, 28), 0.7));
            p.drawEllipse(QPointF(24 + i * 5.0, 18 + qAbs(i) * 2.0), 5.2, 6.8);
        }
    }

    return QPixmap::fromImage(img);
}
