#include "StatusPanelWidget.h"
#include <QProgressBar>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QSignalBlocker>
#include <QStandardItemModel>
#include <QStyleOptionComboBox>
#include <QWheelEvent>
#include <algorithm>

MinimapWidget::MinimapWidget(GameEngine* engine, QWidget* parent)
    : QWidget(parent), m_engine(engine) {
    setMinimumHeight(110);
    setMaximumHeight(136);
}

void MinimapWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor(22, 17, 13));
    if (!m_engine) return;
    const MapZone& z = m_engine->currentZone();
    if (z.width <= 0 || z.height <= 0) return;

    int cell = qMax(2, qMin((width() - 16) / z.width, (height() - 12) / z.height));
    int ox = (width() - cell * z.width) / 2;
    int oy = (height() - cell * z.height) / 2;

    for (int y = 0; y < z.height; ++y) {
        for (int x = 0; x < z.width; ++x) {
            if (!z.isExplored(x, y)) continue;
            TileType t = z.tileAt(x, y);
            QColor c(88, 132, 66);
            if (t == TileType::DeepWater || t == TileType::ShallowWater) c = QColor(42, 98, 158);
            else if (t == TileType::StoneWall || t == TileType::DungeonWall || t == TileType::WoodWall) c = QColor(132, 118, 98);
            else if (t == TileType::MarbleWall) c = QColor(222, 224, 218);
            else if (t == TileType::EasternWall) c = QColor(218, 206, 194);
            else if (t == TileType::RoofRed) c = QColor(156, 58, 44);
            else if (t == TileType::RoofBlue) c = QColor(58, 92, 152);
            else if (t == TileType::RoofDark) c = QColor(72, 82, 92);
            else if (t == TileType::BambooFence) c = QColor(138, 152, 86);
            else if (t == TileType::MoonGrass) c = QColor(86, 134, 146);
            else if (t == TileType::MossFloor) c = QColor(54, 92, 54);
            else if (t == TileType::ObsidianFloor) c = QColor(56, 48, 82);
            else if (t == TileType::SunkenFloor) c = QColor(58, 96, 102);
            else if (t == TileType::FlagstonePath) c = QColor(148, 156, 162);
            else if (t == TileType::Path || t == TileType::Cobble || t == TileType::Pier || t == TileType::Bridge) c = QColor(178, 148, 102);
            else if (t == TileType::DarkFloor || t == TileType::StoneFloor || t == TileType::WoodFloor) c = QColor(88, 80, 72);
            else if (t == TileType::Portal || t == TileType::StairsDown || t == TileType::StairsUp) c = QColor(118, 222, 255);
            else if (t == TileType::Lava) c = QColor(238, 96, 32);
            else if (t == TileType::Tree || t == TileType::PineTree) c = QColor(36, 82, 38);
            else if (t == TileType::BanyanTree) c = QColor(28, 92, 42);
            else if (t == TileType::CoastalPalm) c = QColor(62, 132, 62);
            else if (t == TileType::MoonWillow) c = QColor(126, 186, 198);
            else if (t == TileType::CypressTree) c = QColor(34, 72, 46);
            else if (t == TileType::BambooClump) c = QColor(78, 148, 72);
            p.fillRect(ox + x * cell, oy + y * cell, cell, cell, c);
        }
    }

    // Player marker
    p.setBrush(QColor(255, 228, 76));
    p.setPen(QPen(QColor(58, 36, 12), 1.0));
    p.drawEllipse(QPointF(ox + (m_engine->playerX() + 0.5) * cell, oy + (m_engine->playerY() + 0.5) * cell), qMax(2.5, cell * 0.7), qMax(2.5, cell * 0.7));

    // Carved bronze frame & subtle compass N
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(196, 148, 64), 1.8));
    p.drawRect(ox - 2, oy - 2, cell * z.width + 3, cell * z.height + 3);
    p.setFont(QFont(QStringLiteral("Georgia"), 9, QFont::Bold));
    p.setPen(QColor(246, 212, 118));
    p.drawText(QRect(width() - 22, 4, 16, 14), Qt::AlignCenter, QStringLiteral("N"));
}

StatusPanelWidget::StatusPanelWidget(GameEngine* engine, TileAtlas* atlas, QWidget* parent)
    : QWidget(parent), m_engine(engine), m_atlas(atlas) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);

    m_tabs = new QTabWidget(this);
    m_tabs->setFocusPolicy(Qt::NoFocus);
    m_tabs->addTab(buildEquipmentTab(), QString());
    m_tabs->addTab(buildSpellsTab(), QString());
    m_tabs->addTab(buildQuestTab(), QString());
    root->addWidget(m_tabs);

    connect(m_engine, &GameEngine::stateChanged, this, &StatusPanelWidget::refresh);
    connect(m_engine, &GameEngine::localeChanged, this, &StatusPanelWidget::retranslateUi);
    retranslateUi();
}

void StatusPanelWidget::showTab(Tab tab) {
    m_tabs->setCurrentIndex(tab);
}

namespace {

class ItemComboBox : public QComboBox {
public:
    explicit ItemComboBox(QWidget* parent) : QComboBox(parent) {
        setFocusPolicy(Qt::NoFocus);
        setStyleSheet(QStringLiteral(
            "QComboBox { color:#2c1a0d; background:#fff2d6; border:1px solid #8b6438;"
            " border-radius:3px; padding:3px 24px 3px 7px; font-size:13px; font-weight:600; }"
            "QComboBox:hover, QComboBox:on { background:#fff9ec; border-color:#674220; }"
            "QComboBox::drop-down { width:22px; border-left:1px solid #a47a47;"
            " background:#e2c48e; }"
            "QComboBox QAbstractItemView { color:#2c1a0d; background:#fff5de;"
            " selection-color:#fff8e7; selection-background-color:#66401f; }"
            "QComboBox QAbstractItemView::item:selected { color:#fff8e7; background:#66401f; }"
        ));
    }

protected:
    void paintEvent(QPaintEvent* event) override {
        QComboBox::paintEvent(event);
        QStyleOptionComboBox option;
        initStyleOption(&option);
        const auto arrow = style()->subControlRect(QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxArrow, this);
        const QPointF center = arrow.center();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(77, 49, 26));
        p.drawPolygon(QPolygonF{center + QPointF(-4, -2), center + QPointF(4, -2), center + QPointF(0, 3)});
    }

    void wheelEvent(QWheelEvent* event) override { event->ignore(); }
};

struct ItemChoice {
    QString id;
    QString label;
    QString description;
    bool usable = true;
};

bool wearable(const Item& item) {
    return item.type == ItemType::Weapon || item.type == ItemType::Shield ||
           item.type == ItemType::Helm || item.type == ItemType::Armor || item.type == ItemType::Accessory;
}

void refreshChoices(QComboBox* combo, const QVector<ItemChoice>& choices, const QString& selected) {
    const QSignalBlocker blocker(combo);
    bool changed = combo->count() != choices.size();
    for (int i = 0; !changed && i < choices.size(); ++i) {
        changed = combo->itemData(i).toString() != choices[i].id || combo->itemText(i) != choices[i].label;
    }
    if (changed) {
        combo->clear();
        for (const ItemChoice& item : choices) {
            combo->addItem(item.label, item.id);
            combo->setItemData(combo->count() - 1, item.description, Qt::ToolTipRole);
            // Unusable choices also have their own label, so a change of state refills the list.
            if (auto* model = qobject_cast<QStandardItemModel*>(combo->model())) {
                model->item(combo->count() - 1)->setEnabled(item.usable);
            }
        }
    }
    combo->setCurrentIndex(combo->findData(selected));
    combo->setToolTip(combo->currentData(Qt::ToolTipRole).toString());
}

} // namespace

QWidget* StatusPanelWidget::buildEquipmentTab() {
    auto* page = new QWidget();
    page->setObjectName(QStringLiteral("partyEquipmentPage"));
    page->setStyleSheet(QStringLiteral(
        "QWidget#partyEquipmentPage QLabel { color:#35210f; font-size:13px; }"
        "QWidget#partyEquipmentPage QPushButton#useBagItem { color:#fff4d8; background:#654324;"
        " border:1px solid #593719; border-radius:3px; padding:4px 13px; font-weight:600; }"
        "QWidget#partyEquipmentPage QPushButton#useBagItem:disabled { color:#543921; background:#d9c295; }"
    ));
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(8, 7, 8, 7);
    layout->setSpacing(6);

    m_partyLayout = new QHBoxLayout();
    m_partyLayout->setSpacing(4);
    layout->addLayout(m_partyLayout);

    m_equipCharLabel = new QLabel();
    m_equipCharLabel->setStyleSheet(QStringLiteral("font-weight:bold; color:#422613; font-size:14px;"));
    layout->addWidget(m_equipCharLabel);
    m_equipStatsLabel = new QLabel();
    m_equipStatsLabel->setStyleSheet(QStringLiteral("color:#35210f; font-size:12px; font-weight:600;"));
    layout->addWidget(m_equipStatsLabel);

    auto* body = new QHBoxLayout();
    body->setSpacing(8);
    m_paperdoll = new PaperdollWidget(m_engine, m_atlas);
    body->addWidget(m_paperdoll, 1);

    auto* wardrobe = new QWidget();
    wardrobe->setMinimumWidth(152);
    wardrobe->setMaximumWidth(215);
    auto* equipment = new QFormLayout(wardrobe);
    equipment->setContentsMargins(0, 3, 0, 0);
    equipment->setHorizontalSpacing(5);
    equipment->setVerticalSpacing(8);
    equipment->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    const struct { EquipSlot slot; const char* name; const char* key; } slotSpecs[] = {
        {EquipSlot::Weapon, "weaponChoice", "slot_weapon"},
        {EquipSlot::Shield, "shieldChoice", "slot_shield"},
        {EquipSlot::Helm, "helmChoice", "slot_helm"},
        {EquipSlot::Armor, "armorChoice", "slot_armor"},
        {EquipSlot::Accessory, "accessoryChoice", "slot_accessory"}
    };
    for (const auto& spec : slotSpecs) {
        auto* choice = new ItemComboBox(wardrobe);
        auto* slotLabel = new QLabel(wardrobe);
        choice->setObjectName(QString::fromLatin1(spec.name));
        choice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        choice->setMinimumContentsLength(5);
        choice->setMinimumHeight(26);
        equipment->addRow(slotLabel, choice);
        connect(choice, &QComboBox::activated, this, [this, choice, slot = spec.slot](int index) {
            const QString id = choice->itemData(index).toString();
            const auto& party = m_engine->party();
            if (party.isEmpty()) return;
            if (id == party[m_engine->activePartyIndex()].equipped.value(slot)) return;
            if (id.isEmpty()) m_engine->unequipSlot(slot);
            else m_engine->equipItem(id);
        });
        m_slotLabels[spec.slot] = slotLabel;
        m_slotChoices[spec.slot] = choice;
    }
    body->addWidget(wardrobe, 1, Qt::AlignTop);
    layout->addLayout(body, 1);

    auto* bag = new QHBoxLayout();
    m_bagLabel = new QLabel(page);
    m_bagChoices = new ItemComboBox(page);
    m_bagChoices->setObjectName(QStringLiteral("bagChoices"));
    m_bagChoices->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_bagChoices->setMinimumContentsLength(7);
    m_useItem = new QPushButton(page);
    m_useItem->setObjectName(QStringLiteral("useBagItem"));
    m_useItem->setFocusPolicy(Qt::NoFocus);
    connect(m_bagChoices, &QComboBox::currentIndexChanged, this, [this]() {
        m_bagChoices->setToolTip(m_bagChoices->currentData(Qt::ToolTipRole).toString());
        const ItemType type = m_engine->itemDb().value(m_bagChoices->currentData().toString()).type;
        m_useItem->setEnabled(!m_bagChoices->currentData().toString().isEmpty() && type != ItemType::KeyItem);
    });
    connect(m_useItem, &QPushButton::clicked, this, [this]() {
        m_engine->useInventoryItem(m_bagChoices->currentData().toString());
    });
    bag->addWidget(m_bagLabel);
    bag->addWidget(m_bagChoices, 1);
    bag->addWidget(m_useItem);
    layout->addLayout(bag);
    return page;
}

QWidget* StatusPanelWidget::buildSpellsTab() {
    auto* w = new QWidget();
    auto* layout = new QVBoxLayout(w);
    layout->setContentsMargins(6, 6, 6, 6);

    m_spellHintLabel = new QLabel();
    m_spellHintLabel->setStyleSheet(QStringLiteral("color:#4f2e14; font-size:11px;"));
    m_spellHintLabel->setWordWrap(true);
    layout->addWidget(m_spellHintLabel);

    m_spellList = new QListWidget();
    m_spellList->setObjectName(QStringLiteral("spellList"));
    m_spellList->setFocusPolicy(Qt::NoFocus);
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

    m_castBtn = new QPushButton();
    m_castBtn->setFocusPolicy(Qt::NoFocus);
    connect(m_castBtn, &QPushButton::clicked, this, [this]() {
        if (auto* cur = m_spellList->currentItem()) castSpell(cur);
    });
    layout->addWidget(m_castBtn);
    return w;
}

void StatusPanelWidget::prepareSpell(QListWidgetItem* item) {
    if (!item) return;
    const SpellId id = static_cast<SpellId>(item->data(Qt::UserRole).toInt());
    if (m_engine->selectedSpell() == id && m_engine->commandMode() == CommandMode::CastTarget) return;
    m_engine->selectSpell(id);
}

void StatusPanelWidget::castSpell(QListWidgetItem* item) {
    if (!item) return;
    prepareSpell(item);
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

    m_minimapLabel = new QLabel();
    m_minimapLabel->setStyleSheet(QStringLiteral("color:#3d210f; font-size:11px; font-weight:bold;"));
    layout->addWidget(m_minimapLabel);

    m_minimap = new MinimapWidget(m_engine);
    layout->addWidget(m_minimap);
    return w;
}

void StatusPanelWidget::retranslateUi() {
    m_tabs->setTabText(Equipment, m_engine->uiText(QStringLiteral("tab_party_equipment")));
    m_tabs->setTabText(Spells, m_engine->uiText(QStringLiteral("tab_spells")));
    m_tabs->setTabText(Quests, m_engine->uiText(QStringLiteral("tab_quests")));

    const struct { EquipSlot slot; const char* key; } slotKeys[] = {
        {EquipSlot::Weapon, "slot_weapon"},
        {EquipSlot::Shield, "slot_shield"},
        {EquipSlot::Helm, "slot_helm"},
        {EquipSlot::Armor, "slot_armor"},
        {EquipSlot::Accessory, "slot_accessory"}
    };
    for (const auto& sk : slotKeys) {
        const QString text = m_engine->uiText(QString::fromLatin1(sk.key));
        if (m_slotLabels.contains(sk.slot)) m_slotLabels[sk.slot]->setText(text);
        if (m_slotChoices.contains(sk.slot)) m_slotChoices[sk.slot]->setAccessibleName(text);
    }
    const QString bagText = m_engine->uiText(QStringLiteral("bag_label"));
    if (m_bagLabel) m_bagLabel->setText(bagText);
    if (m_bagChoices) m_bagChoices->setAccessibleName(bagText);
    if (m_useItem) m_useItem->setText(m_engine->uiText(QStringLiteral("btn_use")));
    if (m_spellHintLabel) m_spellHintLabel->setText(m_engine->uiText(QStringLiteral("spells_hint")));
    if (m_castBtn) m_castBtn->setText(m_engine->uiText(QStringLiteral("btn_cast_spell")));
    if (m_minimapLabel) m_minimapLabel->setText(m_engine->uiText(QStringLiteral("minimap_label")));
    if (m_paperdoll) m_paperdoll->setAccessibleName(m_engine->uiText(QStringLiteral("paperdoll_accessible")));
    m_shownSpells.clear();
    refresh();
}

void StatusPanelWidget::refresh() {
    refreshPartyTab();
    refreshEquipmentTab();
    refreshSpellsTab();
    refreshQuestTab();
}

void StatusPanelWidget::refreshPartyTab() {
    const auto& party = m_engine->party();
    while (m_partyButtons.size() > party.size()) {
        auto* button = m_partyButtons.takeLast();
        m_partyLayout->removeWidget(button);
        button->hide();
        button->deleteLater();
    }
    while (m_partyButtons.size() < party.size()) {
        const int index = m_partyButtons.size();
        auto* button = new QPushButton();
        button->setObjectName(QStringLiteral("partyMember%1").arg(index));
        button->setFocusPolicy(Qt::NoFocus);
        button->setCheckable(true);
        button->setMinimumHeight(42);
        button->setIconSize(QSize(22, 22));
        button->setCursor(Qt::PointingHandCursor);
        button->setStyleSheet(QStringLiteral(
            "QPushButton { background:#e3cda0; color:#392512; border:1px solid #967244; padding:2px 5px 12px 5px; }"
            "QPushButton:checked { background:#654324; color:#fff1ca; border:1px solid #be924b; font-weight:bold; }"
            "QPushButton:hover:!checked { background:#f2dfb3; }"));
        connect(button, &QPushButton::clicked, this, [this, index]() { m_engine->setActivePartyIndex(index); });
        auto* bars = new QVBoxLayout(button);
        bars->setContentsMargins(6, 0, 6, 4);
        bars->setSpacing(1);
        bars->addStretch(1);
        const struct { const char* name; const char* color; int height; } barSpecs[] = {
            {"hpBar", "#c23434", 5}, {"mpBar", "#356fb8", 4}
        };
        for (const auto& spec : barSpecs) {
            auto* bar = new QProgressBar(button);
            bar->setObjectName(QString::fromLatin1(spec.name));
            bar->setAttribute(Qt::WA_TransparentForMouseEvents);
            bar->setTextVisible(false);
            bar->setFixedHeight(spec.height);
            bar->setStyleSheet(QStringLiteral(
                "QProgressBar { background:#35241a; border:none; } QProgressBar::chunk { background:%1; }")
                .arg(QString::fromLatin1(spec.color)));
            bars->addWidget(bar);
        }
        m_partyLayout->addWidget(button, 1);
        m_partyButtons.append(button);
    }
    for (int i = 0; i < party.size(); ++i) {
        const Character& member = party[i];
        auto* button = m_partyButtons[i];
        button->setText(member.name.section(QChar(0x00b7), 0, 0).section(QLatin1Char(' '), 0, 0));
        button->setIcon(m_atlas->portraitPixmap(member.portraitId));
        const QString summary = m_engine->uiText(QStringLiteral("member_tooltip_fmt")).arg(member.name)
            .arg(member.hp).arg(member.maxHp).arg(member.mp).arg(member.maxMp);
        button->setToolTip(summary);
        button->setAccessibleName(summary);
        auto* hp = button->findChild<QProgressBar*>(QStringLiteral("hpBar"));
        hp->setMaximum(qMax(1, member.maxHp));
        hp->setValue(qBound(0, member.hp, hp->maximum()));
        auto* mp = button->findChild<QProgressBar*>(QStringLiteral("mpBar"));
        mp->setMaximum(qMax(1, member.maxMp));
        mp->setValue(qBound(0, member.mp, mp->maximum()));
        button->setChecked(i == m_engine->activePartyIndex());
    }
}

void StatusPanelWidget::refreshEquipmentTab() {
    if (m_engine->party().isEmpty()) return;
    const Character& member = m_engine->party()[m_engine->activePartyIndex()];
    const auto& db = m_engine->itemDb();
    m_equipCharLabel->setText(m_engine->uiText(QStringLiteral("member_header_fmt")).arg(member.name).arg(member.level));
    m_equipCharLabel->setToolTip(member.title);
    m_equipStatsLabel->setText(m_engine->uiText(QStringLiteral("stats_line"))
        .arg(member.hp).arg(member.maxHp).arg(member.mp).arg(member.maxMp)
        .arg(member.totalAtk(db)).arg(member.totalDef(db)).arg(member.totalInt(db)));
    m_paperdoll->update();

    const auto& inventory = m_engine->inventory();
    QMap<EquipSlot, QVector<ItemChoice>> gear;
    QMap<EquipSlot, QVector<ItemChoice>> unusable;
    QVector<ItemChoice> bag;
    for (auto it = inventory.constBegin(); it != inventory.constEnd(); ++it) {
        const auto item = db.constFind(it.key());
        if (item == db.constEnd() || it.value() <= 0) continue;
        const ItemChoice choice{item->id, QStringLiteral("%1 ×%2").arg(item->name).arg(it.value()), item->description};
        if (wearable(*item)) {
            if (item->id == member.equipped.value(item->slot)) continue;
            if (m_engine->canEquipItem(member, item->id)) {
                gear[item->slot].append(choice);
            } else {
                // Keep it visible, or a purchase for somebody else would seem lost.
                unusable[item->slot].append({item->id,
                    m_engine->uiText(QStringLiteral("equip_unusable_fmt")).arg(choice.label),
                    m_engine->uiText(QStringLiteral("equip_unusable_tip")), false});
            }
        }
        else bag.append(choice);
    }
    const bool wieldingTwoHanded = member.equipped.contains(EquipSlot::Weapon) &&
                                   db.value(member.equipped.value(EquipSlot::Weapon)).twoHanded;
    for (auto it = m_slotChoices.constBegin(); it != m_slotChoices.constEnd(); ++it) {
        if (it.key() == EquipSlot::Shield && (member.isCaster || wieldingTwoHanded)) {
            const QString blocked = m_engine->uiText(QStringLiteral("equip_shield_blocked"));
            refreshChoices(it.value(), {{QString(), blocked, blocked}}, QString());
            it.value()->setEnabled(false);
            continue;
        }
        it.value()->setEnabled(true);
        const QString equipped = member.equipped.value(it.key());
        QVector<ItemChoice>& choices = gear[it.key()];
        choices.prepend({{}, m_engine->uiText(QStringLiteral("equip_none")),
                         m_engine->uiText(QStringLiteral("equip_none_tip"))});
        const auto item = db.constFind(equipped);
        if (item != db.constEnd()) {
            choices.prepend({equipped,
                             m_engine->uiText(QStringLiteral("equip_equipped_fmt")).arg(item->name),
                             item->description});
        }
        choices += unusable.value(it.key());
        refreshChoices(it.value(), choices, equipped);
    }

    QString selected = m_bagChoices->currentData().toString();
    if (std::none_of(bag.cbegin(), bag.cend(), [&](const ItemChoice& choice) { return choice.id == selected; })) {
        selected = bag.isEmpty() ? QString() : bag.first().id;
    }
    if (bag.isEmpty()) bag.append({{}, m_engine->uiText(QStringLiteral("bag_empty")), {}});
    refreshChoices(m_bagChoices, bag, selected);
    m_useItem->setEnabled(!selected.isEmpty() && db.value(selected).type != ItemType::KeyItem);
}

void StatusPanelWidget::refreshSpellsTab() {
    QVector<SpellId> spells;
    if (!m_engine->party().isEmpty()) {
        int idx = qBound(0, m_engine->activePartyIndex(), m_engine->party().size() - 1);
        for (SpellId id : m_engine->party()[idx].spells) {
            if (m_engine->spellDb().contains(id)) spells.append(id);
        }
    }

    const QSignalBlocker blocker(m_spellList);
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
