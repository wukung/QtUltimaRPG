#ifndef SCROLLLOGWIDGET_H
#define SCROLLLOGWIDGET_H

#include "GameEngine.h"
#include "TileAtlas.h"
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTextBrowser>
#include <QWidget>

class ScrollLogWidget : public QWidget {
    Q_OBJECT
public:
    explicit ScrollLogWidget(GameEngine* engine, TileAtlas* atlas, QWidget* parent = nullptr);

    void appendLog(const QString& html);
    void clearLog();
    void focusKeywordInput();
    bool isInputFocused() const;
    void retranslateUi();

signals:
    void escapeFromInput();

private slots:
    void onDialogueStarted(const NPC& npc, const QString& text);
    void onDialogueUpdated(const NPC& npc, const QString& text);
    void onDialogueEnded();
    void onSubmitKeyword();

private:
    void rebuildNpcControls(const NPC& npc);
    bool eventFilter(QObject* watched, QEvent* event) override;

    GameEngine* m_engine = nullptr;
    TileAtlas* m_atlas = nullptr;

    QTextBrowser* m_logBrowser = nullptr;
    QWidget* m_dialogueBox = nullptr;
    QLabel* m_npcPortrait = nullptr;
    QLabel* m_npcName = nullptr;
    QWidget* m_chipContainer = nullptr;
    QHBoxLayout* m_chipLayout = nullptr;
    QWidget* m_shopContainer = nullptr;
    QGridLayout* m_shopLayout = nullptr;
    QLineEdit* m_keywordEdit = nullptr;
    QPushButton* m_closeBtn = nullptr;
    QPushButton* m_askBtn = nullptr;
};

#endif // SCROLLLOGWIDGET_H
