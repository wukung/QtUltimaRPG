#include "ScrollLogWidget.h"
#include <QKeyEvent>
#include <QScrollBar>
#include <QVBoxLayout>

ScrollLogWidget::ScrollLogWidget(GameEngine* engine, TileAtlas* atlas, QWidget* parent)
    : QWidget(parent), m_engine(engine), m_atlas(atlas) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);
    root->setSpacing(5);

    m_logBrowser = new QTextBrowser(this);
    m_logBrowser->setFocusPolicy(Qt::NoFocus);
    m_logBrowser->setStyleSheet(QStringLiteral(
        "QTextBrowser { background:#f3e2b4; color:#3a1808; border:2px solid #c49434; "
        "font-family:'PingFang TC','Songti TC',Georgia,serif; font-size:12.5px; padding:6px; }"
    ));
    root->addWidget(m_logBrowser, 1);

    // Collapsible Ultima VI Dialogue Box
    m_dialogueBox = new QWidget(this);
    m_dialogueBox->setObjectName(QStringLiteral("dialogueBox"));
    m_dialogueBox->setStyleSheet(QStringLiteral(
        "QWidget#dialogueBox { background:#e7d3aa; border:1px solid #8a6432; border-radius:3px; }"
    ));
    auto* dlgLayout = new QVBoxLayout(m_dialogueBox);
    dlgLayout->setContentsMargins(6, 5, 6, 5);
    dlgLayout->setSpacing(4);

    auto* topRow = new QHBoxLayout();
    topRow->setSpacing(6);
    m_npcPortrait = new QLabel();
    m_npcPortrait->setFixedSize(48, 48);
    m_npcPortrait->setStyleSheet(QStringLiteral("border:1px solid #7c5829;"));
    topRow->addWidget(m_npcPortrait);

    m_npcName = new QLabel();
    m_npcName->setStyleSheet(QStringLiteral("font-weight:bold; color:#3b1f0d; font-size:12.5px; border:none;"));
    topRow->addWidget(m_npcName, 1);

    m_closeBtn = new QPushButton();
    m_closeBtn->setObjectName(QStringLiteral("endDialogueBtn"));
    m_closeBtn->setFocusPolicy(Qt::NoFocus);
    m_closeBtn->setStyleSheet(QStringLiteral("QPushButton { background:#5b3d22; color:#f7e2b6; font-size:10.5px; padding:2px 6px; border:1px solid #8f6832; }"));
    connect(m_closeBtn, &QPushButton::clicked, this, [this]() { m_engine->endDialogue(); });
    topRow->addWidget(m_closeBtn);
    dlgLayout->addLayout(topRow);

    m_chipContainer = new QWidget();
    m_chipContainer->setStyleSheet(QStringLiteral("border:none;"));
    m_chipLayout = new QHBoxLayout(m_chipContainer);
    m_chipLayout->setContentsMargins(0, 0, 0, 0);
    m_chipLayout->setSpacing(4);
    dlgLayout->addWidget(m_chipContainer);

    m_shopContainer = new QWidget();
    m_shopContainer->setStyleSheet(QStringLiteral("border:none;"));
    m_shopLayout = new QGridLayout(m_shopContainer);
    m_shopLayout->setContentsMargins(0, 0, 0, 0);
    m_shopLayout->setSpacing(4);
    m_shopContainer->hide();
    dlgLayout->addWidget(m_shopContainer);

    auto* inputRow = new QHBoxLayout();
    inputRow->setSpacing(4);
    m_keywordEdit = new QLineEdit();
    m_keywordEdit->setStyleSheet(QStringLiteral("QLineEdit { background:#fffaf0; color:#2b1b0e; border:1px solid #85602d; padding:3px 6px; font-size:12px; }"));
    m_keywordEdit->installEventFilter(this);
    connect(m_keywordEdit, &QLineEdit::returnPressed, this, &ScrollLogWidget::onSubmitKeyword);
    inputRow->addWidget(m_keywordEdit, 1);

    m_askBtn = new QPushButton();
    m_askBtn->setObjectName(QStringLiteral("askKeywordBtn"));
    m_askBtn->setFocusPolicy(Qt::NoFocus);
    m_askBtn->setStyleSheet(QStringLiteral("QPushButton { background:#4b331d; color:#f7e2b6; border:1px solid #b5893e; padding:3px 10px; font-size:11.5px; }"));
    connect(m_askBtn, &QPushButton::clicked, this, &ScrollLogWidget::onSubmitKeyword);
    inputRow->addWidget(m_askBtn);
    dlgLayout->addLayout(inputRow);

    m_dialogueBox->hide();
    root->addWidget(m_dialogueBox);

    connect(m_engine, &GameEngine::logMessage, this, &ScrollLogWidget::appendLog);
    connect(m_engine, &GameEngine::dialogueStarted, this, &ScrollLogWidget::onDialogueStarted);
    connect(m_engine, &GameEngine::dialogueUpdated, this, &ScrollLogWidget::onDialogueUpdated);
    connect(m_engine, &GameEngine::dialogueEnded, this, &ScrollLogWidget::onDialogueEnded);
    connect(m_engine, &GameEngine::localeChanged, this, &ScrollLogWidget::retranslateUi);
    retranslateUi();
}

void ScrollLogWidget::retranslateUi() {
    if (m_closeBtn) m_closeBtn->setText(m_engine->uiText(QStringLiteral("btn_end_dialogue")));
    if (m_keywordEdit) m_keywordEdit->setPlaceholderText(m_engine->uiText(QStringLiteral("keyword_placeholder")));
    if (m_askBtn) m_askBtn->setText(m_engine->uiText(QStringLiteral("btn_ask")));
}

void ScrollLogWidget::appendLog(const QString& html) {
    m_logBrowser->append(html);
    if (auto* sb = m_logBrowser->verticalScrollBar()) {
        sb->setValue(sb->maximum());
    }
}

void ScrollLogWidget::clearLog() {
    m_logBrowser->clear();
}

void ScrollLogWidget::focusKeywordInput() {
    if (m_dialogueBox->isVisible()) {
        m_keywordEdit->setFocus();
    }
}

bool ScrollLogWidget::isInputFocused() const {
    return m_keywordEdit && m_keywordEdit->hasFocus();
}

bool ScrollLogWidget::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_keywordEdit && event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Escape) {
            m_keywordEdit->clearFocus();
            emit escapeFromInput();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void ScrollLogWidget::rebuildNpcControls(const NPC& npc) {
    m_npcPortrait->setPixmap(m_atlas->portraitPixmap(npc.portraitId).scaled(46, 46, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    m_npcName->setText(QStringLiteral("%1 — %2").arg(npc.name, npc.role));

    while (QLayoutItem* item = m_chipLayout->takeAt(0)) {
        if (QWidget* w = item->widget()) w->deleteLater();
        delete item;
    }
    for (const QString& kw : npc.suggestedKeywords) {
        auto* btn = new QPushButton(kw);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setStyleSheet(QStringLiteral(
            "QPushButton { background:#d4ba88; color:#2b1b0e; border:1px solid #7d5b2b; border-radius:2px; font-size:11px; padding:2px 6px; }"
            "QPushButton:hover { background:#e6ce9e; }"
        ));
        connect(btn, &QPushButton::clicked, this, [this, kw]() { m_engine->submitDialogueKeyword(kw); });
        m_chipLayout->addWidget(btn);
    }
    m_chipLayout->addStretch(1);

    while (QLayoutItem* item = m_shopLayout->takeAt(0)) {
        if (QWidget* w = item->widget()) w->deleteLater();
        delete item;
    }
    if (!npc.shopItemIds.isEmpty()) {
        auto* lbl = new QLabel(m_engine->uiText(QStringLiteral("shop_label")));
        lbl->setStyleSheet(QStringLiteral("color:#54361b; font-size:10.5px; font-weight:bold;"));
        m_shopLayout->addWidget(lbl, 0, 0);
        const int columns = 3;
        int shown = 0;
        for (const QString& id : npc.shopItemIds) {
            if (!m_engine->itemDb().contains(id)) continue;
            const Item& it = m_engine->itemDb().value(id);
            auto* b = new QPushButton(QStringLiteral("%1 %2G").arg(it.name).arg(it.price));
            b->setFocusPolicy(Qt::NoFocus);
            b->setToolTip(m_engine->uiText(QStringLiteral("shop_buy_tooltip")).arg(it.name).arg(it.price).arg(it.description));
            b->setStyleSheet(QStringLiteral("QPushButton { background:#35593c; color:#eaf7ec; border:1px solid #73a87b; font-size:10px; padding:2px 5px; border-radius:2px; }"));
            connect(b, &QPushButton::clicked, this, [this, id]() { m_engine->buyShopItem(id); });
            m_shopLayout->addWidget(b, shown / columns, 1 + shown % columns);
            ++shown;
        }
        m_shopLayout->setColumnStretch(columns + 1, 1);
        m_shopContainer->show();
    } else {
        m_shopContainer->hide();
    }
}

void ScrollLogWidget::onDialogueStarted(const NPC& npc, const QString&) {
    rebuildNpcControls(npc);
    m_dialogueBox->show();
}

void ScrollLogWidget::onDialogueUpdated(const NPC& npc, const QString&) {
    rebuildNpcControls(npc);
}

void ScrollLogWidget::onDialogueEnded() {
    m_dialogueBox->hide();
    m_keywordEdit->clearFocus();
    emit escapeFromInput();
}

void ScrollLogWidget::onSubmitKeyword() {
    QString text = m_keywordEdit->text().trimmed();
    m_keywordEdit->clear();
    if (!text.isEmpty()) {
        m_engine->submitDialogueKeyword(text);
    }
}
