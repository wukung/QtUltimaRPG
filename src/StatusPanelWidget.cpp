#include "StatusPanelWidget.h"
#include <QGridLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QProgressBar>
#include <QScrollArea>
#include <QSignalBlocker>

MinimapWidget::MinimapWidget(GameEngine* engine, QWidget* parent)
    : QWidget(parent), m_engine(engine) {
    setMinimumHeight(110);
    setMaximumHeight(140);
}

void MinimapWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), QColor(20, 16, 12));
    if (!m_engine) return;
    const MapZone& z = m_engine->currentZone();
    if (z.width <= 0 || z.height <= 0) return;

    int cell = qMax(2, qMin((width() - 8) / z.width, (height() - 8) / z.height));
    int ox = (width() - cell * z.width) / 2;
    int oy = (height() - cell * z.height) / 2;

    for (int y = 0; y < z.height; ++y) {
        for (int x = 0; x < z.width; ++x) {
            if (!z.isExplored(x, y)) continue;
            TileType t = z.tileAt(x, y);
            QColor c(88, 128, 66);
            if (t == TileType::DeepWater || t == TileType::ShallowWater) c = QColor(38, 92, 148);
            else if (t == TileType::StoneWall || t == TileType::DungeonWall || t == TileType::WoodWall) c = QColor(124, 110, 92);
            else if (t == TileType::RoofRed) c = QColor(148, 56, 42);
            else if (t == TileType::RoofBlue) c = QColor(56, 86, 142);
            else if (t == TileType::Path || t == TileType::Cobble || t == TileType::Pier || t == TileType::Bridge) c = QColor(168, 142, 98);
            else if (t == TileType::DarkFloor || t == TileType::StoneFloor || t == TileType::WoodFloor) c = QColor(86, 78, 72);
            else if (t == TileType::Portal || t == TileType::StairsDown || t == TileType::StairsUp) c = QColor(112, 212, 255);
            else if (t == TileType::Lava) c = QColor(232, 92, 32);
            else if (t == TileType::Tree || t == TileType::PineTree) c = QColor(34, 78, 36);
            p.fillRect(ox + x * cell, oy + y * cell, cell, cell, c);
        }
    }

    // Player marker
    p.fillRect(ox + m_engine->playerX() * cell - 1, oy + m_engine->playerY() * cell - 1, cell + 2, cell + 2, QColor(255, 224, 72));
    p.setPen(QColor(186, 140, 56));
    p.drawRect(ox - 1, oy - 1, cell * z.width + 1, cell * z.height + 1);
}

StatusPanelWidget::StatusPanelWidget(GameEngine* engine, TileAtlas* atlas, QWidget* parent)
    : QWidget(parent), m_engine(engine), m_atlas(atlas) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);

    m_tabs = new QTabWidget(this);
    m_tabs->setFocusPolicy(Qt::NoFocus);
    m_tabs->addTab(buildPartyTab(), QStringLiteral("隊伍"));
    m_tabs->addTab(buildEquipmentTab(), QStringLiteral("裝備"));
    m_tabs->addTab(buildSpellsTab(), QStringLiteral("法術"));
    m_tabs->addTab(buildQuestTab(), QStringLiteral("任務"));
    root->addWidget(m_tabs);

    connect(m_engine, &GameEngine::stateChanged, this, &StatusPanelWidget::refresh);
    refresh();
}

void StatusPanelWidget::showTab(int index) {
    if (m_tabs && index >= 0 && index < m_tabs->count()) {
        m_tabs->setCurrentIndex(index);
    }
}

QWidget* StatusPanelWidget::buildPartyTab() {
    auto* w = new QWidget();
    auto* outer = new QVBoxLayout(w);
    outer->setContentsMargins(6, 6, 6, 6);
    m_partyLayout = new QVBoxLayout();
    m_partyLayout->setSpacing(6);
    outer->addLayout(m_partyLayout);
    outer->addStretch(1);
    return w;
}

QWidget* StatusPanelWidget::buildEquipmentTab() {
    auto* w = new QWidget();
    auto* layout = new QVBoxLayout(w);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(5);

    m_equipCharLabel = new QLabel(QStringLiteral("—"));
    m_equipCharLabel->setStyleSheet(QStringLiteral("font-weight:bold; color:#3d210f;"));
    layout->addWidget(m_equipCharLabel);

    // Paperdoll grid
    auto* grid = new QGridLayout();
    grid->setSpacing(4);
    auto makeSlotBtn = [&](EquipSlot slot, const QString& label) {
        auto* btn = new QPushButton(label);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setFixedHeight(26);
        btn->setStyleSheet(QStringLiteral(
            "QPushButton { background:#dfcb9d; border:1px solid #7d5b2e; color:#2b1b0e; font-size:11px; border-radius:2px; padding:1px 4px; }"
            "QPushButton:hover { background:#ebd9ae; }"
        ));
        connect(btn, &QPushButton::clicked, this, [this, slot]() { m_engine->unequipSlot(slot); });
        m_slotButtons[slot] = btn;
        return btn;
    };

    m_equipPortraitLabel = new QLabel();
    m_equipPortraitLabel->setFixedSize(44, 44);
    m_equipPortraitLabel->setAlignment(Qt::AlignCenter);

    grid->addWidget(makeSlotBtn(EquipSlot::Helm, QStringLiteral("頭盔：空")), 0, 1);
    grid->addWidget(makeSlotBtn(EquipSlot::Weapon, QStringLiteral("武器：空")), 1, 0);
    grid->addWidget(m_equipPortraitLabel, 1, 1, Qt::AlignCenter);
    grid->addWidget(makeSlotBtn(EquipSlot::Shield, QStringLiteral("盾牌：空")), 1, 2);
    grid->addWidget(makeSlotBtn(EquipSlot::Armor, QStringLiteral("護甲：空")), 2, 1);
    grid->addWidget(makeSlotBtn(EquipSlot::Accessory, QStringLiteral("飾品：空")), 2, 2);
    layout->addLayout(grid);

    m_equipStatsLabel = new QLabel();
    m_equipStatsLabel->setStyleSheet(QStringLiteral("color:#4f2e14; font-size:12px;"));
    layout->addWidget(m_equipStatsLabel);

    m_bagList = new QListWidget();
    m_bagList->setFocusPolicy(Qt::NoFocus);
    m_bagList->setMaximumHeight(110);
    connect(m_bagList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        if (item) m_engine->useInventoryItem(item->data(Qt::UserRole).toString());
    });
    layout->addWidget(m_bagList);

    auto* useBtn = new QPushButton(QStringLiteral("使用 / 裝備選取物品"));
    useBtn->setFocusPolicy(Qt::NoFocus);
    connect(useBtn, &QPushButton::clicked, this, [this]() {
        if (auto* item = m_bagList->currentItem()) {
            m_engine->useInventoryItem(item->data(Qt::UserRole).toString());
        }
    });
    layout->addWidget(useBtn);
    return w;
}

QWidget* StatusPanelWidget::buildSpellsTab() {
    auto* w = new QWidget();
    auto* layout = new QVBoxLayout(w);
    layout->setContentsMargins(6, 6, 6, 6);

    auto* hint = new QLabel(QStringLiteral("選擇法術後點擊左側地圖目標（或點「立即施放」）："));
    hint->setStyleSheet(QStringLiteral("color:#4f2e14; font-size:11px;"));
    hint->setWordWrap(true);
    layout->addWidget(hint);

    m_spellList = new QListWidget();
    m_spellList->setObjectName(QStringLiteral("spellList"));
    m_spellList->setFocusPolicy(Qt::NoFocus);
    // The highlighted spell is always the engine's selected spell.
    connect(m_spellList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* cur) {
        if (cur) prepareSpell(cur);
    });
    connect(m_spellList, &QListWidget::itemClicked, this, &StatusPanelWidget::prepareSpell);
    connect(m_spellList, &QListWidget::itemDoubleClicked, this, &StatusPanelWidget::castSpell);
    layout->addWidget(m_spellList);

    m_spellDescLabel = new QLabel();
    m_spellDescLabel->setWordWrap(true);
    m_spellDescLabel->setStyleSheet(QStringLiteral("color:#3d210f; font-size:11px;"));
    layout->addWidget(m_spellDescLabel);

    auto* castBtn = new QPushButton(QStringLiteral("準備 / 立即施放選取法術"));
    castBtn->setFocusPolicy(Qt::NoFocus);
    connect(castBtn, &QPushButton::clicked, this, [this]() {
        if (auto* cur = m_spellList->currentItem()) castSpell(cur);
    });
    layout->addWidget(castBtn);
    return w;
}

void StatusPanelWidget::prepareSpell(QListWidgetItem* item) {
    const SpellId id = static_cast<SpellId>(item->data(Qt::UserRole).toInt());
    if (m_engine->selectedSpell() == id && m_engine->commandMode() == CommandMode::CastTarget) return;
    m_engine->selectSpell(id);
}

void StatusPanelWidget::castSpell(QListWidgetItem* item) {
    prepareSpell(item);
    // Single-target spells wait for a click on the map.
    if (m_engine->spellDb().value(m_engine->selectedSpell()).targetType == SpellTargetType::SingleEnemy) return;
    m_engine->castSpellAt(m_engine->playerX(), m_engine->playerY());
    m_engine->setCommandMode(CommandMode::Explore);
}

QWidget* StatusPanelWidget::buildQuestTab() {
    auto* w = new QWidget();
    auto* layout = new QVBoxLayout(w);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);

    m_questList = new QListWidget();
    m_questList->setFocusPolicy(Qt::NoFocus);
    m_questList->setWordWrap(true);
    layout->addWidget(m_questList, 1);

    auto* mapLbl = new QLabel(QStringLiteral("已探索區域小地圖："));
    mapLbl->setStyleSheet(QStringLiteral("color:#3d210f; font-size:11px; font-weight:bold;"));
    layout->addWidget(mapLbl);

    m_minimap = new MinimapWidget(m_engine);
    layout->addWidget(m_minimap);
    return w;
}

void StatusPanelWidget::refresh() {
    refreshPartyTab();
    refreshEquipmentTab();
    refreshSpellsTab();
    refreshQuestTab();
}

void StatusPanelWidget::refreshPartyTab() {
    while (QLayoutItem* item = m_partyLayout->takeAt(0)) {
        if (QWidget* w = item->widget()) w->deleteLater();
        delete item;
    }

    const auto& party = m_engine->party();
    for (int i = 0; i < party.size(); ++i) {
        const Character& c = party[i];
        bool active = (i == m_engine->activePartyIndex());

        auto* card = new QPushButton();
        card->setFocusPolicy(Qt::NoFocus);
        card->setCursor(Qt::PointingHandCursor);
        card->setStyleSheet(active
            ? QStringLiteral("QPushButton { background:#efe0b8; border:2px solid #b3791e; border-radius:4px; text-align:left; padding:4px; }")
            : QStringLiteral("QPushButton { background:#e2cfa4; border:1px solid #8a683a; border-radius:4px; text-align:left; padding:4px; }"));
        card->setMinimumHeight(56);

        auto* row = new QHBoxLayout(card);
        row->setContentsMargins(4, 3, 4, 3);
        row->setSpacing(8);

        auto* portrait = new QLabel();
        portrait->setPixmap(m_atlas->portraitPixmap(c.portraitId).scaled(44, 44, Qt::KeepAspectRatio, Qt::FastTransformation));
        portrait->setFixedSize(44, 44);
        row->addWidget(portrait);

        auto* info = new QVBoxLayout();
        info->setSpacing(2);
        auto* nameLbl = new QLabel(QStringLiteral("%1  Lv.%2").arg(c.name).arg(c.level));
        nameLbl->setStyleSheet(QStringLiteral("font-weight:bold; color:#2b1a0c; font-size:12px; background:transparent; border:none;"));
        info->addWidget(nameLbl);

        auto* statLbl = new QLabel(QStringLiteral("HP %1/%2  MP %3/%4  ATK %5 DEF %6")
                                     .arg(c.hp).arg(c.maxHp).arg(c.mp).arg(c.maxMp)
                                     .arg(c.totalAtk(m_engine->itemDb()))
                                     .arg(c.totalDef(m_engine->itemDb())));
        statLbl->setStyleSheet(QStringLiteral("color:#4e341c; font-size:10.5px; background:transparent; border:none;"));
        info->addWidget(statLbl);

        auto* hpBar = new QProgressBar();
        hpBar->setRange(0, qMax(1, c.maxHp));
        hpBar->setValue(c.hp);
        hpBar->setTextVisible(false);
        hpBar->setFixedHeight(6);
        hpBar->setStyleSheet(QStringLiteral("QProgressBar { background:#4a1a1a; border:none; } QProgressBar::chunk { background:#c73838; }"));
        info->addWidget(hpBar);

        auto* mpBar = new QProgressBar();
        mpBar->setRange(0, qMax(1, c.maxMp));
        mpBar->setValue(c.mp);
        mpBar->setTextVisible(false);
        mpBar->setFixedHeight(5);
        mpBar->setStyleSheet(QStringLiteral("QProgressBar { background:#182e4d; border:none; } QProgressBar::chunk { background:#3a79c4; }"));
        info->addWidget(mpBar);

        row->addLayout(info, 1);
        connect(card, &QPushButton::clicked, this, [this, i]() { m_engine->setActivePartyIndex(i); });
        m_partyLayout->addWidget(card);
    }
}

void StatusPanelWidget::refreshEquipmentTab() {
    if (m_engine->party().isEmpty()) return;
    int idx = qBound(0, m_engine->activePartyIndex(), m_engine->party().size() - 1);
    const Character& c = m_engine->party()[idx];

    m_equipCharLabel->setText(QStringLiteral("%1（%2）").arg(c.name, c.title));
    m_equipPortraitLabel->setPixmap(m_atlas->portraitPixmap(c.portraitId).scaled(42, 42, Qt::KeepAspectRatio, Qt::FastTransformation));
    m_equipStatsLabel->setText(QStringLiteral("ATK: %1   DEF: %2   INT: %3   (點擊欄位可卸下)")
                                   .arg(c.totalAtk(m_engine->itemDb()))
                                   .arg(c.totalDef(m_engine->itemDb()))
                                   .arg(c.totalInt(m_engine->itemDb())));

    auto setSlotText = [&](EquipSlot slot, const QString& prefix) {
        QString txt = prefix + QStringLiteral("：空");
        if (c.equipped.contains(slot)) {
            QString itemId = c.equipped.value(slot);
            txt = prefix + QStringLiteral("：") + m_engine->itemDb().value(itemId).name;
        }
        m_slotButtons[slot]->setText(txt);
    };
    setSlotText(EquipSlot::Helm, QStringLiteral("頭"));
    setSlotText(EquipSlot::Weapon, QStringLiteral("武"));
    setSlotText(EquipSlot::Shield, QStringLiteral("盾"));
    setSlotText(EquipSlot::Armor, QStringLiteral("甲"));
    setSlotText(EquipSlot::Accessory, QStringLiteral("飾"));

    m_bagList->clear();
    const auto& inv = m_engine->inventory();
    for (auto it = inv.constBegin(); it != inv.constEnd(); ++it) {
        if (!m_engine->itemDb().contains(it.key())) continue;
        const Item& item = m_engine->itemDb().value(it.key());
        auto* li = new QListWidgetItem(
            QIcon(m_atlas->itemIcon(item.iconId)),
            QStringLiteral("%1 ×%2").arg(item.name).arg(it.value()));
        li->setData(Qt::UserRole, item.id);
        li->setToolTip(item.description);
        m_bagList->addItem(li);
    }
}

void StatusPanelWidget::refreshSpellsTab() {
    QVector<SpellId> spells;
    if (!m_engine->party().isEmpty()) {
        int idx = qBound(0, m_engine->activePartyIndex(), m_engine->party().size() - 1);
        for (SpellId id : m_engine->party()[idx].spells) {
            if (m_engine->spellDb().contains(id)) spells.append(id);
        }
    }

    // Refreshing must not count as the player choosing a spell.
    const QSignalBlocker blocker(m_spellList);
    // Rebuild only on changes: a refresh between the two clicks would break double-clicking.
    if (spells != m_shownSpells) {
        m_shownSpells = spells;
        m_spellList->clear();
        for (SpellId id : spells) {
            const Spell& sp = m_engine->spellDb().value(id);
            QString label = QStringLiteral("%1  (MP %2%3)")
                                .arg(sp.name)
                                .arg(sp.mpCost)
                                .arg(sp.goldCost > 0 ? QStringLiteral(", %1G").arg(sp.goldCost) : QString());
            auto* li = new QListWidgetItem(label);
            li->setData(Qt::UserRole, static_cast<int>(id));
            li->setToolTip(sp.description);
            m_spellList->addItem(li);
        }
    }
    if (spells.isEmpty()) {
        m_spellDescLabel->clear();
        return;
    }
    // Like castSpellAt(), fall back to the first spell if the selected one is not known.
    const int row = qMax(0, static_cast<int>(spells.indexOf(m_engine->selectedSpell())));
    m_spellList->setCurrentRow(row);
    m_spellDescLabel->setText(m_engine->spellDb().value(spells[row]).description);
}

void StatusPanelWidget::refreshQuestTab() {
    m_questList->clear();
    for (const QuestEntry& q : m_engine->quests()) {
        QString prefix = q.completed ? QStringLiteral("✓ ") : QStringLiteral("◆ ");
        auto* li = new QListWidgetItem(QStringLiteral("%1%2\n   %3").arg(prefix, q.title, q.description));
        li->setForeground(q.completed ? QColor(42, 102, 58) : QColor(48, 28, 14));
        m_questList->addItem(li);
    }
    if (m_minimap) m_minimap->update();
}
