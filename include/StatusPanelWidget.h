#ifndef STATUSPANELWIDGET_H
#define STATUSPANELWIDGET_H

#include "GameEngine.h"
#include "TileAtlas.h"
#include <QComboBox>
#include <QHash>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineF>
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
    QSize sizeHint() const override { return QSize(210, 274); }

    // How the active member holds the weapon, in widget coordinates. The handle is a null line if unarmed.
    struct Grip {
        QLineF handle;  // from the bottom end to the top end
        QPointF rightHand, leftHand;
    };
    Grip weaponGrip() const;

    // Where the active member's headgear is painted, in widget coordinates. The picture is null if bareheaded.
    struct Headgear {
        QRectF picture;
        QPointF forehead;
    };
    Headgear headgear() const;

protected:
    void paintEvent(QPaintEvent* event) override;
private:
    struct Figure;
    Figure resolveFigure(const Character& member) const;

    GameEngine* m_engine = nullptr;
    TileAtlas* m_atlas = nullptr;
    QPixmap m_partyArt;
    QPixmap m_equipmentArt;
    QPixmap m_equipmentExtArt;
    QHash<QString, QPixmap> m_battleArt;
    QHash<QString, QPixmap> m_battleExtArt;
};

class StatusPanelWidget : public QWidget {
    Q_OBJECT
public:
    explicit StatusPanelWidget(GameEngine* engine, TileAtlas* atlas, QWidget* parent = nullptr);

    enum Tab { Equipment, Spells, Quests };
    void showTab(Tab tab);
    void refresh();
    void retranslateUi();

private:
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
    QHBoxLayout* m_partyLayout = nullptr;
    QVector<QPushButton*> m_partyButtons;
    QLabel* m_equipCharLabel = nullptr;
    QLabel* m_equipStatsLabel = nullptr;
    PaperdollWidget* m_paperdoll = nullptr;
    QMap<EquipSlot, QComboBox*> m_slotChoices;
    QMap<EquipSlot, QLabel*> m_slotLabels;
    QLabel* m_bagLabel = nullptr;
    QComboBox* m_bagChoices = nullptr;
    QPushButton* m_useItem = nullptr;
    QLabel* m_spellHintLabel = nullptr;
    QListWidget* m_spellList = nullptr;
    QVector<SpellId> m_shownSpells;
    QLabel* m_spellDescLabel = nullptr;
    QPushButton* m_castBtn = nullptr;
    QListWidget* m_questList = nullptr;
    QLabel* m_minimapLabel = nullptr;
    MinimapWidget* m_minimap = nullptr;
};

#endif // STATUSPANELWIDGET_H
