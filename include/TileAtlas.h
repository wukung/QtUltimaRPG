#ifndef TILEATLAS_H
#define TILEATLAS_H

#include "GameTypes.h"
#include <QMap>
#include <QPixmap>
#include <QString>
#include <QVector>

class TileAtlas {
public:
    static constexpr int TILE_SIZE = 48;
    static constexpr int SPRITE_SIZE = 48;
    static constexpr int PORTRAIT_SIZE = 64;
    static constexpr int COMMAND_ICON_SIZE = 32;
    static constexpr int ITEM_ICON_SIZE = 24;

    TileAtlas();

    QPixmap tilePixmap(TileType type, int animFrame = 0) const;
    QPixmap objectPixmap(const QString& objectId, int animFrame = 0) const;
    QPixmap spritePixmap(const QString& spriteId, int animFrame = 0) const;
    QPixmap portraitPixmap(const QString& portraitId) const;
    QPixmap commandIcon(const QString& iconName) const;
    QPixmap itemIcon(const QString& iconId) const;

    QStringList knownObjects() const { return m_objects.keys(); }
    QStringList knownSprites() const { return m_sprites.keys(); }
    QStringList knownPortraits() const { return m_portraits.keys(); }
    QStringList knownCommandIcons() const { return m_commandIcons.keys(); }

private:
    void buildTiles();
    void buildObjects();
    void buildSprites();
    void buildPortraits();
    void buildCommandIcons();
    void buildItemIcons();

    QPixmap makeTile(TileType type, int frame);
    QPixmap makeObject(const QString& id, int frame);
    QPixmap makeCharacterSprite(const QString& id, int frame);
    QPixmap makePortrait(const QString& id);
    QPixmap makeCommandIcon(const QString& id);
    QPixmap makeItemIcon(const QString& id);

    QVector<QVector<QPixmap>> m_tiles;         // [TileType][0..3] (48x48)
    QMap<QString, QVector<QPixmap>> m_objects; // id -> [0..3] or [0] (48x48, transparent)
    QMap<QString, QVector<QPixmap>> m_sprites; // id -> [0..1] (48x48)
    QMap<QString, QPixmap> m_portraits;        // id -> 64x64
    QMap<QString, QPixmap> m_commandIcons;     // id -> 32x32
    QMap<QString, QPixmap> m_itemIcons;        // id -> 24x24
};

#endif // TILEATLAS_H
