#ifndef TILEATLAS_H
#define TILEATLAS_H

#include "GameTypes.h"
#include <QMap>
#include <QPixmap>
#include <QString>
#include <QVector>

class TileAtlas {
public:
    TileAtlas();

    QPixmap tilePixmap(TileType type, int animFrame = 0) const;
    QPixmap spritePixmap(const QString& spriteId, int animFrame = 0) const;
    QPixmap portraitPixmap(const QString& portraitId) const;
    QPixmap commandIcon(const QString& iconName) const;
    QPixmap itemIcon(const QString& iconId) const;

    QStringList knownSprites() const { return m_sprites.keys(); }
    QStringList knownPortraits() const { return m_portraits.keys(); }
    QStringList knownCommandIcons() const { return m_commandIcons.keys(); }

private:
    void buildTiles();
    void buildSprites();
    void buildPortraits();
    void buildCommandIcons();
    void buildItemIcons();

    QPixmap makeTile(TileType type, int frame);
    QPixmap makeCharacterSprite(const QString& id, int frame);
    QPixmap makePortrait(const QString& id);
    QPixmap makeCommandIcon(const QString& id);
    QPixmap makeItemIcon(const QString& id);

    QVector<QVector<QPixmap>> m_tiles; // [TileType][0..3]
    QMap<QString, QVector<QPixmap>> m_sprites; // id -> [0..1]
    QMap<QString, QPixmap> m_portraits; // id -> 32x32
    QMap<QString, QPixmap> m_commandIcons; // id -> 24x24
    QMap<QString, QPixmap> m_itemIcons; // id -> 16x16
};

#endif // TILEATLAS_H
