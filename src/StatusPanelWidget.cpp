#include "StatusPanelWidget.h"
#include <QProgressBar>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QSignalBlocker>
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
            else if (t == TileType::RoofRed) c = QColor(156, 58, 44);
            else if (t == TileType::RoofBlue) c = QColor(58, 92, 152);
            else if (t == TileType::Path || t == TileType::Cobble || t == TileType::Pier || t == TileType::Bridge) c = QColor(178, 148, 102);
            else if (t == TileType::DarkFloor || t == TileType::StoneFloor || t == TileType::WoodFloor) c = QColor(88, 80, 72);
            else if (t == TileType::Portal || t == TileType::StairsDown || t == TileType::StairsUp) c = QColor(118, 222, 255);
            else if (t == TileType::Lava) c = QColor(238, 96, 32);
            else if (t == TileType::Tree || t == TileType::PineTree) c = QColor(36, 82, 38);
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
    m_tabs->addTab(buildEquipmentTab(), QStringLiteral("隊伍與裝備"));
    m_tabs->addTab(buildSpellsTab(), QStringLiteral("法術"));
    m_tabs->addTab(buildQuestTab(), QStringLiteral("任務"));
    root->addWidget(m_tabs);

    connect(m_engine, &GameEngine::stateChanged, this, &StatusPanelWidget::refresh);
    refresh();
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
    const struct { EquipSlot slot; const char* name; const char* label; } slotSpecs[] = {
        {EquipSlot::Weapon, "weaponChoice", "武器"},
        {EquipSlot::Shield, "shieldChoice", "盾牌"},
        {EquipSlot::Helm, "helmChoice", "頭部"},
        {EquipSlot::Armor, "armorChoice", "護甲"},
        {EquipSlot::Accessory, "accessoryChoice", "飾品"}
    };
    for (const auto& spec : slotSpecs) {
        auto* choice = new ItemComboBox(wardrobe);
        const QString label = QString::fromUtf8(spec.label);
        choice->setObjectName(QString::fromLatin1(spec.name));
        choice->setAccessibleName(label);
        choice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        choice->setMinimumContentsLength(5);
        choice->setMinimumHeight(26);
        equipment->addRow(label, choice);
        connect(choice, &QComboBox::activated, this, [this, choice, slot = spec.slot](int index) {
            const QString id = choice->itemData(index).toString();
            const auto& party = m_engine->party();
            if (party.isEmpty()) return;
            if (id == party[m_engine->activePartyIndex()].equipped.value(slot)) return;
            if (id.isEmpty()) m_engine->unequipSlot(slot);
            else m_engine->equipItem(id);
        });
        m_slotChoices[spec.slot] = choice;
    }
    body->addWidget(wardrobe, 1, Qt::AlignTop);
    layout->addLayout(body, 1);

    auto* bag = new QHBoxLayout();
    auto* bagLabel = new QLabel(QStringLiteral("背包"), page);
    m_bagChoices = new ItemComboBox(page);
    m_bagChoices->setObjectName(QStringLiteral("bagChoices"));
    m_bagChoices->setAccessibleName(bagLabel->text());
    m_bagChoices->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_bagChoices->setMinimumContentsLength(7);
    m_useItem = new QPushButton(QStringLiteral("使用"), page);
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
    bag->addWidget(bagLabel);
    bag->addWidget(m_bagChoices, 1);
    bag->addWidget(m_useItem);
    layout->addLayout(bag);
    return page;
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
        button->setText(member.name.section(QChar(0x00b7), 0, 0));
        button->setIcon(m_atlas->portraitPixmap(member.portraitId));
        const QString summary = QStringLiteral("%1　HP %2/%3　MP %4/%5").arg(member.name)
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
    m_equipCharLabel->setText(QStringLiteral("%1　Lv.%2").arg(member.name).arg(member.level));
    m_equipCharLabel->setToolTip(member.title);
    m_equipStatsLabel->setText(QStringLiteral("HP %1/%2　 MP %3/%4　 攻 %5　 防 %6　 智 %7")
        .arg(member.hp).arg(member.maxHp).arg(member.mp).arg(member.maxMp)
        .arg(member.totalAtk(db)).arg(member.totalDef(db)).arg(member.totalInt(db)));
    m_paperdoll->update();

    const auto& inventory = m_engine->inventory();
    QMap<EquipSlot, QVector<ItemChoice>> gear;
    QVector<ItemChoice> bag;
    for (auto it = inventory.constBegin(); it != inventory.constEnd(); ++it) {
        const auto item = db.constFind(it.key());
        if (item == db.constEnd() || it.value() <= 0) continue;
        const ItemChoice choice{item->id, QStringLiteral("%1 ×%2").arg(item->name).arg(it.value()), item->description};
        if (wearable(*item)) {
            if (item->id != member.equipped.value(item->slot)) gear[item->slot].append(choice);
        }
        else bag.append(choice);
    }
    for (auto it = m_slotChoices.constBegin(); it != m_slotChoices.constEnd(); ++it) {
        const QString equipped = member.equipped.value(it.key());
        QVector<ItemChoice>& choices = gear[it.key()];
        choices.prepend({{}, QStringLiteral("未裝備"), QStringLiteral("卸下後會放回隊伍共用裝備。")});
        const auto item = db.constFind(equipped);
        if (item != db.constEnd()) {
            choices.prepend({equipped, item->name + QStringLiteral("（已裝備）"), item->description});
        }
        refreshChoices(it.value(), choices, equipped);
    }

    QString selected = m_bagChoices->currentData().toString();
    if (std::none_of(bag.cbegin(), bag.cend(), [&](const ItemChoice& choice) { return choice.id == selected; })) {
        selected = bag.isEmpty() ? QString() : bag.first().id;
    }
    if (bag.isEmpty()) bag.append({{}, QStringLiteral("背包是空的"), {}});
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
