#include "TileAtlas.h"
#include <QImage>
#include <QPainter>
#include <QPolygon>
#include <cmath>

namespace {

inline void px(QImage& img, int x, int y, const QColor& c) {
    if (x >= 0 && y >= 0 && x < img.width() && y < img.height()) {
        img.setPixelColor(x, y, c);
    }
}

inline void rectFill(QImage& img, int x, int y, int w, int h, const QColor& c) {
    for (int j = y; j < y + h; ++j) {
        for (int i = x; i < x + w; ++i) {
            px(img, i, j, c);
        }
    }
}

inline void ditherFill(QImage& img, int x, int y, int w, int h, const QColor& a, const QColor& b) {
    for (int j = y; j < y + h; ++j) {
        for (int i = x; i < x + w; ++i) {
            px(img, i, j, ((i + j) & 1) ? a : b);
        }
    }
}

inline void ellipseFill(QImage& img, double cx, double cy, double rx, double ry, const QColor& c) {
    for (int j = 0; j < img.height(); ++j) {
        for (int i = 0; i < img.width(); ++i) {
            double dx = (i + 0.5 - cx) / rx;
            double dy = (j + 0.5 - cy) / ry;
            if (dx * dx + dy * dy <= 1.0) {
                px(img, i, j, c);
            }
        }
    }
}

inline void drawHumanoidBase(QImage& img, int frame, const QColor& hair, const QColor& skin,
                             const QColor& tunic, const QColor& trim, const QColor& legs,
                             const QColor& cloak = QColor(), bool hasHat = false, const QColor& hatColor = QColor()) {
    int bob = (frame & 1);
    int legShift = (frame & 1) ? 1 : 0;

    // Ground shadow
    ellipseFill(img, 8.0, 14.2, 4.5, 1.5, QColor(0, 0, 0, 110));

    // Optional cloak behind
    if (cloak.isValid()) {
        rectFill(img, 4, 6 + bob, 8, 6, cloak.darker(125));
        px(img, 3, 10 + bob, cloak.darker(140));
        px(img, 12, 10 + bob, cloak.darker(140));
    }

    // Boots / Legs
    rectFill(img, 5, 12, 2, 2 + (legShift ? 0 : 1), legs.darker(135));
    rectFill(img, 9, 12, 2, 2 + (legShift ? 1 : 0), legs.darker(135));
    rectFill(img, 5, 10 + bob, 2, 2, legs);
    rectFill(img, 9, 10 + bob, 2, 2, legs);

    // Torso tunic
    rectFill(img, 5, 6 + bob, 6, 4, tunic);
    rectFill(img, 5, 9 + bob, 6, 1, trim); // belt
    px(img, 7, 9 + bob, QColor(235, 200, 95)); // buckle
    px(img, 8, 9 + bob, QColor(235, 200, 95));

    // Arms & hands
    rectFill(img, 3, 6 + bob, 2, 3, tunic.darker(110));
    rectFill(img, 11, 6 + bob, 2, 3, tunic.darker(110));
    px(img, 3, 9 + bob, skin);
    px(img, 12, 9 + bob, skin);

    // Head
    rectFill(img, 6, 2 + bob, 4, 4, skin);
    px(img, 5, 3 + bob, skin.darker(112));
    px(img, 10, 3 + bob, skin.darker(112));
    // Eyes
    px(img, 6, 4 + bob, QColor(25, 18, 12));
    px(img, 9, 4 + bob, QColor(25, 18, 12));

    // Hair
    rectFill(img, 5, 1 + bob, 6, 2, hair);
    px(img, 5, 3 + bob, hair.darker(115));
    px(img, 10, 3 + bob, hair.darker(115));
    px(img, 6, 2 + bob, hair.lighter(120));

    if (hasHat) {
        rectFill(img, 4, 1 + bob, 8, 1, hatColor.darker(120));
        rectFill(img, 5, 0 + bob, 6, 1, hatColor);
    }

    // Subtle dark pixel outline around head/shoulders
    px(img, 5, 5 + bob, trim.darker(130));
    px(img, 10, 5 + bob, trim.darker(130));
}

inline void drawSwordOverlay(QImage& img, int frame, const QColor& blade, const QColor& hilt) {
    int bob = (frame & 1);
    px(img, 12, 7 + bob, hilt);
    px(img, 13, 7 + bob, hilt);
    px(img, 13, 6 + bob, blade);
    px(img, 13, 5 + bob, blade);
    px(img, 13, 4 + bob, blade.lighter(125));
    px(img, 14, 3 + bob, QColor(245, 250, 255));
}

inline void drawStaffOverlay(QImage& img, int frame, const QColor& wood, const QColor& orb) {
    int bob = (frame & 1);
    for (int y = 4; y <= 13; ++y) {
        px(img, 13, y + (y < 13 ? bob : 0), wood);
    }
    px(img, 13, 2 + bob, orb);
    px(img, 12, 3 + bob, orb.lighter(120));
    px(img, 14, 3 + bob, orb.darker(115));
    px(img, 13, 3 + bob, QColor(255, 255, 235));
}

inline void drawGrassBase(QImage& img, bool tall = false) {
    const QColor g1(52, 98, 40);
    const QColor g2(61, 112, 46);
    const QColor g3(42, 82, 33);
    rectFill(img, 0, 0, 16, 16, g1);
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            int h = (x * 17 + y * 31) % 13;
            if (h == 0 || h == 5) px(img, x, y, g2);
            else if (h == 3 || h == 9) px(img, x, y, g3);
        }
    }
    if (tall) {
        const QColor b1(78, 138, 52);
        const QColor b2(36, 72, 28);
        int tufts[][2] = {{2,4},{7,3},{12,6},{4,10},{9,12},{13,13}};
        for (auto& t : tufts) {
            px(img, t[0], t[1], b1);
            px(img, t[0]-1, t[1]+1, b2);
            px(img, t[0]+1, t[1]+1, b1);
            px(img, t[0], t[1]+2, b2);
        }
    }
}

inline void drawWoodFloorBase(QImage& img) {
    const QColor w1(114, 76, 44);
    const QColor w2(102, 66, 38);
    const QColor seam(68, 42, 22);
    for (int y = 0; y < 16; ++y) {
        QColor rowColor = ((y / 4) % 2 == 0) ? w1 : w2;
        rectFill(img, 0, y, 16, 1, rowColor);
        if (y % 4 == 0) rectFill(img, 0, y, 16, 1, seam);
    }
    for (int y = 0; y < 16; y += 4) {
        int joint = ((y / 4) * 5 + 3) % 14;
        rectFill(img, joint, y, 1, 4, seam);
        px(img, joint + 1, y + 1, QColor(135, 92, 54));
        px(img, (joint + 8) % 15, y + 2, QColor(86, 54, 30));
    }
}

inline void drawStoneFloorBase(QImage& img, bool dark = false) {
    const QColor s1 = dark ? QColor(56, 54, 58) : QColor(122, 114, 102);
    const QColor s2 = dark ? QColor(47, 45, 50) : QColor(108, 100, 88);
    const QColor m = dark ? QColor(28, 26, 30) : QColor(72, 66, 56);
    const QColor hi = dark ? QColor(72, 70, 76) : QColor(145, 136, 122);
    rectFill(img, 0, 0, 16, 16, m);
    rectFill(img, 1, 1, 6, 6, s1);
    rectFill(img, 8, 1, 7, 6, s2);
    rectFill(img, 1, 8, 9, 7, s2);
    rectFill(img, 11, 8, 4, 7, s1);
    rectFill(img, 1, 1, 6, 1, hi);
    rectFill(img, 8, 1, 7, 1, hi);
    rectFill(img, 1, 8, 9, 1, hi);
}

inline void drawObliqueWall(QImage& img, const QColor& top, const QColor& front, const QColor& mortar, const QColor& hi) {
    // 3/4 oblique: top face (0..5), crisp lip (6), stone front face (7..15)
    rectFill(img, 0, 0, 16, 6, top);
    for (int y = 0; y < 6; ++y) {
        for (int x = 0; x < 16; ++x) {
            if ((x + y * 3) % 7 == 0) px(img, x, y, hi);
            else if ((x * 2 + y) % 9 == 0) px(img, x, y, top.darker(112));
        }
    }
    rectFill(img, 0, 5, 16, 1, hi);
    rectFill(img, 0, 6, 16, 1, mortar);
    rectFill(img, 0, 7, 16, 9, front);
    // Masonry lines
    rectFill(img, 0, 10, 16, 1, mortar);
    rectFill(img, 0, 13, 16, 1, mortar);
    rectFill(img, 0, 15, 16, 1, mortar.darker(120));
    rectFill(img, 5, 7, 1, 3, mortar);
    rectFill(img, 12, 7, 1, 3, mortar);
    rectFill(img, 2, 11, 1, 2, mortar);
    rectFill(img, 9, 11, 1, 2, mortar);
    rectFill(img, 6, 14, 1, 2, mortar);
    rectFill(img, 13, 14, 1, 2, mortar);
}

inline void drawPortraitFrame(QPainter& p, const QColor& bgTop, const QColor& bgBot) {
    for (int y = 0; y < 32; ++y) {
        double t = y / 31.0;
        QColor c(
            static_cast<int>(bgTop.red() * (1 - t) + bgBot.red() * t),
            static_cast<int>(bgTop.green() * (1 - t) + bgBot.green() * t),
            static_cast<int>(bgTop.blue() * (1 - t) + bgBot.blue() * t)
        );
        p.fillRect(0, y, 32, 1, c);
    }
    p.setPen(QColor(186, 140, 56));
    p.drawRect(0, 0, 31, 31);
    p.setPen(QColor(72, 48, 22));
    p.drawRect(1, 1, 29, 29);
}

inline void drawPortraitBust(QImage& img, const QColor& skin, const QColor& hair,
                             const QColor& eyes, const QColor& outfit, const QColor& trim,
                             bool longHair = false, bool beard = false, bool circlet = false,
                             bool hood = false, bool spirit = false, bool elfEars = false) {
    // Shoulders & cloak/tunic
    ellipseFill(img, 16.0, 29.0, 11.5, 8.5, outfit);
    ellipseFill(img, 16.0, 30.0, 8.0, 6.0, outfit.lighter(115));
    rectFill(img, 13, 22, 6, 4, skin.darker(110)); // neck
    rectFill(img, 11, 24, 10, 2, trim); // collar
    px(img, 15, 25, QColor(240, 204, 96));
    px(img, 16, 25, QColor(240, 204, 96));

    // Long hair behind shoulders
    if (longHair) {
        rectFill(img, 8, 12, 16, 14, hair.darker(120));
        rectFill(img, 9, 10, 14, 16, hair.darker(108));
    }

    // Hood behind head
    if (hood) {
        ellipseFill(img, 16.0, 14.0, 9.5, 10.5, outfit.darker(125));
    }

    // Face
    ellipseFill(img, 16.0, 15.5, 6.8, 7.6, skin);
    ellipseFill(img, 15.0, 13.8, 4.8, 4.0, skin.lighter(108)); // forehead highlight
    if (elfEars) {
        px(img, 8, 15, skin); px(img, 7, 14, skin.lighter(105)); px(img, 8, 16, skin.darker(110));
        px(img, 23, 15, skin); px(img, 24, 14, skin.lighter(105)); px(img, 23, 16, skin.darker(110));
    }

    // Cheeks & nose
    px(img, 12, 17, skin.darker(108));
    px(img, 19, 17, skin.darker(108));
    px(img, 16, 16, skin.darker(116));
    px(img, 15, 17, skin.darker(122));
    px(img, 16, 17, skin.darker(112));

    // Eyes
    rectFill(img, 12, 14, 3, 2, QColor(248, 245, 240));
    rectFill(img, 17, 14, 3, 2, QColor(248, 245, 240));
    px(img, 13, 14, eyes); px(img, 13, 15, eyes.darker(120));
    px(img, 18, 14, eyes); px(img, 18, 15, eyes.darker(120));
    // Brows
    rectFill(img, 11, 13, 4, 1, hair.darker(125));
    rectFill(img, 17, 13, 4, 1, hair.darker(125));

    // Mouth
    rectFill(img, 14, 20, 4, 1, spirit ? QColor(150, 210, 235) : QColor(150, 74, 68));

    // Hair top
    if (!hood) {
        ellipseFill(img, 16.0, 9.5, 7.6, 4.5, hair);
        rectFill(img, 9, 9, 2, 7, hair.darker(110));
        rectFill(img, 21, 9, 2, 7, hair.darker(110));
        // Bangs & sheen
        rectFill(img, 10, 10, 3, 2, hair.lighter(115));
        rectFill(img, 15, 8, 5, 2, hair.lighter(128));
        rectFill(img, 19, 10, 3, 2, hair);
    }

    if (beard) {
        ellipseFill(img, 16.0, 21.5, 5.8, 3.8, hair.lighter(110));
        rectFill(img, 12, 19, 8, 1, hair);
        px(img, 15, 20, QColor(140, 82, 72));
        px(img, 16, 20, QColor(140, 82, 72));
    }

    if (circlet) {
        rectFill(img, 10, 10, 12, 1, QColor(235, 202, 102));
        px(img, 15, 10, QColor(115, 225, 255));
        px(img, 16, 10, QColor(180, 245, 255));
        px(img, 15, 11, QColor(78, 188, 235));
    }
}

} // namespace

TileAtlas::TileAtlas() {
    buildTiles();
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

QPixmap TileAtlas::spritePixmap(const QString& spriteId, int animFrame) const {
    auto it = m_sprites.constFind(spriteId);
    if (it == m_sprites.constEnd() || it->isEmpty()) {
        it = m_sprites.constFind(QStringLiteral("villager"));
    }
    if (it == m_sprites.constEnd() || it->isEmpty()) {
        return QPixmap(16, 16);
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

void TileAtlas::buildTiles() {
    const int count = static_cast<int>(TileType::Count);
    m_tiles.resize(count);
    for (int i = 0; i < count; ++i) {
        m_tiles[i].reserve(4);
        for (int f = 0; f < 4; ++f) {
            m_tiles[i].append(makeTile(static_cast<TileType>(i), f));
        }
    }
}

QPixmap TileAtlas::makeTile(TileType type, int frame) {
    QImage img(16, 16, QImage::Format_ARGB32);
    img.fill(Qt::transparent);

    switch (type) {
    case TileType::Grass:
        drawGrassBase(img, false);
        break;

    case TileType::TallGrass:
        drawGrassBase(img, true);
        break;

    case TileType::Path: {
        const QColor d1(138, 108, 72);
        const QColor d2(124, 95, 62);
        const QColor p(158, 128, 88);
        rectFill(img, 0, 0, 16, 16, d1);
        for (int y = 0; y < 16; ++y) {
            for (int x = 0; x < 16; ++x) {
                int h = (x * 13 + y * 29) % 11;
                if (h == 1 || h == 6) px(img, x, y, d2);
                else if (h == 4) px(img, x, y, p);
            }
        }
        break;
    }

    case TileType::Cobble: {
        rectFill(img, 0, 0, 16, 16, QColor(88, 82, 74));
        const QColor c1(138, 130, 118);
        const QColor c2(120, 112, 100);
        rectFill(img, 1, 1, 4, 4, c1);
        rectFill(img, 6, 1, 4, 4, c2);
        rectFill(img, 11, 1, 4, 4, c1);
        rectFill(img, 0, 6, 3, 4, c2);
        rectFill(img, 4, 6, 5, 4, c1);
        rectFill(img, 10, 6, 5, 4, c2);
        rectFill(img, 1, 11, 6, 4, c1);
        rectFill(img, 8, 11, 4, 4, c2);
        rectFill(img, 13, 11, 3, 4, c1);
        break;
    }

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
        rectFill(img, 0, 0, 16, 16, QColor(208, 184, 126));
        for (int y = 0; y < 16; ++y) {
            for (int x = 0; x < 16; ++x) {
                int h = (x * 19 + y * 23) % 13;
                if (h == 0) px(img, x, y, QColor(226, 206, 152));
                else if (h == 5) px(img, x, y, QColor(186, 160, 104));
            }
        }
        break;
    }

    case TileType::ShallowWater: {
        rectFill(img, 0, 0, 16, 16, QColor(42, 112, 166));
        ditherFill(img, 0, 0, 16, 16, QColor(42, 112, 166), QColor(52, 128, 184));
        int off = frame * 2;
        for (int x = 0; x < 16; ++x) {
            if ((x + off) % 8 < 4) px(img, x, 3 + ((x / 4) % 2), QColor(112, 192, 232));
            if ((x + off + 3) % 8 < 4) px(img, x, 10 + ((x / 4) % 2), QColor(112, 192, 232));
        }
        break;
    }

    case TileType::DeepWater: {
        rectFill(img, 0, 0, 16, 16, QColor(20, 56, 108));
        ditherFill(img, 0, 0, 16, 16, QColor(20, 56, 108), QColor(26, 68, 128));
        int off = frame * 2;
        for (int x = 0; x < 16; ++x) {
            if ((x + off) % 10 < 3) px(img, x, 4, QColor(64, 122, 184));
            if ((x + off + 5) % 10 < 3) px(img, x, 12, QColor(64, 122, 184));
        }
        break;
    }

    case TileType::Bridge: {
        rectFill(img, 0, 0, 16, 16, QColor(32, 84, 134));
        rectFill(img, 0, 2, 16, 12, QColor(136, 94, 52));
        for (int x = 0; x < 16; x += 3) {
            rectFill(img, x, 2, 1, 12, QColor(86, 54, 28));
        }
        rectFill(img, 0, 1, 16, 2, QColor(168, 120, 68));
        rectFill(img, 0, 13, 16, 2, QColor(96, 62, 32));
        break;
    }

    case TileType::Pier: {
        rectFill(img, 0, 0, 16, 16, QColor(28, 72, 122));
        rectFill(img, 1, 0, 14, 16, QColor(118, 82, 46));
        for (int y = 0; y < 16; y += 3) {
            rectFill(img, 1, y, 14, 1, QColor(74, 48, 24));
        }
        rectFill(img, 0, 0, 2, 3, QColor(82, 54, 28));
        rectFill(img, 14, 0, 2, 3, QColor(82, 54, 28));
        rectFill(img, 0, 13, 2, 3, QColor(82, 54, 28));
        rectFill(img, 14, 13, 2, 3, QColor(82, 54, 28));
        break;
    }

    case TileType::Lava: {
        rectFill(img, 0, 0, 16, 16, QColor(148, 34, 16));
        int shift = frame % 4;
        for (int y = 0; y < 16; ++y) {
            for (int x = 0; x < 16; ++x) {
                int v = (x + y * 2 + shift * 2) % 9;
                if (v == 0 || v == 1) px(img, x, y, QColor(250, 168, 42));
                else if (v == 2) px(img, x, y, QColor(218, 82, 22));
                else if (v == 6) px(img, x, y, QColor(96, 22, 12));
            }
        }
        break;
    }

    case TileType::CarpetRed: {
        rectFill(img, 0, 0, 16, 16, QColor(138, 28, 32));
        rectFill(img, 2, 2, 12, 12, QColor(162, 38, 40));
        rectFill(img, 1, 1, 14, 1, QColor(224, 184, 88));
        rectFill(img, 1, 14, 14, 1, QColor(224, 184, 88));
        px(img, 8, 8, QColor(235, 198, 96));
        px(img, 7, 7, QColor(235, 198, 96));
        px(img, 9, 7, QColor(235, 198, 96));
        px(img, 7, 9, QColor(235, 198, 96));
        px(img, 9, 9, QColor(235, 198, 96));
        break;
    }

    case TileType::CarpetBlue: {
        rectFill(img, 0, 0, 16, 16, QColor(32, 62, 122));
        rectFill(img, 2, 2, 12, 12, QColor(42, 78, 148));
        rectFill(img, 1, 1, 14, 1, QColor(212, 218, 232));
        rectFill(img, 1, 14, 14, 1, QColor(212, 218, 232));
        ellipseFill(img, 8.0, 8.0, 2.2, 2.2, QColor(220, 194, 108));
        break;
    }

    case TileType::Altar: {
        drawStoneFloorBase(img, true);
        rectFill(img, 1, 2, 14, 12, QColor(88, 24, 38));
        rectFill(img, 2, 3, 12, 10, QColor(52, 16, 28));
        QColor glow = (frame % 2 == 0) ? QColor(238, 112, 148) : QColor(255, 196, 108);
        ellipseFill(img, 8.0, 8.0, 3.8, 3.8, QColor(140, 32, 62));
        ellipseFill(img, 8.0, 8.0, 2.0, 2.0, glow);
        break;
    }

    case TileType::StoneWall:
        drawObliqueWall(img, QColor(152, 142, 124), QColor(108, 98, 84), QColor(58, 52, 44), QColor(186, 176, 158));
        break;

    case TileType::WoodWall:
        drawObliqueWall(img, QColor(148, 102, 58), QColor(108, 70, 38), QColor(56, 36, 18), QColor(178, 126, 76));
        break;

    case TileType::DungeonWall:
        drawObliqueWall(img, QColor(84, 78, 88), QColor(54, 50, 60), QColor(24, 22, 28), QColor(112, 106, 118));
        break;

    case TileType::RoofRed: {
        rectFill(img, 0, 0, 16, 16, QColor(128, 44, 32));
        for (int y = 0; y < 16; y += 4) {
            rectFill(img, 0, y, 16, 1, QColor(168, 66, 48));
            rectFill(img, 0, y + 3, 16, 1, QColor(78, 24, 18));
            for (int x = (y % 8 == 0 ? 0 : 2); x < 16; x += 4) {
                rectFill(img, x, y + 1, 1, 2, QColor(86, 28, 20));
            }
        }
        break;
    }

    case TileType::RoofBlue: {
        rectFill(img, 0, 0, 16, 16, QColor(42, 68, 112));
        for (int y = 0; y < 16; y += 4) {
            rectFill(img, 0, y, 16, 1, QColor(74, 108, 162));
            rectFill(img, 0, y + 3, 16, 1, QColor(26, 42, 74));
            for (int x = (y % 8 == 0 ? 0 : 2); x < 16; x += 4) {
                rectFill(img, x, y + 1, 1, 2, QColor(28, 44, 76));
            }
        }
        break;
    }

    case TileType::Tree: {
        drawGrassBase(img, false);
        ellipseFill(img, 8.5, 13.8, 5.0, 2.0, QColor(0, 0, 0, 80));
        rectFill(img, 6, 9, 4, 5, QColor(98, 62, 34));
        rectFill(img, 6, 9, 1, 5, QColor(126, 84, 48));
        ellipseFill(img, 8.0, 6.2, 6.2, 5.0, QColor(28, 72, 28));
        ellipseFill(img, 7.2, 5.4, 5.2, 4.0, QColor(46, 108, 40));
        ellipseFill(img, 6.0, 4.0, 3.0, 2.2, QColor(78, 146, 56));
        px(img, 10, 7, QColor(62, 122, 46));
        break;
    }

    case TileType::PineTree: {
        drawGrassBase(img, false);
        ellipseFill(img, 8.5, 14.0, 4.2, 1.8, QColor(0, 0, 0, 85));
        rectFill(img, 7, 11, 2, 4, QColor(88, 54, 30));
        for (int row = 0; row < 11; ++row) {
            int half = (row < 4) ? row : (row < 8 ? row - 1 : row - 2);
            half = qMin(half, 6);
            QColor c = (row % 3 == 0) ? QColor(52, 104, 62) : QColor(28, 68, 42);
            rectFill(img, 8 - half, 1 + row, half * 2 + 1, 1, c);
            if (half > 1) px(img, 8 - half + 1, 1 + row, QColor(74, 134, 78));
        }
        break;
    }

    case TileType::Bush: {
        drawGrassBase(img, false);
        ellipseFill(img, 8.0, 11.2, 4.8, 3.2, QColor(28, 68, 28));
        ellipseFill(img, 7.6, 10.2, 4.0, 2.6, QColor(48, 108, 42));
        px(img, 5, 9, QColor(208, 58, 64));
        px(img, 10, 10, QColor(208, 58, 64));
        px(img, 7, 8, QColor(92, 152, 68));
        break;
    }

    case TileType::Mountain: {
        rectFill(img, 0, 0, 16, 16, QColor(76, 70, 62));
        for (int y = 0; y < 16; ++y) {
            int half = qMin(8, (y + 2) / 2 + 1);
            rectFill(img, 8 - half, y, half, 1, QColor(122, 114, 102));
            rectFill(img, 8, y, half, 1, QColor(68, 62, 54));
        }
        rectFill(img, 6, 1, 3, 2, QColor(214, 212, 206)); // snow/light peak
        px(img, 7, 0, QColor(238, 236, 232));
        break;
    }

    case TileType::Fence: {
        drawGrassBase(img, false);
        rectFill(img, 0, 7, 16, 2, QColor(142, 98, 54));
        rectFill(img, 0, 11, 16, 2, QColor(118, 80, 42));
        rectFill(img, 2, 4, 2, 11, QColor(156, 112, 62));
        rectFill(img, 12, 4, 2, 11, QColor(156, 112, 62));
        break;
    }

    case TileType::Table: {
        drawWoodFloorBase(img);
        rectFill(img, 1, 3, 14, 9, QColor(148, 98, 52));
        rectFill(img, 2, 4, 12, 6, QColor(172, 118, 66));
        rectFill(img, 1, 12, 2, 3, QColor(88, 54, 28));
        rectFill(img, 13, 12, 2, 3, QColor(88, 54, 28));
        break;
    }

    case TileType::Counter: {
        drawWoodFloorBase(img);
        rectFill(img, 0, 3, 16, 11, QColor(102, 64, 34));
        rectFill(img, 0, 3, 16, 5, QColor(162, 112, 60));
        rectFill(img, 0, 7, 16, 1, QColor(72, 44, 22));
        break;
    }

    case TileType::DoorClosed: {
        drawStoneFloorBase(img, false);
        rectFill(img, 2, 1, 12, 14, QColor(68, 44, 22));
        rectFill(img, 3, 2, 10, 13, QColor(128, 82, 40));
        rectFill(img, 5, 2, 1, 13, QColor(88, 54, 26));
        rectFill(img, 10, 2, 1, 13, QColor(88, 54, 26));
        rectFill(img, 3, 5, 10, 1, QColor(64, 62, 66));
        rectFill(img, 3, 11, 10, 1, QColor(64, 62, 66));
        rectFill(img, 10, 8, 2, 2, QColor(226, 188, 78)); // handle
        break;
    }

    case TileType::DoorOpen: {
        drawWoodFloorBase(img);
        rectFill(img, 1, 1, 3, 14, QColor(112, 72, 34));
        rectFill(img, 1, 1, 14, 2, QColor(78, 50, 26));
        break;
    }

    case TileType::PortcullisClosed: {
        drawStoneFloorBase(img, true);
        rectFill(img, 0, 1, 16, 2, QColor(62, 64, 72));
        rectFill(img, 0, 7, 16, 2, QColor(62, 64, 72));
        for (int x = 2; x < 16; x += 4) {
            rectFill(img, x, 1, 2, 14, QColor(92, 96, 108));
            px(img, x, 2, QColor(138, 142, 158));
        }
        break;
    }

    case TileType::PortcullisOpen: {
        drawStoneFloorBase(img, true);
        rectFill(img, 0, 1, 16, 2, QColor(88, 92, 102));
        break;
    }

    case TileType::ChestClosed: {
        drawStoneFloorBase(img, false);
        ellipseFill(img, 8.0, 13.5, 5.5, 1.5, QColor(0, 0, 0, 90));
        rectFill(img, 3, 6, 10, 7, QColor(138, 86, 38));
        rectFill(img, 3, 6, 10, 3, QColor(172, 112, 52));
        rectFill(img, 3, 9, 10, 1, QColor(224, 186, 76));
        rectFill(img, 3, 6, 1, 7, QColor(224, 186, 76));
        rectFill(img, 12, 6, 1, 7, QColor(224, 186, 76));
        rectFill(img, 7, 8, 2, 3, QColor(246, 214, 96));
        break;
    }

    case TileType::ChestOpen: {
        drawStoneFloorBase(img, false);
        rectFill(img, 3, 3, 10, 4, QColor(112, 68, 30));
        rectFill(img, 3, 7, 10, 6, QColor(88, 52, 22));
        rectFill(img, 4, 8, 8, 3, QColor(28, 18, 10));
        rectFill(img, 3, 7, 1, 6, QColor(210, 174, 68));
        rectFill(img, 12, 7, 1, 6, QColor(210, 174, 68));
        break;
    }

    case TileType::TorchWall: {
        drawObliqueWall(img, QColor(84, 78, 88), QColor(54, 50, 60), QColor(24, 22, 28), QColor(112, 106, 118));
        rectFill(img, 7, 8, 2, 5, QColor(126, 80, 38));
        int f = frame % 4;
        ellipseFill(img, 8.0, 6.2, 3.0 + (f % 2) * 0.4, 3.0, QColor(238, 108, 28));
        ellipseFill(img, 8.0 + (f == 1 ? 0.5 : (f == 3 ? -0.5 : 0.0)), 5.8, 1.8, 2.2, QColor(255, 222, 86));
        break;
    }

    case TileType::Campfire: {
        drawGrassBase(img, false);
        ellipseFill(img, 8.0, 10.5, 4.5, 2.5, QColor(68, 42, 22));
        rectFill(img, 4, 10, 8, 2, QColor(118, 72, 36));
        int f = frame % 4;
        ellipseFill(img, 8.0, 8.0, 3.8, 3.4 + (f % 2) * 0.5, QColor(224, 78, 22));
        ellipseFill(img, 8.0 + (f == 1 ? 0.6 : (f == 3 ? -0.6 : 0.0)), 7.8, 2.4, 2.6, QColor(255, 198, 64));
        ellipseFill(img, 8.0, 8.4, 1.2, 1.4, QColor(255, 248, 192));
        break;
    }

    case TileType::Bed: {
        drawWoodFloorBase(img);
        rectFill(img, 2, 1, 12, 14, QColor(96, 62, 32));
        rectFill(img, 3, 2, 10, 4, QColor(238, 234, 224)); // pillow
        rectFill(img, 3, 6, 10, 8, QColor(148, 48, 52)); // blanket
        rectFill(img, 3, 6, 10, 2, QColor(228, 196, 132)); // fold
        break;
    }

    case TileType::Signpost: {
        drawGrassBase(img, false);
        rectFill(img, 7, 6, 2, 8, QColor(92, 58, 30));
        rectFill(img, 2, 3, 12, 5, QColor(156, 112, 62));
        rectFill(img, 3, 4, 10, 1, QColor(68, 44, 22));
        rectFill(img, 3, 6, 8, 1, QColor(68, 44, 22));
        break;
    }

    case TileType::Boat: {
        rectFill(img, 0, 0, 16, 16, QColor(36, 98, 152));
        ellipseFill(img, 8.0, 9.0, 6.2, 3.8, QColor(118, 76, 38));
        ellipseFill(img, 8.0, 8.6, 5.0, 2.5, QColor(162, 112, 62));
        rectFill(img, 7, 2, 2, 7, QColor(88, 56, 28)); // mast
        rectFill(img, 9, 2 + (frame % 2), 4, 5, QColor(242, 234, 212)); // sail
        break;
    }

    case TileType::LeverOff:
    case TileType::LeverOn: {
        drawStoneFloorBase(img, true);
        bool on = (type == TileType::LeverOn);
        rectFill(img, 4, 10, 8, 4, QColor(94, 92, 98));
        if (on) {
            rectFill(img, 9, 5, 2, 6, QColor(186, 186, 192));
            ellipseFill(img, 10.5, 4.5, 2.0, 2.0, QColor(92, 236, 138));
        } else {
            rectFill(img, 5, 5, 2, 6, QColor(186, 186, 192));
            ellipseFill(img, 5.5, 4.5, 2.0, 2.0, QColor(224, 78, 72));
        }
        break;
    }

    case TileType::MoonStatueOff:
    case TileType::MoonStatueOn: {
        drawGrassBase(img, false);
        bool lit = (type == TileType::MoonStatueOn);
        ellipseFill(img, 8.0, 13.8, 4.5, 1.5, QColor(0, 0, 0, 90));
        rectFill(img, 4, 10, 8, 4, QColor(122, 124, 134));
        rectFill(img, 5, 5, 6, 6, QColor(156, 162, 174));
        QColor gem = lit ? ((frame % 2 == 0) ? QColor(120, 232, 255) : QColor(196, 248, 255))
                         : QColor(74, 82, 98);
        ellipseFill(img, 8.0, 4.0, 3.0, 3.0, gem);
        if (lit) px(img, 8, 3, Qt::white);
        break;
    }

    case TileType::SevenStarPillarOff:
    case TileType::SevenStarPillarOn: {
        drawStoneFloorBase(img, true);
        bool lit = (type == TileType::SevenStarPillarOn);
        ellipseFill(img, 8.0, 13.8, 4.8, 1.6, QColor(0, 0, 0, 110));
        rectFill(img, 4, 2, 8, 12, QColor(112, 108, 126));
        rectFill(img, 5, 2, 2, 12, QColor(148, 144, 166));
        QColor rune = lit ? ((frame % 2 == 0) ? QColor(255, 214, 92) : QColor(255, 246, 172))
                          : QColor(68, 64, 82);
        rectFill(img, 7, 4, 2, 2, rune);
        rectFill(img, 7, 7, 2, 2, rune);
        rectFill(img, 7, 10, 2, 2, rune);
        break;
    }

    case TileType::MistBarrier: {
        drawGrassBase(img, false);
        int s = frame * 2;
        for (int y = 0; y < 16; ++y) {
            for (int x = 0; x < 16; ++x) {
                int v = (x + y + s) % 6;
                if (v < 3) px(img, x, y, QColor(218, 232, 246, 185));
                else px(img, x, y, QColor(148, 186, 224, 155));
            }
        }
        break;
    }

    case TileType::Portal: {
        drawStoneFloorBase(img, true);
        QColor outer = (frame % 2 == 0) ? QColor(78, 166, 242) : QColor(138, 112, 246);
        QColor inner = (frame % 2 == 0) ? QColor(196, 242, 255) : QColor(238, 216, 255);
        ellipseFill(img, 8.0, 8.0, 6.0 - (frame % 2) * 0.5, 5.2, outer);
        ellipseFill(img, 8.0, 8.0, 3.6, 3.0 + (frame % 2) * 0.4, inner);
        px(img, 8, 8, Qt::white);
        break;
    }

    case TileType::StairsDown: {
        drawStoneFloorBase(img, true);
        for (int i = 0; i < 5; ++i) {
            int shade = 92 - i * 16;
            rectFill(img, 2, 2 + i * 2, 12, 2, QColor(shade, shade, shade + 6));
        }
        rectFill(img, 2, 12, 12, 2, QColor(12, 10, 14));
        break;
    }

    case TileType::StairsUp: {
        drawStoneFloorBase(img, true);
        for (int i = 0; i < 5; ++i) {
            int shade = 72 + i * 22;
            rectFill(img, 2, 2 + i * 2, 12, 2, QColor(shade, shade - 4, shade - 10));
        }
        break;
    }

    case TileType::Count:
        break;
    }

    return QPixmap::fromImage(img);
}

void TileAtlas::buildSprites() {
    const QStringList ids = {
        QStringLiteral("rowan"),
        QStringLiteral("lyra"),
        QStringLiteral("seraphina"),
        QStringLiteral("pippa"),
        QStringLiteral("innkeeper"),
        QStringLiteral("sword_saint"),
        QStringLiteral("priestess"),
        QStringLiteral("ferryman"),
        QStringLiteral("guard"),
        QStringLiteral("villager"),
        QStringLiteral("merchant"),
        QStringLiteral("cultist"),
        QStringLiteral("soul"),
        QStringLiteral("bramble_sprite"),
        QStringLiteral("dire_wolf"),
        QStringLiteral("cult_acolyte"),
        QStringLiteral("crypt_wraith"),
        QStringLiteral("gargoyle"),
        QStringLiteral("serpent_warden"),
        QStringLiteral("seraphina_duel"),
        QStringLiteral("inquisitor_archon"),
        QStringLiteral("malakor"),
        QStringLiteral("leviathan")
    };
    for (const QString& id : ids) {
        m_sprites[id] = { makeCharacterSprite(id, 0), makeCharacterSprite(id, 1) };
    }
}

QPixmap TileAtlas::makeCharacterSprite(const QString& id, int frame) {
    QImage img(16, 16, QImage::Format_ARGB32);
    img.fill(Qt::transparent);

    const QColor skin(232, 192, 152);
    const QColor paleSkin(222, 212, 206);

    if (id == QStringLiteral("rowan")) {
        drawHumanoidBase(img, frame, QColor(74, 46, 26), skin,
                         QColor(46, 98, 168), QColor(212, 174, 78), QColor(68, 52, 38),
                         QColor(32, 74, 126));
        drawSwordOverlay(img, frame, QColor(208, 226, 244), QColor(222, 182, 78));
    } else if (id == QStringLiteral("lyra")) {
        drawHumanoidBase(img, frame, QColor(42, 62, 118), skin.lighter(104),
                         QColor(214, 228, 246), QColor(112, 198, 232), QColor(74, 108, 162),
                         QColor(138, 206, 238));
        drawStaffOverlay(img, frame, QColor(186, 154, 106), QColor(112, 226, 255));
    } else if (id == QStringLiteral("seraphina") || id == QStringLiteral("seraphina_duel")) {
        drawHumanoidBase(img, frame, QColor(168, 46, 48), skin.lighter(102),
                         QColor(172, 36, 44), QColor(238, 198, 86), QColor(88, 30, 36),
                         QColor(126, 24, 34));
        drawSwordOverlay(img, frame, QColor(238, 222, 152), QColor(218, 162, 54));
    } else if (id == QStringLiteral("pippa")) {
        drawHumanoidBase(img, frame, QColor(142, 88, 34), skin,
                         QColor(52, 128, 68), QColor(218, 186, 84), QColor(78, 56, 32),
                         QColor(38, 96, 50));
        drawStaffOverlay(img, frame, QColor(112, 78, 38), QColor(118, 242, 138));
    } else if (id == QStringLiteral("innkeeper")) {
        drawHumanoidBase(img, frame, QColor(118, 72, 42), skin,
                         QColor(156, 88, 58), QColor(232, 222, 200), QColor(78, 54, 38));
    } else if (id == QStringLiteral("sword_saint")) {
        drawHumanoidBase(img, frame, QColor(198, 196, 190), skin,
                         QColor(102, 78, 54), QColor(208, 174, 92), QColor(58, 44, 32),
                         QColor(78, 58, 40));
        drawSwordOverlay(img, frame, QColor(192, 232, 255), QColor(186, 150, 72));
    } else if (id == QStringLiteral("priestess")) {
        drawHumanoidBase(img, frame, QColor(222, 224, 232), skin.lighter(103),
                         QColor(218, 206, 172), QColor(198, 158, 68), QColor(146, 128, 98),
                         QColor(92, 68, 128));
        drawStaffOverlay(img, frame, QColor(214, 184, 108), QColor(255, 228, 132));
    } else if (id == QStringLiteral("ferryman")) {
        drawHumanoidBase(img, frame, QColor(88, 72, 58), skin.darker(108),
                         QColor(52, 88, 118), QColor(186, 158, 92), QColor(52, 46, 40),
                         QColor(), true, QColor(92, 64, 38));
    } else if (id == QStringLiteral("guard")) {
        drawHumanoidBase(img, frame, QColor(122, 128, 142), skin,
                         QColor(138, 146, 162), QColor(188, 62, 54), QColor(82, 88, 100),
                         QColor(), true, QColor(168, 176, 192));
        drawSwordOverlay(img, frame, QColor(206, 212, 224), QColor(172, 142, 62));
    } else if (id == QStringLiteral("merchant")) {
        drawHumanoidBase(img, frame, QColor(84, 52, 32), skin,
                         QColor(136, 98, 42), QColor(238, 202, 88), QColor(72, 52, 34),
                         QColor(), true, QColor(112, 42, 48));
    } else if (id == QStringLiteral("cultist") || id == QStringLiteral("cult_acolyte")) {
        drawHumanoidBase(img, frame, QColor(36, 22, 44), paleSkin,
                         QColor(68, 28, 62), QColor(196, 56, 78), QColor(34, 18, 38),
                         QColor(46, 18, 46), true, QColor(56, 20, 52));
    } else if (id == QStringLiteral("soul")) {
        int bob = (frame & 1);
        ellipseFill(img, 8.0, 8.0 + bob, 4.2, 5.2, QColor(112, 212, 242, 190));
        ellipseFill(img, 8.0, 6.2 + bob, 2.8, 2.8, QColor(196, 244, 255, 220));
        px(img, 7, 6 + bob, QColor(32, 82, 128));
        px(img, 9, 6 + bob, QColor(32, 82, 128));
    } else if (id == QStringLiteral("bramble_sprite")) {
        int bob = (frame & 1);
        ellipseFill(img, 8.0, 14.0, 4.0, 1.4, QColor(0, 0, 0, 90));
        ellipseFill(img, 8.0, 8.5 + bob, 4.6, 4.2, QColor(48, 126, 52));
        ellipseFill(img, 7.2, 7.5 + bob, 3.0, 2.6, QColor(88, 178, 72));
        px(img, 6, 8 + bob, QColor(255, 222, 76));
        px(img, 10, 8 + bob, QColor(255, 222, 76));
        px(img, 8, 3 + bob, QColor(218, 66, 88));
    } else if (id == QStringLiteral("dire_wolf")) {
        int step = (frame & 1);
        ellipseFill(img, 8.0, 13.8, 5.5, 1.6, QColor(0, 0, 0, 95));
        rectFill(img, 3, 7, 9, 4, QColor(88, 86, 94));
        rectFill(img, 10, 5, 4, 4, QColor(102, 100, 110));
        px(img, 12, 6, QColor(246, 88, 72)); // eye
        px(img, 14, 7, QColor(28, 24, 24)); // snout
        px(img, 10, 4, QColor(78, 76, 86)); // ear
        rectFill(img, 3 + step, 11, 2, 3, QColor(68, 66, 74));
        rectFill(img, 9 - step, 11, 2, 3, QColor(68, 66, 74));
        rectFill(img, 1, 7, 2, 2, QColor(72, 70, 78)); // tail
    } else if (id == QStringLiteral("crypt_wraith")) {
        int bob = (frame & 1);
        ellipseFill(img, 8.0, 8.0 + bob, 5.0, 5.8, QColor(52, 42, 76, 225));
        ellipseFill(img, 8.0, 5.0 + bob, 3.0, 2.8, QColor(18, 12, 28));
        px(img, 7, 5 + bob, QColor(148, 246, 255));
        px(img, 9, 5 + bob, QColor(148, 246, 255));
        drawSwordOverlay(img, frame, QColor(148, 224, 248), QColor(88, 72, 126));
    } else if (id == QStringLiteral("gargoyle")) {
        int bob = (frame & 1);
        ellipseFill(img, 8.0, 14.0, 5.0, 1.5, QColor(0, 0, 0, 105));
        // Wings
        rectFill(img, 1, 4 + bob, 4, 6, QColor(92, 86, 96));
        rectFill(img, 11, 4 + bob, 4, 6, QColor(92, 86, 96));
        rectFill(img, 5, 5 + bob, 6, 8, QColor(122, 116, 128));
        rectFill(img, 6, 2 + bob, 4, 4, QColor(138, 132, 144));
        px(img, 7, 4 + bob, QColor(246, 96, 62));
        px(img, 9, 4 + bob, QColor(246, 96, 62));
    } else if (id == QStringLiteral("serpent_warden")) {
        int sway = (frame & 1);
        ellipseFill(img, 8.0, 14.0, 5.5, 1.6, QColor(0, 0, 0, 110));
        ellipseFill(img, 8.0, 11.0, 5.2, 3.0, QColor(36, 112, 92));
        rectFill(img, 6 + sway, 5, 4, 6, QColor(52, 152, 118));
        ellipseFill(img, 8.0 + sway, 4.0, 3.2, 2.8, QColor(68, 178, 136));
        px(img, 7 + sway, 3, QColor(255, 224, 68));
        px(img, 9 + sway, 3, QColor(255, 224, 68));
        drawStaffOverlay(img, frame, QColor(68, 92, 62), QColor(224, 108, 255));
    } else if (id == QStringLiteral("inquisitor_archon")) {
        drawHumanoidBase(img, frame, QColor(42, 26, 52), paleSkin,
                         QColor(96, 22, 54), QColor(238, 196, 84), QColor(48, 16, 36),
                         QColor(68, 12, 38), true, QColor(126, 28, 62));
        drawSwordOverlay(img, frame, QColor(255, 112, 148), QColor(238, 198, 72));
    } else if (id == QStringLiteral("malakor")) {
        int bob = (frame & 1);
        ellipseFill(img, 8.0, 14.0, 5.8, 1.8, QColor(0, 0, 0, 120));
        drawHumanoidBase(img, frame, QColor(228, 224, 236), paleSkin,
                         QColor(72, 16, 48), QColor(250, 206, 86), QColor(38, 10, 28),
                         QColor(46, 8, 32));
        px(img, 6, 4 + bob, QColor(255, 72, 92));
        px(img, 9, 4 + bob, QColor(255, 72, 92));
        drawStaffOverlay(img, frame, QColor(88, 36, 62), QColor(255, 68, 118));
    } else if (id == QStringLiteral("leviathan")) {
        int wave = (frame & 1);
        ellipseFill(img, 8.0, 13.5, 7.0, 2.2, QColor(16, 52, 98, 190));
        ellipseFill(img, 8.0, 8.8 + wave, 6.2, 5.0, QColor(24, 88, 126));
        ellipseFill(img, 8.0, 7.2 + wave, 4.8, 4.0, QColor(42, 132, 168));
        // Horns / fins
        rectFill(img, 2, 3 + wave, 2, 5, QColor(92, 196, 212));
        rectFill(img, 12, 3 + wave, 2, 5, QColor(92, 196, 212));
        // Eyes
        rectFill(img, 5, 6 + wave, 2, 2, QColor(255, 92, 64));
        rectFill(img, 9, 6 + wave, 2, 2, QColor(255, 92, 64));
        // Maw
        rectFill(img, 6, 9 + wave, 4, 2, QColor(18, 22, 36));
        px(img, 6, 9 + wave, Qt::white);
        px(img, 9, 9 + wave, Qt::white);
    } else {
        drawHumanoidBase(img, frame, QColor(102, 72, 42), skin,
                         QColor(88, 118, 72), QColor(186, 156, 86), QColor(68, 56, 42));
    }

    return QPixmap::fromImage(img);
}

void TileAtlas::buildPortraits() {
    const QStringList ids = {
        QStringLiteral("rowan"),
        QStringLiteral("lyra"),
        QStringLiteral("seraphina"),
        QStringLiteral("pippa"),
        QStringLiteral("aldous"),
        QStringLiteral("marta"),
        QStringLiteral("evelyn"),
        QStringLiteral("malakor"),
        QStringLiteral("ferryman"),
        QStringLiteral("merchant"),
        QStringLiteral("guard"),
        QStringLiteral("villager"),
        QStringLiteral("cultist"),
        QStringLiteral("soul")
    };
    for (const QString& id : ids) {
        m_portraits[id] = makePortrait(id);
    }
}

QPixmap TileAtlas::makePortrait(const QString& id) {
    QImage img(32, 32, QImage::Format_ARGB32);
    img.fill(Qt::transparent);

    const QColor skin(234, 194, 156);
    const QColor fairSkin(242, 208, 178);
    const QColor paleSkin(218, 208, 206);

    QPainter p(&img);
    if (id == QStringLiteral("rowan")) {
        drawPortraitFrame(p, QColor(36, 62, 98), QColor(18, 32, 54));
        p.end();
        drawPortraitBust(img, skin, QColor(82, 50, 26), QColor(42, 96, 158),
                         QColor(46, 98, 168), QColor(226, 186, 82));
    } else if (id == QStringLiteral("lyra")) {
        drawPortraitFrame(p, QColor(44, 78, 118), QColor(20, 42, 72));
        p.end();
        drawPortraitBust(img, fairSkin, QColor(46, 72, 134), QColor(68, 168, 218),
                         QColor(214, 232, 248), QColor(112, 196, 232), true, false, true, false, false, true);
    } else if (id == QStringLiteral("seraphina")) {
        drawPortraitFrame(p, QColor(98, 34, 38), QColor(44, 16, 22));
        p.end();
        drawPortraitBust(img, fairSkin, QColor(168, 42, 48), QColor(138, 62, 42),
                         QColor(162, 34, 44), QColor(238, 198, 86), true);
    } else if (id == QStringLiteral("pippa")) {
        drawPortraitFrame(p, QColor(38, 76, 48), QColor(18, 42, 26));
        p.end();
        drawPortraitBust(img, skin, QColor(156, 92, 36), QColor(58, 146, 72),
                         QColor(52, 126, 68), QColor(228, 196, 96), true, false, false, false, false, true);
    } else if (id == QStringLiteral("aldous")) {
        drawPortraitFrame(p, QColor(78, 56, 36), QColor(38, 24, 14));
        p.end();
        drawPortraitBust(img, skin.darker(104), QColor(204, 200, 194), QColor(68, 54, 42),
                         QColor(102, 78, 52), QColor(198, 164, 84), false, true);
    } else if (id == QStringLiteral("marta")) {
        drawPortraitFrame(p, QColor(88, 58, 40), QColor(42, 28, 18));
        p.end();
        drawPortraitBust(img, skin, QColor(148, 108, 78), QColor(78, 56, 36),
                         QColor(156, 86, 56), QColor(232, 222, 200), true);
    } else if (id == QStringLiteral("evelyn")) {
        drawPortraitFrame(p, QColor(68, 52, 92), QColor(32, 22, 48));
        p.end();
        drawPortraitBust(img, fairSkin, QColor(222, 224, 234), QColor(112, 98, 168),
                         QColor(216, 204, 172), QColor(218, 176, 72), true, false, true);
    } else if (id == QStringLiteral("malakor")) {
        drawPortraitFrame(p, QColor(74, 16, 38), QColor(28, 8, 18));
        p.end();
        drawPortraitBust(img, paleSkin, QColor(218, 214, 228), QColor(255, 68, 86),
                         QColor(74, 16, 48), QColor(248, 204, 82), false, true, true);
    } else if (id == QStringLiteral("ferryman")) {
        drawPortraitFrame(p, QColor(34, 62, 86), QColor(18, 34, 52));
        p.end();
        drawPortraitBust(img, skin.darker(110), QColor(92, 74, 58), QColor(52, 88, 112),
                         QColor(52, 88, 118), QColor(186, 158, 92), false, true);
    } else if (id == QStringLiteral("merchant")) {
        drawPortraitFrame(p, QColor(88, 68, 32), QColor(42, 30, 14));
        p.end();
        drawPortraitBust(img, skin, QColor(78, 48, 28), QColor(92, 62, 34),
                         QColor(138, 96, 42), QColor(242, 206, 92), false, true);
    } else if (id == QStringLiteral("guard")) {
        drawPortraitFrame(p, QColor(62, 68, 82), QColor(30, 34, 42));
        p.end();
        drawPortraitBust(img, skin, QColor(118, 124, 138), QColor(62, 72, 92),
                         QColor(138, 146, 162), QColor(188, 62, 54));
    } else if (id == QStringLiteral("cultist")) {
        drawPortraitFrame(p, QColor(56, 20, 48), QColor(24, 10, 22));
        p.end();
        drawPortraitBust(img, paleSkin, QColor(42, 24, 46), QColor(232, 72, 96),
                         QColor(68, 28, 62), QColor(196, 56, 78), false, false, false, true);
    } else if (id == QStringLiteral("soul")) {
        drawPortraitFrame(p, QColor(20, 56, 78), QColor(10, 28, 42));
        p.end();
        drawPortraitBust(img, QColor(168, 232, 250), QColor(122, 212, 242), QColor(255, 255, 255),
                         QColor(72, 168, 208), QColor(198, 244, 255), true, false, false, false, true);
    } else {
        drawPortraitFrame(p, QColor(58, 72, 48), QColor(28, 36, 22));
        p.end();
        drawPortraitBust(img, skin, QColor(102, 72, 42), QColor(68, 52, 34),
                         QColor(88, 118, 72), QColor(186, 156, 86));
    }

    // Re-draw crisp inner gold corner dots
    px(img, 2, 2, QColor(242, 206, 112));
    px(img, 29, 2, QColor(242, 206, 112));
    px(img, 2, 29, QColor(242, 206, 112));
    px(img, 29, 29, QColor(242, 206, 112));

    return QPixmap::fromImage(img);
}

void TileAtlas::buildCommandIcons() {
    const QStringList ids = {
        QStringLiteral("attack"),
        QStringLiteral("cast"),
        QStringLiteral("talk"),
        QStringLiteral("look"),
        QStringLiteral("get"),
        QStringLiteral("use"),
        QStringLiteral("inventory"),
        QStringLiteral("rest"),
        QStringLiteral("save"),
        QStringLiteral("journal")
    };
    for (const QString& id : ids) {
        m_commandIcons[id] = makeCommandIcon(id);
    }
}

QPixmap TileAtlas::makeCommandIcon(const QString& id) {
    QImage img(24, 24, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, false);

    if (id == QStringLiteral("attack")) {
        // Crossed blade
        p.setPen(QPen(QColor(218, 228, 242), 2.5));
        p.drawLine(5, 19, 19, 5);
        p.setPen(QPen(QColor(238, 192, 82), 2.5));
        p.drawLine(6, 14, 11, 19);
        p.setPen(QPen(QColor(214, 82, 72), 2));
        p.drawLine(17, 5, 19, 7);
    } else if (id == QStringLiteral("cast")) {
        // Glowing arcane star
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(84, 186, 255));
        p.drawEllipse(6, 6, 12, 12);
        p.setBrush(QColor(216, 246, 255));
        p.drawEllipse(9, 9, 6, 6);
        p.setPen(QPen(QColor(255, 228, 118), 2));
        p.drawLine(12, 2, 12, 22);
        p.drawLine(2, 12, 22, 12);
    } else if (id == QStringLiteral("talk")) {
        p.setBrush(QColor(246, 232, 192));
        p.setPen(QPen(QColor(112, 78, 36), 2));
        p.drawRoundedRect(3, 4, 18, 12, 3, 3);
        QPolygon tail;
        tail << QPoint(7, 16) << QPoint(6, 21) << QPoint(12, 16);
        p.drawPolygon(tail);
        p.drawLine(7, 8, 17, 8);
        p.drawLine(7, 12, 14, 12);
    } else if (id == QStringLiteral("look")) {
        p.setBrush(QColor(244, 240, 228));
        p.setPen(QPen(QColor(208, 168, 72), 2));
        p.drawEllipse(3, 7, 18, 10);
        p.setBrush(QColor(56, 148, 206));
        p.setPen(Qt::NoPen);
        p.drawEllipse(9, 9, 6, 6);
        p.setBrush(QColor(18, 28, 42));
        p.drawEllipse(11, 11, 2, 2);
    } else if (id == QStringLiteral("get")) {
        // Open gauntlet / gem pickup
        p.setBrush(QColor(246, 196, 72));
        p.setPen(QPen(QColor(118, 76, 22), 1.5));
        QPolygon gem;
        gem << QPoint(12, 4) << QPoint(18, 10) << QPoint(12, 16) << QPoint(6, 10);
        p.drawPolygon(gem);
        p.setPen(QPen(QColor(238, 212, 152), 2.5));
        p.drawLine(5, 19, 19, 19);
    } else if (id == QStringLiteral("use")) {
        // Golden key
        p.setPen(QPen(QColor(244, 204, 86), 2.5));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(4, 7, 8, 8);
        p.drawLine(12, 11, 20, 11);
        p.drawLine(17, 11, 17, 15);
        p.drawLine(20, 11, 20, 14);
    } else if (id == QStringLiteral("inventory")) {
        // Leather pack
        p.setBrush(QColor(156, 98, 48));
        p.setPen(QPen(QColor(82, 48, 20), 2));
        p.drawRoundedRect(5, 7, 14, 13, 3, 3);
        p.setPen(QPen(QColor(238, 198, 84), 2));
        p.drawArc(8, 3, 8, 8, 0, 180 * 16);
        p.fillRect(11, 12, 2, 4, QColor(238, 198, 84));
    } else if (id == QStringLiteral("rest")) {
        // Warm campfire / crescent moon
        p.setBrush(QColor(246, 214, 96));
        p.setPen(Qt::NoPen);
        p.drawEllipse(5, 4, 14, 14);
        p.setBrush(QColor(44, 32, 22));
        p.drawEllipse(9, 2, 12, 12);
        p.setPen(QPen(QColor(255, 138, 52), 2));
        p.drawLine(7, 20, 17, 20);
    } else if (id == QStringLiteral("save")) {
        // Wax-sealed scroll
        p.setBrush(QColor(242, 224, 178));
        p.setPen(QPen(QColor(112, 78, 36), 2));
        p.drawRect(5, 4, 14, 16);
        p.setBrush(QColor(186, 46, 46));
        p.setPen(Qt::NoPen);
        p.drawEllipse(9, 12, 6, 6);
        p.setPen(QPen(QColor(112, 78, 36), 1.5));
        p.drawLine(8, 8, 16, 8);
    } else if (id == QStringLiteral("journal")) {
        // Open tome
        p.setBrush(QColor(126, 44, 36));
        p.setPen(QPen(QColor(224, 184, 88), 1.5));
        p.drawRect(3, 5, 18, 14);
        p.fillRect(5, 7, 6, 10, QColor(246, 232, 196));
        p.fillRect(13, 7, 6, 10, QColor(246, 232, 196));
    }

    p.end();
    return QPixmap::fromImage(img);
}

void TileAtlas::buildItemIcons() {
    auto make = [](const std::function<void(QPainter&)>& fn) {
        QImage img(16, 16, QImage::Format_ARGB32);
        img.fill(Qt::transparent);
        QPainter p(&img);
        fn(p);
        p.end();
        return QPixmap::fromImage(img);
    };

    m_itemIcons[QStringLiteral("potion_red")] = make([](QPainter& p) {
        p.fillRect(6, 2, 4, 3, QColor(186, 142, 82));
        p.setBrush(QColor(214, 48, 56)); p.setPen(QColor(248, 224, 224));
        p.drawEllipse(3, 5, 10, 9);
    });
    m_itemIcons[QStringLiteral("potion_blue")] = make([](QPainter& p) {
        p.fillRect(6, 2, 4, 3, QColor(186, 142, 82));
        p.setBrush(QColor(52, 128, 228)); p.setPen(QColor(214, 238, 255));
        p.drawEllipse(3, 5, 10, 9);
    });
    m_itemIcons[QStringLiteral("elixir")] = make([](QPainter& p) {
        p.fillRect(6, 1, 4, 3, QColor(246, 206, 86));
        p.setBrush(QColor(112, 238, 224)); p.setPen(Qt::white);
        p.drawEllipse(3, 4, 10, 10);
    });
    m_itemIcons[QStringLiteral("ale")] = make([](QPainter& p) {
        p.setBrush(QColor(178, 106, 38)); p.setPen(QColor(92, 52, 18));
        p.drawRect(4, 5, 8, 9);
        p.fillRect(4, 3, 8, 3, QColor(246, 238, 212));
    });
    m_itemIcons[QStringLiteral("sword")] = make([](QPainter& p) {
        p.setPen(QPen(QColor(216, 228, 242), 2));
        p.drawLine(3, 13, 13, 3);
        p.setPen(QPen(QColor(238, 194, 78), 2));
        p.drawLine(4, 9, 8, 13);
    });
    m_itemIcons[QStringLiteral("shield")] = make([](QPainter& p) {
        p.setBrush(QColor(142, 152, 168)); p.setPen(QColor(224, 186, 82));
        QPolygon sh; sh << QPoint(3, 3) << QPoint(13, 3) << QPoint(12, 10) << QPoint(8, 14) << QPoint(4, 10);
        p.drawPolygon(sh);
    });
    m_itemIcons[QStringLiteral("helm")] = make([](QPainter& p) {
        p.setBrush(QColor(166, 174, 188)); p.setPen(QColor(78, 82, 92));
        p.drawChord(3, 3, 10, 11, 0, 180 * 16);
        p.fillRect(6, 7, 4, 4, QColor(42, 46, 56));
    });
    m_itemIcons[QStringLiteral("armor")] = make([](QPainter& p) {
        p.setBrush(QColor(126, 98, 68)); p.setPen(QColor(218, 186, 96));
        p.drawRect(4, 3, 8, 10);
        p.drawRect(2, 3, 2, 5);
        p.drawRect(12, 3, 2, 5);
    });
    m_itemIcons[QStringLiteral("ring")] = make([](QPainter& p) {
        p.setPen(QPen(QColor(246, 206, 78), 2)); p.setBrush(Qt::NoBrush);
        p.drawEllipse(4, 5, 8, 8);
        p.fillRect(7, 3, 2, 3, QColor(112, 232, 255));
    });
    m_itemIcons[QStringLiteral("key")] = make([](QPainter& p) {
        p.setPen(QPen(QColor(246, 208, 86), 2)); p.setBrush(Qt::NoBrush);
        p.drawEllipse(2, 5, 6, 6);
        p.drawLine(8, 8, 14, 8);
        p.drawLine(12, 8, 12, 11);
    });
    m_itemIcons[QStringLiteral("torch")] = make([](QPainter& p) {
        p.fillRect(7, 6, 2, 8, QColor(138, 88, 42));
        p.setBrush(QColor(255, 168, 46)); p.setPen(Qt::NoPen);
        p.drawEllipse(5, 2, 6, 6);
        p.setBrush(QColor(255, 244, 142));
        p.drawEllipse(6, 3, 4, 4);
    });
}
