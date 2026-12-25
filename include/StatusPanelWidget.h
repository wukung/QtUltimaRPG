#ifndef STATUSPANELWIDGET_H
#define STATUSPANELWIDGET_H

#include "GameEngine.h"
#include "TileAtlas.h"
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QWidget>

class MinimapWidget : public QWidget {
    Q_OBJECT
public:
    explicit MinimapWidget(GameEngine* engine, QWidget* parent = nullptr);
    QSize sizeHint() const override { return QSize(240, 124); }
protected:
    void paintEvent(QPaintEvent* event) override;
private:
    GameEngine* m_engine = nullptr;
};

class PaperdollWidget : public QWidget {
    Q_OBJECT
public:
    explicit PaperdollWidget(GameEngine* engine, TileAtlas* atlas, QWidget* parent = nullptr);
    QSize sizeHint() const override { return QSize(112, 134); }
protected:
    void paintEvent(QPaintEvent* event) override;
private:
    GameEngine* m_engine = nullptr;
    TileAtlas* m_atlas = nullptr;
};

class StatusPanelWidget : public QWidget {
    Q_OBJECT
public:
    explicit StatusPanelWidget(GameEngine* engine, TileAtlas* atlas, QWidget* parent = nullptr);

    void showTab(int index);
    void refresh();

private:
    QWidget* buildPartyTab();
    QWidget* buildEquipmentTab();
    QWidget* buildSpellsTab();
    QWidget* buildQuestTab();
    void refreshPartyTab();
    void refreshEquipmentTab();
    void refreshSpellsTab();
    void refreshQuestTab();
    void prepareSpell(QListWidgetItem* item);
    void castSpell(QListWidgetItem* item);

    GameEngine* m_engine = nullptr;
    TileAtlas* m_atlas = nullptr;

    QTabWidget* m_tabs = nullptr;
    QVBoxLayout* m_partyLayout = nullptr;
    QLabel* m_equipCharLabel = nullptr;
    QLabel* m_equipStatsLabel = nullptr;
    PaperdollWidget* m_paperdoll = nullptr;
    QMap<EquipSlot, QPushButton*> m_slotButtons;
    QListWidget* m_bagList = nullptr;
    QListWidget* m_spellList = nullptr;
    QVector<SpellId> m_shownSpells;
    QLabel* m_spellDescLabel = nullptr;
    QListWidget* m_questList = nullptr;
    MinimapWidget* m_minimap = nullptr;
};

#endif // STATUSPANELWIDGET_H
