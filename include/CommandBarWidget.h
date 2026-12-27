#ifndef COMMANDBARWIDGET_H
#define COMMANDBARWIDGET_H

#include "GameEngine.h"
#include "TileAtlas.h"
#include <QLabel>
#include <QPushButton>
#include <QWidget>

class CommandBarWidget : public QWidget {
    Q_OBJECT
public:
    explicit CommandBarWidget(GameEngine* engine, TileAtlas* atlas, QWidget* parent = nullptr);

    void refresh();
    void retranslateUi();

signals:
    void openInventoryRequested();
    void openSpellsRequested();
    void openJournalRequested();
    void saveRequested();

private:
    QPushButton* makeBtn(const QString& iconId, const QString& label, const QString& tip);

    GameEngine* m_engine = nullptr;
    TileAtlas* m_atlas = nullptr;
    QMap<CommandMode, QPushButton*> m_modeButtons;
    QMap<QString, QPushButton*> m_buttons;
    QPushButton* m_combatToggle = nullptr;
    QLabel* m_modeStatusLabel = nullptr;
};

#endif // COMMANDBARWIDGET_H
