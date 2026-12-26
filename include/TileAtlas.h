#ifndef TILEATLAS_H
#define TILEATLAS_H

#include "GameTypes.h"
#include <QHash>
#include <QImage>
#include <QMap>
#include <QPixmap>
#include <QPoint>
#include <QRect>
#include <QString>
#include <QVector>

class QPainter;

class TileAtlas {
public:
    static constexpr int TILE_SIZE = 48;
    static constexpr int PORTRAIT_SIZE = 64;
    static constexpr int COMMAND_ICON_SIZE = 32;
    static constexpr int ITEM_ICON_SIZE = 24;

    TileAtlas();

    // 圖塊檔中的一張圖。origin 是相對於地塊左上角的繪製位置，高物會是負值。
    struct Tile {
        QRect src;
        QPoint origin;
        int pixelsPerUnit = 1;

        QSizeF logicalSize() const { return QSizeF(src.size()) / pixelsPerUnit; }
    };

    // 依編號（見 TileIds.h）取圖；編號不存在時回傳 nullptr。
    const Tile* tile(int id, int frame = 0) const;
    // at 是地塊左上角的螢幕位置。
    void draw(QPainter& p, int id, int frame, const QPointF& at, double scale = 1.0, bool dim = false) const;
    QImage tileImage(int id, int frame = 0) const;
    // 圖塊在 at（相對於地塊左上角，以 48px 計）是否有不透明的像素。
    bool covers(int id, const QPointF& at) const;

    QPixmap portraitPixmap(const QString& portraitId) const;
    QPixmap commandIcon(const QString& iconName) const;
    QPixmap itemIcon(const QString& iconId) const;

    QStringList knownPortraits() const { return m_portraits.keys(); }
    QStringList knownCommandIcons() const { return m_commandIcons.keys(); }

private:
    void loadTileset();
    void buildPortraits();
    void buildCommandIcons();
    void buildItemIcons();

    QPixmap makePortrait(const QString& id);
    QPixmap makeCommandIcon(const QString& id);
    QPixmap makeItemIcon(const QString& id);

    QPixmap m_sheet;                           // assets/tileset.png
    QPixmap m_dimSheet;                        // 同一張圖的壓暗版本
    QHash<int, QVector<Tile>> m_tiles;         // 編號 -> 各動畫格
    QMap<QString, QPixmap> m_portraits;        // id -> 64x64
    QMap<QString, QPixmap> m_commandIcons;     // id -> 32x32
    QMap<QString, QPixmap> m_itemIcons;        // id -> 24x24
};

#endif // TILEATLAS_H
