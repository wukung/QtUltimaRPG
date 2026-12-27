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

    QSize sizeHint() const override { return QSize(740, 642); }
    QSize visibleTileSpan() const;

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
        int viewCols = MIN_VIEW_COLS;
        int viewRows = MIN_VIEW_ROWS;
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
    // 滑鼠指到的地塊。門、封印柱等高物畫到北邊格子上的部分，算在它接地的那一格。
    QPoint pickTile(const QPoint& pos) const;
    QRect tileRect(int tx, int ty, const GridMetrics& m) const;
    void drawCarvedStoneFrame(QPainter& p, const QRect& mapRect) const;

    GameEngine* m_engine = nullptr;
    TileAtlas* m_atlas = nullptr;
    QTimer* m_animTimer = nullptr;
    int m_animTick = 0;
    int m_walkUntilTick = 0;
    QPoint m_lastPlayerTile = QPoint(-1, -1);
    QPoint m_hoverTile = QPoint(-1, -1);

    static constexpr int MIN_VIEW_COLS = 15;
    static constexpr int MIN_VIEW_ROWS = 13;
    static constexpr int FRAME_PAD = 9;
};

#endif // MAPVIEWPORTWIDGET_H
