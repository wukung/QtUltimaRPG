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

    auto* btnAttack = makeBtn(QStringLiteral("attack"), QString(), QString());
    auto* btnCast = makeBtn(QStringLiteral("cast"), QString(), QString());
    auto* btnTalk = makeBtn(QStringLiteral("talk"), QString(), QString());
    auto* btnLook = makeBtn(QStringLiteral("look"), QString(), QString());
    auto* btnGet = makeBtn(QStringLiteral("get"), QString(), QString());
    auto* btnUse = makeBtn(QStringLiteral("use"), QString(), QString());
    auto* btnInv = makeBtn(QStringLiteral("inventory"), QString(), QString());
    auto* btnRest = makeBtn(QStringLiteral("rest"), QString(), QString());
    auto* btnSave = makeBtn(QStringLiteral("save"), QString(), QString());
    auto* btnJournal = makeBtn(QStringLiteral("journal"), QString(), QString());

    m_buttons[QStringLiteral("attack")] = btnAttack;
    m_buttons[QStringLiteral("cast")] = btnCast;
    m_buttons[QStringLiteral("talk")] = btnTalk;
    m_buttons[QStringLiteral("look")] = btnLook;
    m_buttons[QStringLiteral("get")] = btnGet;
    m_buttons[QStringLiteral("use")] = btnUse;
    m_buttons[QStringLiteral("inventory")] = btnInv;
    m_buttons[QStringLiteral("rest")] = btnRest;
    m_buttons[QStringLiteral("save")] = btnSave;
    m_buttons[QStringLiteral("journal")] = btnJournal;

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
    m_combatToggle = new QPushButton();
    m_combatToggle->setObjectName(QStringLiteral("combatToggle"));
    m_combatToggle->setFocusPolicy(Qt::NoFocus);
    m_combatToggle->setFixedHeight(24);
    bottomRow->addWidget(m_combatToggle);

    m_modeStatusLabel = new QLabel();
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
    connect(m_engine, &GameEngine::localeChanged, this, &CommandBarWidget::retranslateUi);
    retranslateUi();
}

QPushButton* CommandBarWidget::makeBtn(const QString& iconId, const QString& label, const QString& tip) {
    auto* btn = new QPushButton(QIcon(m_atlas->commandIcon(iconId)), label);
    btn->setIconSize(QSize(22, 22));
    btn->setToolTip(tip);
    btn->setFocusPolicy(Qt::NoFocus);
    btn->setFixedHeight(34);
    btn->setStyleSheet(QStringLiteral(
        "QPushButton { background:#3d2d1e; border:1px solid #967038; color:#f3dcb0; font-size:10.5px; border-radius:3px; padding:1px 3px; }"
        "QPushButton:hover { background:#543e29; }"));
    return btn;
}

void CommandBarWidget::retranslateUi() {
    for (auto it = m_buttons.constBegin(); it != m_buttons.constEnd(); ++it) {
        it.value()->setText(m_engine->uiText(QStringLiteral("cmd_") + it.key()));
        it.value()->setToolTip(m_engine->uiText(QStringLiteral("tip_") + it.key()));
    }
    refresh();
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

    QString modeKey = QStringLiteral("mode_explore");
    switch (mode) {
    case CommandMode::AttackTarget: modeKey = QStringLiteral("mode_attack"); break;
    case CommandMode::CastTarget: modeKey = QStringLiteral("mode_cast"); break;
    case CommandMode::TalkTarget: modeKey = QStringLiteral("mode_talk"); break;
    case CommandMode::LookTarget: modeKey = QStringLiteral("mode_look"); break;
    case CommandMode::GetTarget: modeKey = QStringLiteral("mode_get"); break;
    case CommandMode::UseTarget: modeKey = QStringLiteral("mode_use"); break;
    case CommandMode::Explore: break;
    }
    m_modeStatusLabel->setText(m_engine->uiText(modeKey));

    bool cb = m_engine->combatMode();
    m_combatToggle->setText(m_engine->uiText(cb ? QStringLiteral("combat_on") : QStringLiteral("combat_off")));
    m_combatToggle->setStyleSheet(cb
        ? QStringLiteral("QPushButton { background:#8c2626; border:1px solid #f09278; color:#fff2eb; font-size:11px; font-weight:bold; border-radius:3px; padding:2px 8px; }")
        : QStringLiteral("QPushButton { background:#2d4a35; border:1px solid #78ab82; color:#e4f5e8; font-size:11px; border-radius:3px; padding:2px 8px; }"));
}
