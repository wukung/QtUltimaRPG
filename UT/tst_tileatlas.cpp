#include <QtTest>
#include "TileAtlas.h"

class TestTileAtlas : public QObject {
    Q_OBJECT
private slots:
    void tilesAllValidAndAnimated();
    void spritesAndPortraitsValid();
    void commandAndItemIconsValid();
};

void TestTileAtlas::tilesAllValidAndAnimated() {
    TileAtlas atlas;
    for (int i = 0; i < static_cast<int>(TileType::Count); ++i) {
        for (int f = 0; f < 4; ++f) {
            QPixmap pm = atlas.tilePixmap(static_cast<TileType>(i), f);
            QVERIFY2(!pm.isNull(), "Tile pixmap should not be null");
            QCOMPARE(pm.size(), QSize(16, 16));
        }
    }
}

void TestTileAtlas::spritesAndPortraitsValid() {
    TileAtlas atlas;
    QVERIFY(!atlas.knownSprites().isEmpty());
    for (const QString& id : atlas.knownSprites()) {
        for (int f = 0; f < 2; ++f) {
            QPixmap pm = atlas.spritePixmap(id, f);
            QVERIFY2(!pm.isNull(), qPrintable(QStringLiteral("Sprite null: ") + id));
            QCOMPARE(pm.size(), QSize(16, 16));
        }
    }

    QVERIFY(!atlas.knownPortraits().isEmpty());
    for (const QString& id : atlas.knownPortraits()) {
        QPixmap pm = atlas.portraitPixmap(id);
        QVERIFY2(!pm.isNull(), qPrintable(QStringLiteral("Portrait null: ") + id));
        QCOMPARE(pm.size(), QSize(32, 32));
    }
}

void TestTileAtlas::commandAndItemIconsValid() {
    TileAtlas atlas;
    QCOMPARE(atlas.knownCommandIcons().size(), 10);
    for (const QString& id : atlas.knownCommandIcons()) {
        QPixmap pm = atlas.commandIcon(id);
        QVERIFY(!pm.isNull());
        QCOMPARE(pm.size(), QSize(24, 24));
    }
    const QStringList itemIcons = {
        QStringLiteral("potion_red"), QStringLiteral("potion_blue"),
        QStringLiteral("elixir"), QStringLiteral("ale"),
        QStringLiteral("sword"), QStringLiteral("shield"),
        QStringLiteral("helm"), QStringLiteral("armor"),
        QStringLiteral("ring"), QStringLiteral("key"),
        QStringLiteral("torch")
    };
    for (const QString& id : itemIcons) {
        QPixmap pm = atlas.itemIcon(id);
        QVERIFY(!pm.isNull());
        QCOMPARE(pm.size(), QSize(16, 16));
    }
}

QTEST_MAIN(TestTileAtlas)
#include "tst_tileatlas.moc"
