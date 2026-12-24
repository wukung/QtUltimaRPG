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

    QSize sizeHint() const override { return QSize(720, 610); }

signals:
    void tileHovered(const QString& description);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    QPoint screenToTile(const QPoint& pos) const;
    QRect tileRect(int tx, int ty) const;

    GameEngine* m_engine = nullptr;
    TileAtlas* m_atlas = nullptr;
    QTimer* m_animTimer = nullptr;
    int m_animTick = 0;
    QPoint m_hoverTile = QPoint(-1, -1);

    static constexpr int VIEW_COLS = 13;
    static constexpr int VIEW_ROWS = 11;
};

#endif // MAPVIEWPORTWIDGET_H
