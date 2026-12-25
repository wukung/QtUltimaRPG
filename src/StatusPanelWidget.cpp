#include "StatusPanelWidget.h"
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QRadialGradient>
#include <QSignalBlocker>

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

PaperdollWidget::PaperdollWidget(GameEngine* engine, TileAtlas* atlas, QWidget* parent)
    : QWidget(parent), m_engine(engine), m_atlas(atlas) {
    setFixedSize(112, 134);
}

void PaperdollWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);

    // Ultima VI arched stone alcove backdrop
    QLinearGradient bg(0, 0, 0, height());
    bg.setColorAt(0.0, QColor(52, 40, 28));
    bg.setColorAt(1.0, QColor(28, 20, 14));
    p.setBrush(bg);
    p.setPen(QPen(QColor(186, 140, 58), 2.0));
    p.drawRoundedRect(rect().adjusted(1, 1, -2, -2), 10, 10);

    QPainterPath arch;
    arch.moveTo(10, height() - 8);
    arch.lineTo(10, 44);
    arch.arcTo(QRectF(10, 10, width() - 20, 68), 180, -180);
    arch.lineTo(width() - 10, height() - 8);
    arch.closeSubpath();
    QRadialGradient alcove(QPointF(width() / 2.0, 56), 62);
    alcove.setColorAt(0.0, QColor(142, 112, 74));
    alcove.setColorAt(1.0, QColor(54, 38, 24));
    p.setBrush(alcove);
    p.setPen(QPen(QColor(218, 174, 82), 1.4));
    p.drawPath(arch);

    if (!m_engine || m_engine->party().isEmpty()) return;
    int idx = qBound(0, m_engine->activePartyIndex(), m_engine->party().size() - 1);
    const Character& c = m_engine->party()[idx];

    QColor tunic(46, 98, 168), cloak(28, 66, 118);
    if (c.id == QStringLiteral("lyra")) { tunic = QColor(208, 226, 244); cloak = QColor(112, 186, 226); }
    else if (c.id == QStringLiteral("seraphina")) { tunic = QColor(168, 36, 44); cloak = QColor(112, 22, 32); }
    else if (c.id == QStringLiteral("pippa")) { tunic = QColor(52, 128, 68); cloak = QColor(34, 88, 46); }

    const double cx = width() / 2.0;
    // Contact shadow
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 95));
    p.drawEllipse(QPointF(cx, 118), 26, 6);

    // Cloak behind body
    QPainterPath cl;
    cl.moveTo(cx - 18, 48);
    cl.lineTo(cx + 18, 48);
    cl.lineTo(cx + 26, 110);
    cl.lineTo(cx - 26, 110);
    cl.closeSubpath();
    p.setBrush(cloak);
    p.setPen(QPen(cloak.darker(160), 1.0));
    p.drawPath(cl);

    // Legs & boots
    p.setBrush(QColor(68, 52, 38));
    p.setPen(QPen(QColor(32, 22, 14), 1.0));
    p.drawRoundedRect(QRectF(cx - 14, 84, 11, 24), 3, 3);
    p.drawRoundedRect(QRectF(cx + 3, 84, 11, 24), 3, 3);
    p.setBrush(QColor(78, 48, 28));
    p.drawRoundedRect(QRectF(cx - 16, 104, 14, 11), 3, 3);
    p.drawRoundedRect(QRectF(cx + 2, 104, 14, 11), 3, 3);

    // Torso (changes visibly to leather or steel color depending on equipped armor)
    QColor bodyCol = tunic;
    if (c.equipped.contains(EquipSlot::Armor)) {
        const QString armorId = c.equipped.value(EquipSlot::Armor);
        bodyCol = (armorId == QStringLiteral("leather_brigandine")) ? QColor(138, 96, 56) : QColor(148, 152, 166);
    }
    QLinearGradient bgBody(cx - 18, 48, cx + 18, 88);
    bgBody.setColorAt(0.0, bodyCol.lighter(120));
    bgBody.setColorAt(1.0, bodyCol.darker(125));
    p.setBrush(bgBody);
    p.setPen(QPen(bodyCol.darker(175), 1.2));
    p.drawRoundedRect(QRectF(cx - 18, 48, 36, 38), 7, 7);
    p.fillRect(QRectF(cx - 17, 74, 34, 5), QColor(112, 74, 32));
    p.setBrush(QColor(246, 212, 98));
    p.drawRect(QRectF(cx - 4, 73, 8, 7));

    // Arms
    p.setBrush(bodyCol.darker(108));
    p.drawRoundedRect(QRectF(cx - 28, 50, 10, 28), 4, 4);
    p.drawRoundedRect(QRectF(cx + 18, 50, 10, 28), 4, 4);
    p.setBrush(QColor(238, 198, 160));
    p.drawEllipse(QPointF(cx - 23, 81), 5, 5);
    p.drawEllipse(QPointF(cx + 23, 81), 5, 5);

    // Head portrait clipped cleanly into head oval
    const int icx = static_cast<int>(cx);
    p.save();
    QPainterPath headClip;
    headClip.addEllipse(QPointF(cx, 33), 15, 16);
    p.setClipPath(headClip);
    p.drawPixmap(QRect(icx - 18, 15, 36, 36), m_atlas->portraitPixmap(c.portraitId));
    p.restore();
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(56, 36, 18), 1.2));
    p.drawEllipse(QPointF(cx, 33), 15, 16);

    // Visual overlays for equipped gear
    auto drawSlotIcon = [&](EquipSlot slot, const QRect& target) {
        if (!c.equipped.contains(slot)) return;
        const QString itemId = c.equipped.value(slot);
        if (!m_engine->itemDb().contains(itemId)) return;
        p.drawPixmap(target, m_atlas->itemIcon(m_engine->itemDb().value(itemId).iconId));
    };
    drawSlotIcon(EquipSlot::Helm, QRect(icx - 11, 6, 22, 22));
    drawSlotIcon(EquipSlot::Weapon, QRect(icx - 44, 56, 28, 28));
    drawSlotIcon(EquipSlot::Shield, QRect(icx + 14, 56, 28, 28));
    drawSlotIcon(EquipSlot::Accessory, QRect(icx - 9, 52, 18, 18));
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
    layout->setContentsMargins(6, 5, 6, 5);
    layout->setSpacing(4);

    m_equipCharLabel = new QLabel(QStringLiteral("—"));
    m_equipCharLabel->setStyleSheet(QStringLiteral("font-weight:bold; color:#3d210f; font-size:12px;"));
    layout->addWidget(m_equipCharLabel);

    auto* pdRow = new QHBoxLayout();
    pdRow->setSpacing(6);
    m_paperdoll = new PaperdollWidget(m_engine, m_atlas);
    pdRow->addWidget(m_paperdoll);

    auto* slotsCol = new QVBoxLayout();
    slotsCol->setSpacing(3);
    auto makeSlotBtn = [&](EquipSlot slot, const QString& label) {
        auto* btn = new QPushButton(label);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setIconSize(QSize(18, 18));
        btn->setFixedHeight(24);
        btn->setStyleSheet(QStringLiteral(
            "QPushButton { background:#dfcb9d; border:1px solid #7d5b2e; color:#2b1b0e; font-size:10.5px; border-radius:2px; padding:1px 5px; text-align:left; }"
            "QPushButton:hover { background:#ebd9ae; }"
        ));
        connect(btn, &QPushButton::clicked, this, [this, slot]() { m_engine->unequipSlot(slot); });
        m_slotButtons[slot] = btn;
        return btn;
    };
    slotsCol->addWidget(makeSlotBtn(EquipSlot::Helm, QStringLiteral("頭：空")));
    slotsCol->addWidget(makeSlotBtn(EquipSlot::Weapon, QStringLiteral("武：空")));
    slotsCol->addWidget(makeSlotBtn(EquipSlot::Shield, QStringLiteral("盾：空")));
    slotsCol->addWidget(makeSlotBtn(EquipSlot::Armor, QStringLiteral("甲：空")));
    slotsCol->addWidget(makeSlotBtn(EquipSlot::Accessory, QStringLiteral("飾：空")));
    pdRow->addLayout(slotsCol, 1);
    layout->addLayout(pdRow);

    m_equipStatsLabel = new QLabel();
    m_equipStatsLabel->setStyleSheet(QStringLiteral("color:#4f2e14; font-size:11px; font-weight:bold;"));
    layout->addWidget(m_equipStatsLabel);

    m_bagList = new QListWidget();
    m_bagList->setFocusPolicy(Qt::NoFocus);
    m_bagList->setIconSize(QSize(18, 18));
    m_bagList->setMaximumHeight(92);
    connect(m_bagList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        if (item) m_engine->useInventoryItem(item->data(Qt::UserRole).toString());
    });
    layout->addWidget(m_bagList);

    auto* useBtn = new QPushButton(QStringLiteral("使用 / 裝備選取物品"));
    useBtn->setFocusPolicy(Qt::NoFocus);
    useBtn->setFixedHeight(24);
    useBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background:#4b331d; color:#f7e2b6; border:1px solid #a87e38; border-radius:3px; font-size:11px; }"
        "QPushButton:hover { background:#614226; }"
    ));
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
        card->setMinimumHeight(62);

        auto* row = new QHBoxLayout(card);
        row->setContentsMargins(4, 3, 4, 3);
        row->setSpacing(8);

        auto* portrait = new QLabel();
        portrait->setPixmap(m_atlas->portraitPixmap(c.portraitId).scaled(50, 50, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        portrait->setFixedSize(50, 50);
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
        hpBar->setStyleSheet(QStringLiteral("QProgressBar { background:#4a1a1a; border:1px solid #2b1212; } QProgressBar::chunk { background:#c73838; }"));
        info->addWidget(hpBar);

        auto* mpBar = new QProgressBar();
        mpBar->setRange(0, qMax(1, c.maxMp));
        mpBar->setValue(c.mp);
        mpBar->setTextVisible(false);
        mpBar->setFixedHeight(5);
        mpBar->setStyleSheet(QStringLiteral("QProgressBar { background:#182e4d; border:1px solid #0e1a2c; } QProgressBar::chunk { background:#3a79c4; }"));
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
    m_equipStatsLabel->setText(QStringLiteral("ATK %1  ·  DEF %2  ·  INT %3   （點擊欄位可卸下）")
                                   .arg(c.totalAtk(m_engine->itemDb()))
                                   .arg(c.totalDef(m_engine->itemDb()))
                                   .arg(c.totalInt(m_engine->itemDb())));

    auto setSlot = [&](EquipSlot slot, const QString& prefix) {
        if (c.equipped.contains(slot)) {
            const Item& it = m_engine->itemDb().value(c.equipped.value(slot));
            m_slotButtons[slot]->setIcon(QIcon(m_atlas->itemIcon(it.iconId)));
            m_slotButtons[slot]->setText(prefix + QStringLiteral("：") + it.name);
            m_slotButtons[slot]->setToolTip(it.description);
        } else {
            m_slotButtons[slot]->setIcon(QIcon());
            m_slotButtons[slot]->setText(prefix + QStringLiteral("：空"));
            m_slotButtons[slot]->setToolTip(QString());
        }
    };
    setSlot(EquipSlot::Helm, QStringLiteral("頭"));
    setSlot(EquipSlot::Weapon, QStringLiteral("武"));
    setSlot(EquipSlot::Shield, QStringLiteral("盾"));
    setSlot(EquipSlot::Armor, QStringLiteral("甲"));
    setSlot(EquipSlot::Accessory, QStringLiteral("飾"));

    if (m_paperdoll) m_paperdoll->update();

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
