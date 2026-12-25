#ifndef MAPVIEWPORTWIDGET_H
#define MAPVIEWPORTWIDGET_H

#include "GameEngine.h"
#include "TileAtlas.h"
#include <QPoint>
#include <QTimer>
#include <QWidget>

class MapViewportWidget : public QWidget {
    Q_OBJECT
public:
    explicit MapViewportWidget(GameEngine* engine, TileAtlas* atlas, QWidget* parent = nullptr);

    QSize sizeHint() const override { return QSize(740, 560); }

signals:
    void tileHovered(const QString& description);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    struct GridMetrics {
        int tileSize = 48;
        int gridW = 0;
        int gridH = 0;
        int originX = 0;
        int originY = 0;
        int startX = 0;
        int startY = 0;
        QRect mapRect;
    };

    GridMetrics computeGridMetrics() const;
    QPoint screenToTile(const QPoint& pos) const;
    QRect tileRect(int tx, int ty, const GridMetrics& m) const;
    void drawTerrainBlending(QPainter& p, const MapZone& zone, int tx, int ty, const QRect& r) const;
    void drawCarvedStoneFrame(QPainter& p, const QRect& mapRect) const;

    GameEngine* m_engine = nullptr;
    TileAtlas* m_atlas = nullptr;
    QTimer* m_animTimer = nullptr;
    int m_animTick = 0;
    QPoint m_hoverTile = QPoint(-1, -1);

    static constexpr int VIEW_COLS = 15;
    static constexpr int VIEW_ROWS = 13;
    static constexpr int FRAME_PAD = 9;
};

#endif // MAPVIEWPORTWIDGET_H
