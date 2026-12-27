#include "TileAtlas.h"
#include <QFile>
#include <QHash>
#include <QImage>
#include <QPainter>
#include <QString>
#include <QtMath>
#include <algorithm>

namespace {

constexpr int P = TileAtlas::PORTRAIT_SIZE;
constexpr int C = TileAtlas::COMMAND_ICON_SIZE;
constexpr int I = TileAtlas::ITEM_ICON_SIZE;

inline int hash2D(int x, int y, int seed = 1337) {
    unsigned int h = static_cast<unsigned int>(x * 374761393 + y * 668265263 + seed * 1442695041);
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<int>((h ^ (h >> 16)) & 0xFFu);
}

inline QRgb rgb(int r, int g, int b, int a = 255) {
    return qRgba(r, g, b, a);
}

inline QRgb shade(QRgb c, int num, int den = 100) {
    return qRgba(qBound(0, qRed(c) * num / den, 255),
                 qBound(0, qGreen(c) * num / den, 255),
                 qBound(0, qBlue(c) * num / den, 255),
                 qAlpha(c));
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

    void ellipse(int cx, int cy, int rx, int ry, QRgb c) {
        if (rx <= 0 || ry <= 0) return;
        const int rx2 = rx * rx;
        const int ry2 = ry * ry;
        for (int y = -ry; y <= ry; ++y) {
            for (int x = -rx; x <= rx; ++x) {
                if (x * x * ry2 + y * y * rx2 <= rx2 * ry2) set(cx + x, cy + y, c);
            }
        }
    }
};

QPixmap finishImage(const QImage& img) {
    return QPixmap::fromImage(img);
}

QPixmap finishTile(const Canvas& c) { return finishImage(c.img); }
QPixmap finishSprite(const Canvas& c) { return finishImage(c.img); }
QPixmap finishPortrait(const Canvas& c) { return finishImage(c.img); }
QPixmap finishCommand(const Canvas& c) { return finishImage(c.img); }
QPixmap finishItem(const Canvas& c) { return finishImage(c.img); }

void drawFlamePixels(Canvas& c, int cx, int cy, int frame) {
    const int sway = (frame & 1) ? 1 : 0;
    c.ellipse(cx + sway, cy - 4, 3, 5, Pal::Lava2);
    c.ellipse(cx, cy - 5, 2, 4, Pal::Lava3);
    c.set(cx, cy - 7, Pal::Lava4);
    c.set(cx + sway, cy - 6, Pal::Lava4);
    c.set(cx - 1, cy - 3, Pal::Lava3);
}

void drawPortrait(Canvas& c, QRgb bg, QRgb skin, QRgb hair, QRgb eyes, QRgb outfit, QRgb trim,
                  bool longHair, bool beard, bool circlet, bool hood, bool spirit) {
    c.fill(bg);
    c.box(0, 0, c.w, c.h, Pal::FrameD);
    c.box(1, 1, c.w - 2, c.h - 2, Pal::FrameG);
    c.box(2, 2, c.w - 4, c.h - 4, Pal::FrameD);
    c.box(3, 3, c.w - 6, c.h - 6, Pal::FrameG);

    c.rect(12, 44, 40, 16, outfit);
    c.hline(16, 47, 44, trim);
    c.rect(30, 46, 4, 4, Pal::Gold);

    if (longHair) c.rect(16, 20, 32, 28, hair);
    if (hood) {
        c.rect(16, 12, 32, 32, outfit);
        c.rect(20, 20, 24, 20, skin);
    }

    c.ellipse(32, 30, 12, 14, skin);
    c.set(26, 28, eyes); c.set(27, 28, eyes);
    c.set(37, 28, eyes); c.set(38, 28, eyes);
    c.set(26, 27, rgb(244, 244, 236)); c.set(37, 27, rgb(244, 244, 236));
    c.set(31, 33, Pal::SkinD); c.set(32, 33, Pal::SkinD);
    c.hline(28, 35, 38, spirit ? Pal::Magic : rgb(156, 76, 72));

    if (!hood) {
        c.ellipse(32, 18, 14, 8, hair);
        c.rect(18, 18, 28, 6, hair);
        if (longHair) {
            c.rect(16, 20, 5, 22, hair);
            c.rect(43, 20, 5, 22, hair);
        }
    }
    if (beard) {
        c.rect(24, 38, 16, 8, hair);
        c.hline(26, 37, 36, hair);
    }
    if (circlet) {
        c.hline(22, 41, 18, Pal::Gold);
        c.rect(30, 14, 4, 4, Pal::Magic);
    }
}

} // namespace

static void initTilesetResource() { Q_INIT_RESOURCE(tileset); }

TileAtlas::TileAtlas() {
    loadTileset();
    buildPortraits();
    buildCommandIcons();
    buildItemIcons();
}

void TileAtlas::loadTileset() {
    initTilesetResource(); // 靜態函式庫內的資源需要手動註冊
    QImage sheet(QStringLiteral(":/assets/tileset.png"));
    QFile index(QStringLiteral(":/assets/tileset.tsv"));
    if (sheet.isNull() || !index.open(QIODevice::ReadOnly)) {
        qWarning("TileAtlas: 無法載入 assets/tileset");
        return;
    }
    m_sheet = QPixmap::fromImage(sheet);
    // 已探索但目前看不到的區域使用壓暗版本，透明部分維持透明
    QImage dim = sheet.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter p(&dim);
    p.setCompositionMode(QPainter::CompositionMode_SourceAtop);
    p.fillRect(dim.rect(), QColor(8, 7, 12, 150));
    p.end();
    m_dimSheet = QPixmap::fromImage(dim);

    while (!index.atEnd()) {
        const QList<QByteArray> f = index.readLine().trimmed().split('\t');
        if (f.size() < 9 || f[0].startsWith('#')) continue;
        QVector<Tile>& frames = m_tiles[f[0].toInt()];
        const int frame = f[1].toInt();
        if (frames.size() <= frame) frames.resize(frame + 1);
        frames[frame].src = QRect(f[2].toInt(), f[3].toInt(), f[4].toInt(), f[5].toInt());
        frames[frame].origin = QPoint(f[6].toInt(), f[7].toInt());
        if (f.size() > 9) frames[frame].pixelsPerUnit = qMax(1, f[9].toInt());
    }
}

const TileAtlas::Tile* TileAtlas::tile(int id, int frame) const {
    auto it = m_tiles.constFind(id);
    if (it == m_tiles.constEnd() || it->isEmpty()) return nullptr;
    return &it->at(qAbs(frame) % it->size());
}

void TileAtlas::draw(QPainter& p, int id, int frame, const QPointF& at, double scale, bool dim) const {
    const Tile* t = tile(id, frame);
    if (!t) return;
    const QPixmap& sheet = dim ? m_dimSheet : m_sheet;
    const QPointF pos = at + QPointF(t->origin) * scale;
    p.drawPixmap(QRectF(pos, t->logicalSize() * scale), sheet, QRectF(t->src));
}

QImage TileAtlas::tileImage(int id, int frame) const {
    const Tile* t = tile(id, frame);
    return t ? m_sheet.copy(t->src).toImage() : QImage();
}

bool TileAtlas::covers(int id, const QPointF& at) const {
    const Tile* t = tile(id);
    if (!t) return false;
    const QPointF px = (at - QPointF(t->origin)) * t->pixelsPerUnit;
    const QPoint q(qFloor(px.x()), qFloor(px.y()));
    if (!QRect(QPoint(0, 0), t->src.size()).contains(q)) return false; // 多數圖塊在這裡就排除，不必取圖
    return tileImage(id).pixelColor(q).alpha() >= 128;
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

void TileAtlas::buildPortraits() {
    const QStringList ids = {
        QStringLiteral("rowan"), QStringLiteral("lyra"), QStringLiteral("seraphina"),
        QStringLiteral("pippa"), QStringLiteral("aldous"), QStringLiteral("marta"),
        QStringLiteral("evelyn"), QStringLiteral("malakor"), QStringLiteral("ferryman"),
        QStringLiteral("merchant"), QStringLiteral("guard"), QStringLiteral("villager"),
        QStringLiteral("cultist"), QStringLiteral("soul"),
        QStringLiteral("chen_weisha"), QStringLiteral("scholar"), QStringLiteral("arbao"),
        QStringLiteral("blind_gammer"), QStringLiteral("white_maiden"), QStringLiteral("snow_guard")
    };
    for (const QString& id : ids) {
        m_portraits[id] = makePortrait(id);
    }
}

QPixmap TileAtlas::makePortrait(const QString& id) {
    Canvas c(P, false);
    if (id == QStringLiteral("rowan")) {
        drawPortrait(c, rgb(28, 52, 92), Pal::Skin, Pal::HairBr, rgb(36, 84, 148), Pal::ClothB, Pal::Gold, false, false, false, false, false);
    } else if (id == QStringLiteral("lyra")) {
        drawPortrait(c, rgb(32, 64, 104), Pal::SkinL, Pal::HairBl, Pal::Magic, Pal::ClothW, Pal::Magic, true, false, true, false, false);
    } else if (id == QStringLiteral("seraphina")) {
        drawPortrait(c, rgb(88, 28, 32), Pal::SkinL, Pal::HairRd, rgb(128, 52, 36), Pal::ClothR, Pal::Gold, true, false, false, false, false);
    } else if (id == QStringLiteral("pippa")) {
        drawPortrait(c, rgb(28, 68, 40), Pal::Skin, rgb(148, 88, 32), Pal::ClothG, Pal::ClothG, Pal::Gold, true, false, false, false, false);
    } else if (id == QStringLiteral("aldous")) {
        drawPortrait(c, rgb(68, 48, 28), Pal::SkinD, Pal::HairGy, Pal::HairBr, rgb(96, 72, 48), Pal::Gold, false, true, false, false, false);
    } else if (id == QStringLiteral("marta")) {
        drawPortrait(c, rgb(80, 52, 32), Pal::Skin, rgb(140, 100, 68), Pal::HairBr, rgb(148, 80, 48), Pal::Parchment, true, false, false, false, false);
    } else if (id == QStringLiteral("evelyn")) {
        drawPortrait(c, rgb(56, 40, 80), Pal::SkinL, Pal::HairGy, rgb(104, 88, 156), rgb(208, 196, 160), Pal::Gold, true, false, true, false, false);
    } else if (id == QStringLiteral("malakor")) {
        drawPortrait(c, rgb(64, 12, 32), rgb(208, 196, 196), Pal::HairGy, rgb(255, 56, 72), rgb(68, 12, 44), Pal::Gold, false, true, true, false, false);
    } else if (id == QStringLiteral("ferryman")) {
        drawPortrait(c, rgb(28, 52, 76), Pal::SkinD, rgb(84, 68, 52), rgb(44, 80, 104), rgb(44, 80, 108), Pal::GoldD, false, true, false, false, false);
    } else if (id == QStringLiteral("merchant")) {
        drawPortrait(c, rgb(80, 60, 24), Pal::Skin, Pal::HairBr, Pal::HairBr, rgb(132, 92, 36), Pal::Gold, false, true, false, false, false);
    } else if (id == QStringLiteral("guard")) {
        drawPortrait(c, rgb(52, 56, 68), Pal::Skin, Pal::Iron, rgb(52, 64, 84), Pal::Iron, Pal::ClothR, false, false, false, false, false);
    } else if (id == QStringLiteral("cultist")) {
        drawPortrait(c, rgb(48, 16, 40), rgb(208, 196, 196), Pal::HairBk, rgb(220, 64, 84), rgb(64, 24, 56), Pal::ClothR, false, false, false, true, false);
    } else if (id == QStringLiteral("soul")) {
        drawPortrait(c, rgb(16, 48, 72), rgb(156, 220, 240), rgb(112, 196, 228), rgb(244, 252, 255), rgb(64, 148, 188), Pal::Magic, true, false, false, false, true);
    } else if (id == QStringLiteral("chen_weisha")) {
        drawPortrait(c, rgb(28, 60, 68), Pal::Skin, Pal::HairGy, rgb(44, 88, 100), rgb(48, 116, 132), Pal::Gold, false, true, true, false, false);
    } else if (id == QStringLiteral("scholar")) {
        drawPortrait(c, rgb(40, 52, 80), Pal::SkinL, Pal::HairBk, rgb(48, 64, 96), rgb(88, 112, 154), Pal::Parchment, false, false, false, false, false);
    } else if (id == QStringLiteral("arbao")) {
        drawPortrait(c, rgb(28, 68, 92), Pal::SkinL, Pal::HairBk, rgb(36, 92, 128), rgb(66, 148, 192), Pal::Parchment, true, false, false, false, false);
    } else if (id == QStringLiteral("blind_gammer")) {
        drawPortrait(c, rgb(64, 56, 48), Pal::SkinD, Pal::HairGy, Pal::HairGy, rgb(118, 104, 88), Pal::Parchment, true, false, false, false, false);
    } else if (id == QStringLiteral("white_maiden")) {
        drawPortrait(c, rgb(44, 60, 72), Pal::SkinL, Pal::HairBk, rgb(76, 132, 132), Pal::ClothW, rgb(118, 186, 178), true, false, true, false, false);
    } else if (id == QStringLiteral("snow_guard")) {
        drawPortrait(c, rgb(60, 48, 36), Pal::Skin, Pal::IronD, rgb(64, 48, 36), rgb(116, 96, 76), Pal::ClothR, false, true, false, false, false);
    } else {
        drawPortrait(c, rgb(48, 60, 40), Pal::Skin, Pal::HairBr, Pal::HairBr, rgb(80, 108, 64), Pal::GoldD, false, false, false, false, false);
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
    Canvas c(C, true);
    c.rect(2, 2, 28, 28, rgb(48, 32, 16));
    c.box(2, 2, 28, 28, Pal::GoldD);
    c.box(3, 3, 26, 26, Pal::Gold);
    if (id == QStringLiteral("attack")) {
        c.vline(10, 20, 24, Pal::Wood1);
        c.hline(8, 14, 19, Pal::Gold);
        for (int i = 0; i < 10; ++i) c.set(14 + i, 18 - i, (i > 6) ? rgb(236, 240, 248) : Pal::Iron);
    } else if (id == QStringLiteral("cast")) {
        c.vline(16, 7, 25, Pal::Gold);
        c.hline(7, 25, 16, Pal::Gold);
        c.ellipse(16, 16, 3, 3, Pal::Magic);
    } else if (id == QStringLiteral("talk")) {
        c.rect(7, 8, 18, 12, Pal::Parchment);
        c.box(7, 8, 18, 12, Pal::Wood1);
        c.rect(9, 20, 4, 4, Pal::Parchment);
        c.hline(10, 21, 12, Pal::Wood1);
        c.hline(10, 18, 16, Pal::Wood1);
    } else if (id == QStringLiteral("look")) {
        c.ellipse(16, 16, 10, 6, Pal::Parchment);
        c.ellipse(16, 16, 4, 4, Pal::ClothB);
        c.ellipse(16, 16, 2, 2, Pal::Ink);
    } else if (id == QStringLiteral("get")) {
        c.ellipse(16, 12, 5, 5, Pal::Gold);
        c.set(16, 11, rgb(255, 236, 140));
        c.hline(9, 23, 24, Pal::Parchment);
    } else if (id == QStringLiteral("use")) {
        c.rect(8, 12, 8, 8, Pal::Gold);
        c.hline(16, 24, 16, Pal::Gold);
        c.rect(22, 16, 3, 4, Pal::Gold);
    } else if (id == QStringLiteral("inventory")) {
        c.rect(9, 12, 14, 12, Pal::Wood2);
        c.box(9, 12, 14, 12, Pal::Wood0);
        c.hline(12, 19, 10, Pal::Gold);
        c.rect(14, 16, 4, 3, Pal::Gold);
    } else if (id == QStringLiteral("rest")) {
        c.ellipse(14, 13, 6, 6, Pal::Gold);
        c.ellipse(17, 12, 5, 5, rgb(48, 32, 16));
        c.hline(8, 24, 24, Pal::Lava2);
    } else if (id == QStringLiteral("save")) {
        c.rect(10, 6, 12, 20, Pal::Parchment);
        c.box(10, 6, 12, 20, Pal::Wood1);
        c.hline(12, 19, 10, Pal::Wood1);
        c.rect(14, 18, 4, 4, Pal::Blood);
    } else if (id == QStringLiteral("journal")) {
        c.rect(7, 8, 18, 16, Pal::ClothR);
        c.box(7, 8, 18, 16, Pal::Gold);
        c.rect(9, 10, 7, 12, Pal::Parchment);
        c.rect(16, 10, 7, 12, Pal::Parchment);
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
        QStringLiteral("torch"),
        QStringLiteral("roast_chicken"), QStringLiteral("ginseng_pill"), QStringLiteral("hairpin"),
        QStringLiteral("invitation"), QStringLiteral("broadsword"), QStringLiteral("dagger"),
        QStringLiteral("silver_sword"), QStringLiteral("fur_hat"), QStringLiteral("brass_helm"),
        QStringLiteral("buckler"), QStringLiteral("leather_armor"), QStringLiteral("silk_robe"),
        QStringLiteral("ancient_coin"),
        QStringLiteral("staff_moon"), QStringLiteral("staff_verdant"), QStringLiteral("staff_astral"),
        QStringLiteral("rapier_vance"), QStringLiteral("buckler_vance"),
        QStringLiteral("robe_moon"), QStringLiteral("armor_crimson"), QStringLiteral("robe_druid"),
        QStringLiteral("ring_moon"), QStringLiteral("ring_amber")
    };
    for (const QString& id : ids) {
        m_itemIcons[id] = makeItemIcon(id);
    }
}

QPixmap TileAtlas::makeItemIcon(const QString& id) {
    Canvas c(I, true);
    if (id == QStringLiteral("potion_red") || id == QStringLiteral("potion_blue") || id == QStringLiteral("elixir")) {
        const QRgb liquid = (id == QStringLiteral("potion_red")) ? Pal::Blood
                          : (id == QStringLiteral("potion_blue")) ? Pal::ClothB
                                                                  : rgb(48, 188, 180);
        c.rect(10, 2, 4, 4, Pal::Wood3);
        c.rect(6, 6, 12, 14, liquid);
        c.box(6, 6, 12, 14, Pal::Parchment);
        c.set(8, 8, rgb(255, 220, 220));
    } else if (id == QStringLiteral("ale")) {
        c.rect(6, 6, 10, 14, Pal::Wood2);
        c.rect(6, 4, 10, 4, Pal::Parchment);
        c.rect(16, 10, 3, 6, Pal::Wood3);
    } else if (id == QStringLiteral("sword")) {
        c.rect(6, 16, 4, 5, Pal::Wood1);
        c.hline(4, 12, 15, Pal::Gold);
        for (int i = 0; i < 10; ++i) c.set(10 + i, 14 - i, Pal::Iron);
    } else if (id == QStringLiteral("shield")) {
        c.rect(6, 4, 12, 12, Pal::Iron);
        c.rect(8, 16, 8, 3, Pal::IronD);
        c.box(6, 4, 12, 12, Pal::Gold);
    } else if (id == QStringLiteral("helm")) {
        c.rect(6, 7, 12, 10, Pal::Iron);
        c.hline(6, 17, 7, Pal::Stone4);
        c.rect(10, 11, 4, 3, Pal::Ink);
        c.rect(10, 4, 4, 3, Pal::Gold);
    } else if (id == QStringLiteral("armor")) {
        c.rect(8, 4, 8, 16, Pal::Wood2);
        c.rect(4, 6, 4, 6, Pal::Wood2);
        c.rect(16, 6, 4, 6, Pal::Wood2);
        c.box(8, 4, 8, 16, Pal::GoldD);
    } else if (id == QStringLiteral("ring")) {
        c.box(6, 8, 12, 10, Pal::Gold);
        c.rect(10, 5, 4, 4, Pal::Magic);
    } else if (id == QStringLiteral("key")) {
        c.box(4, 8, 8, 8, Pal::Gold);
        c.hline(12, 20, 12, Pal::Gold);
        c.rect(18, 12, 2, 4, Pal::Gold);
    } else if (id == QStringLiteral("torch")) {
        c.rect(10, 10, 4, 12, Pal::Wood2);
        drawFlamePixels(c, 12, 8, 0);
    } else if (id == QStringLiteral("roast_chicken")) {
        c.ellipse(12, 15, 9, 4, Pal::ClothW);
        c.ellipse(11, 12, 6, 4, rgb(196, 108, 42));
        c.set(9, 10, rgb(236, 176, 92));
        c.rect(16, 12, 4, 2, Pal::Parchment);
    } else if (id == QStringLiteral("ginseng_pill")) {
        c.rect(9, 3, 6, 3, Pal::Gold);
        c.ellipse(12, 13, 6, 7, rgb(156, 48, 40));
        c.box(7, 8, 10, 10, Pal::GoldD);
        c.set(10, 11, rgb(252, 212, 128));
    } else if (id == QStringLiteral("hairpin")) {
        for (int i = 0; i < 14; ++i) c.set(5 + i, 18 - i, rgb(156, 132, 82));
        c.ellipse(18, 6, 3, 3, rgb(92, 178, 148));
        c.set(18, 6, rgb(216, 248, 228));
    } else if (id == QStringLiteral("invitation")) {
        c.rect(4, 6, 16, 12, Pal::Blood);
        c.box(4, 6, 16, 12, Pal::Gold);
        c.hline(7, 16, 10, Pal::Parchment);
        c.hline(7, 14, 14, Pal::Parchment);
        c.rect(16, 13, 2, 2, Pal::Gold);
    } else if (id == QStringLiteral("broadsword")) {
        c.rect(5, 16, 4, 5, Pal::Wood1);
        c.hline(3, 12, 15, Pal::GoldD);
        for (int i = 0; i < 11; ++i) {
            c.set(9 + i, 14 - i, Pal::Iron);
            c.set(10 + i, 14 - i, Pal::Stone4);
        }
    } else if (id == QStringLiteral("dagger")) {
        c.rect(6, 15, 3, 4, Pal::Wood0);
        c.hline(5, 11, 14, Pal::Blood);
        for (int i = 0; i < 7; ++i) c.set(10 + i, 13 - i, rgb(236, 240, 248));
        c.set(11, 11, Pal::Blood);
    } else if (id == QStringLiteral("silver_sword")) {
        c.rect(5, 17, 4, 4, Pal::ClothB);
        c.hline(3, 12, 15, Pal::Magic);
        for (int i = 0; i < 11; ++i) {
            c.set(9 + i, 14 - i, rgb(228, 240, 252));
            c.set(10 + i, 14 - i, Pal::Magic);
        }
    } else if (id == QStringLiteral("fur_hat")) {
        c.ellipse(12, 12, 8, 5, rgb(124, 84, 52));
        c.rect(4, 13, 16, 4, rgb(168, 126, 86));
        c.hline(5, 18, 16, Pal::Wood0);
    } else if (id == QStringLiteral("brass_helm")) {
        c.rect(6, 7, 12, 10, Pal::Gold);
        c.hline(6, 17, 7, rgb(252, 228, 128));
        c.rect(10, 11, 4, 3, Pal::Ink);
        c.rect(10, 3, 4, 4, Pal::Blood);
    } else if (id == QStringLiteral("buckler")) {
        c.ellipse(12, 12, 8, 8, Pal::Wood2);
        c.ellipse(12, 12, 3, 3, Pal::Gold);
        c.box(6, 6, 12, 12, Pal::GoldD);
    } else if (id == QStringLiteral("leather_armor")) {
        c.rect(7, 5, 10, 15, rgb(138, 84, 44));
        c.rect(4, 6, 3, 6, rgb(118, 70, 36));
        c.rect(17, 6, 3, 6, rgb(118, 70, 36));
        c.hline(8, 15, 12, Pal::GoldD);
    } else if (id == QStringLiteral("silk_robe")) {
        c.rect(7, 4, 10, 16, Pal::ClothW);
        c.rect(4, 6, 3, 9, Pal::ClothW);
        c.rect(17, 6, 3, 9, Pal::ClothW);
        c.vline(12, 5, 19, rgb(92, 176, 188));
        c.hline(8, 15, 12, Pal::Gold);
    } else if (id == QStringLiteral("ancient_coin")) {
        c.ellipse(12, 12, 8, 8, Pal::GoldD);
        c.ellipse(12, 12, 6, 6, Pal::Gold);
        c.rect(10, 10, 4, 4, rgb(48, 36, 20));
    } else if (id == QStringLiteral("staff_moon")) {
        for (int i = 0; i < 14; ++i) c.set(6 + i / 2, 21 - i, Pal::ClothW);
        c.ellipse(14, 6, 5, 5, Pal::ClothW);
        c.ellipse(16, 5, 4, 4, Pal::Clear);
        c.ellipse(15, 7, 2, 2, Pal::Magic);
    } else if (id == QStringLiteral("staff_verdant")) {
        for (int i = 0; i < 14; ++i) c.set(6 + i / 2, 21 - i, Pal::Wood2);
        c.ellipse(14, 7, 5, 4, Pal::ClothG);
        c.ellipse(14, 6, 3, 2, Pal::Gold);
    } else if (id == QStringLiteral("staff_astral")) {
        for (int i = 0; i < 14; ++i) c.set(6 + i / 2, 21 - i, Pal::Gold);
        c.ellipse(14, 6, 5, 5, Pal::Magic);
        c.box(10, 2, 9, 9, Pal::Gold);
        c.set(14, 6, rgb(255, 240, 180));
    } else if (id == QStringLiteral("rapier_vance")) {
        c.rect(5, 17, 4, 4, Pal::ClothR);
        c.ellipse(9, 15, 3, 3, Pal::Gold);
        for (int i = 0; i < 12; ++i) c.set(10 + i, 14 - i, rgb(232, 238, 248));
    } else if (id == QStringLiteral("buckler_vance")) {
        c.ellipse(12, 12, 8, 8, Pal::ClothR);
        c.box(7, 7, 10, 10, Pal::Gold);
        c.ellipse(12, 12, 3, 3, Pal::Gold);
    } else if (id == QStringLiteral("robe_moon")) {
        c.rect(7, 4, 10, 16, rgb(44, 58, 118));
        c.rect(4, 6, 3, 9, rgb(44, 58, 118));
        c.rect(17, 6, 3, 9, rgb(44, 58, 118));
        c.vline(12, 5, 19, Pal::ClothW);
        c.hline(8, 15, 12, Pal::Magic);
    } else if (id == QStringLiteral("armor_crimson")) {
        c.rect(7, 4, 10, 16, Pal::ClothR);
        c.rect(4, 6, 3, 7, Pal::ClothR);
        c.rect(17, 6, 3, 7, Pal::ClothR);
        c.hline(7, 16, 12, Pal::Gold);
        c.vline(12, 5, 19, Pal::Gold);
    } else if (id == QStringLiteral("robe_druid")) {
        c.rect(7, 4, 10, 16, Pal::ClothG);
        c.rect(4, 6, 3, 9, Pal::ClothG);
        c.rect(17, 6, 3, 9, Pal::ClothG);
        c.vline(12, 5, 19, Pal::Gold);
        c.hline(8, 15, 12, Pal::GoldD);
    } else if (id == QStringLiteral("ring_moon")) {
        c.box(6, 8, 12, 10, Pal::ClothW);
        c.rect(10, 5, 4, 4, Pal::Magic);
    } else if (id == QStringLiteral("ring_amber")) {
        c.box(6, 8, 12, 10, Pal::Gold);
        c.rect(10, 5, 4, 4, rgb(244, 168, 48));
    }
    return finishItem(c);
}
