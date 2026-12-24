#include "CommandBarWidget.h"
#include <QGridLayout>
#include <QVBoxLayout>

CommandBarWidget::CommandBarWidget(GameEngine* engine, TileAtlas* atlas, QWidget* parent)
    : QWidget(parent), m_engine(engine), m_atlas(atlas) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(6, 5, 6, 5);
    root->setSpacing(4);

    auto* grid = new QGridLayout();
    grid->setSpacing(4);

    auto* btnAttack = makeBtn(QStringLiteral("attack"), QStringLiteral("攻擊 1"), QStringLiteral("攻擊目標 [1 / K]"));
    auto* btnCast = makeBtn(QStringLiteral("cast"), QStringLiteral("施法 2"), QStringLiteral("施展法術 [2 / C]"));
    auto* btnTalk = makeBtn(QStringLiteral("talk"), QStringLiteral("交談 3"), QStringLiteral("與 NPC 關鍵字交談 [3 / T]"));
    auto* btnLook = makeBtn(QStringLiteral("look"), QStringLiteral("觀察 4"), QStringLiteral("檢視地塊或物件 [4 / L / 右鍵]"));
    auto* btnGet = makeBtn(QStringLiteral("get"), QStringLiteral("拾取 5"), QStringLiteral("拾取物品或開箱 [5 / G]"));
    auto* btnUse = makeBtn(QStringLiteral("use"), QStringLiteral("互動 6"), QStringLiteral("開門/拉桿/雕像/封印柱 [6 / U / E]"));
    auto* btnInv = makeBtn(QStringLiteral("inventory"), QStringLiteral("裝備 7"), QStringLiteral("開啟紙娃娃裝備與背包 [7 / I]"));
    auto* btnRest = makeBtn(QStringLiteral("rest"), QStringLiteral("紮營 8"), QStringLiteral("紮營休息回復 [8 / R]"));
    auto* btnSave = makeBtn(QStringLiteral("save"), QStringLiteral("存檔 9"), QStringLiteral("儲存遊戲 [9 / F5]"));
    auto* btnJournal = makeBtn(QStringLiteral("journal"), QStringLiteral("日誌 0"), QStringLiteral("任務清單與小地圖 [0 / J]"));

    m_modeButtons[CommandMode::AttackTarget] = btnAttack;
    m_modeButtons[CommandMode::CastTarget] = btnCast;
    m_modeButtons[CommandMode::TalkTarget] = btnTalk;
    m_modeButtons[CommandMode::LookTarget] = btnLook;
    m_modeButtons[CommandMode::GetTarget] = btnGet;
    m_modeButtons[CommandMode::UseTarget] = btnUse;

    grid->addWidget(btnAttack, 0, 0);
    grid->addWidget(btnCast, 0, 1);
    grid->addWidget(btnTalk, 0, 2);
    grid->addWidget(btnLook, 0, 3);
    grid->addWidget(btnGet, 0, 4);
    grid->addWidget(btnUse, 1, 0);
    grid->addWidget(btnInv, 1, 1);
    grid->addWidget(btnRest, 1, 2);
    grid->addWidget(btnSave, 1, 3);
    grid->addWidget(btnJournal, 1, 4);
    root->addLayout(grid);

    auto* bottomRow = new QHBoxLayout();
    bottomRow->setSpacing(6);
    m_combatToggle = new QPushButton(QStringLiteral("[F] 戰鬥模式：關"));
    m_combatToggle->setFocusPolicy(Qt::NoFocus);
    m_combatToggle->setFixedHeight(24);
    bottomRow->addWidget(m_combatToggle);

    m_modeStatusLabel = new QLabel(QStringLiteral("模式：自由探索"));
    m_modeStatusLabel->setStyleSheet(QStringLiteral("color:#f2d896; font-size:11px; font-weight:bold;"));
    m_modeStatusLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    bottomRow->addWidget(m_modeStatusLabel, 1);
    root->addLayout(bottomRow);

    connect(btnAttack, &QPushButton::clicked, this, [this]() { m_engine->setCommandMode(CommandMode::AttackTarget); });
    connect(btnCast, &QPushButton::clicked, this, [this]() {
        m_engine->setCommandMode(CommandMode::CastTarget);
        emit openSpellsRequested();
    });
    connect(btnTalk, &QPushButton::clicked, this, [this]() { m_engine->setCommandMode(CommandMode::TalkTarget); });
    connect(btnLook, &QPushButton::clicked, this, [this]() { m_engine->setCommandMode(CommandMode::LookTarget); });
    connect(btnGet, &QPushButton::clicked, this, [this]() { m_engine->setCommandMode(CommandMode::GetTarget); });
    connect(btnUse, &QPushButton::clicked, this, [this]() { m_engine->setCommandMode(CommandMode::UseTarget); });
    connect(btnInv, &QPushButton::clicked, this, &CommandBarWidget::openInventoryRequested);
    connect(btnRest, &QPushButton::clicked, this, [this]() { m_engine->restParty(); });
    connect(btnSave, &QPushButton::clicked, this, &CommandBarWidget::saveRequested);
    connect(btnJournal, &QPushButton::clicked, this, &CommandBarWidget::openJournalRequested);
    connect(m_combatToggle, &QPushButton::clicked, this, [this]() { m_engine->toggleCombatMode(); });

    connect(m_engine, &GameEngine::stateChanged, this, &CommandBarWidget::refresh);
    refresh();
}

QPushButton* CommandBarWidget::makeBtn(const QString& iconId, const QString& label, const QString& tip) {
    auto* btn = new QPushButton(QIcon(m_atlas->commandIcon(iconId)), label);
    btn->setIconSize(QSize(18, 18));
    btn->setToolTip(tip);
    btn->setFocusPolicy(Qt::NoFocus);
    btn->setFixedHeight(32);
    btn->setStyleSheet(QStringLiteral(
        "QPushButton { background:#3d2d1e; border:1px solid #967038; color:#f3dcb0; font-size:10.5px; border-radius:3px; padding:1px 3px; }"
        "QPushButton:hover { background:#543e29; }"));
    return btn;
}

void CommandBarWidget::refresh() {
    CommandMode mode = m_engine->commandMode();
    for (auto it = m_modeButtons.constBegin(); it != m_modeButtons.constEnd(); ++it) {
        bool active = (it.key() == mode);
        it.value()->setStyleSheet(active
            ? QStringLiteral("QPushButton { background:#8a5d22; border:2px solid #ffd970; color:#fff6d6; font-size:10.5px; font-weight:bold; border-radius:3px; padding:1px 3px; }")
            : QStringLiteral("QPushButton { background:#3d2d1e; border:1px solid #967038; color:#f3dcb0; font-size:10.5px; border-radius:3px; padding:1px 3px; }"
                             "QPushButton:hover { background:#543e29; }"));
    }

    QString modeText = QStringLiteral("模式：自由探索");
    switch (mode) {
    case CommandMode::AttackTarget: modeText = QStringLiteral("請點選攻擊目標…"); break;
    case CommandMode::CastTarget: modeText = QStringLiteral("請點選施法目標…"); break;
    case CommandMode::TalkTarget: modeText = QStringLiteral("請點選交談 NPC…"); break;
    case CommandMode::LookTarget: modeText = QStringLiteral("請點選觀察物件…"); break;
    case CommandMode::GetTarget: modeText = QStringLiteral("請點選拾取物品…"); break;
    case CommandMode::UseTarget: modeText = QStringLiteral("請點選互動機關…"); break;
    case CommandMode::Explore: break;
    }
    m_modeStatusLabel->setText(modeText);

    bool cb = m_engine->combatMode();
    m_combatToggle->setText(cb ? QStringLiteral("[F] 戰鬥模式：開") : QStringLiteral("[F] 戰鬥模式：關"));
    m_combatToggle->setStyleSheet(cb
        ? QStringLiteral("QPushButton { background:#8c2626; border:1px solid #f09278; color:#fff2eb; font-size:11px; font-weight:bold; border-radius:3px; padding:2px 8px; }")
        : QStringLiteral("QPushButton { background:#2d4a35; border:1px solid #78ab82; color:#e4f5e8; font-size:11px; border-radius:3px; padding:2px 8px; }"));
}
