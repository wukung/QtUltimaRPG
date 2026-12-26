#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "CommandBarWidget.h"
#include "GameEngine.h"
#include "MapViewportWidget.h"
#include "ScrollLogWidget.h"
#include "StatusPanelWidget.h"
#include "TileAtlas.h"
#include <QLabel>
#include <QMainWindow>

class CelestialSundialWidget : public QWidget {
    Q_OBJECT
public:
    explicit CelestialSundialWidget(GameEngine* engine, QWidget* parent = nullptr);
    QSize sizeHint() const override { return QSize(54, 54); }
protected:
    void paintEvent(QPaintEvent* event) override;
private:
    GameEngine* m_engine = nullptr;
};

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

    GameEngine* engine() { return m_engine; }
    void showWelcomeIfInteractive(bool showModal);

protected:
    void keyPressEvent(QKeyEvent* event) override;

private slots:
    void refreshHeader();
    void onNewGame();
    void onSaveGame();
    bool onLoadGame();
    void onShowHelp();
    void onVictory();
    void onPartyDefeated();

private:
    void showCinematic(const QString& title, const QString& imagePath, const QString& caption,
                       const QString& continueText);

    GameEngine* m_engine = nullptr;
    TileAtlas* m_atlas = nullptr;

    CelestialSundialWidget* m_sundial = nullptr;
    QLabel* m_zoneLabel = nullptr;
    QLabel* m_statsLabel = nullptr;
    QLabel* m_hoverLabel = nullptr;

    MapViewportWidget* m_viewport = nullptr;
    StatusPanelWidget* m_statusPanel = nullptr;
    CommandBarWidget* m_commandBar = nullptr;
    ScrollLogWidget* m_scrollLog = nullptr;
};

#endif // MAINWINDOW_H
