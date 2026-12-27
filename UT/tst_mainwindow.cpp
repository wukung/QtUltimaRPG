#include <QtTest>
#include <QDialog>
#include <QMessageBox>
#include <QProgressBar>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <QTimer>
#include "MainWindow.h"

class TestMainWindow : public QObject {
    Q_OBJECT
public:
    static void initMain() {
        // Keep dialogs off screen and clickable from the test.
        qputenv("QT_QPA_PLATFORM", "offscreen");
        QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    }

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void loadingFromDefeatDialogIsSafe();
    void decliningReviveWithoutSaveIsNotStuck();
    void shopOffersEveryItem_data();
    void shopOffersEveryItem();
    void highlightedSpellIsTheOneCast();
    void doubleClickCastsSpell();
    void sundialFitsInsideTopBar();
    void cinematicsFollowGameProgress();
    void equipmentFollowsSelectedMemberAndChangesPortrait();
    void equippedSwordKeepsFingersInFrontOfHilt();
    void idleHeadgearAndRingFitTheBody();
    void partyButtonsShowEveryMembersHealth();
    void languageSelectorSwitchesLocaleAndCinematics();
    void snowTownEquipmentUpdatesPaperdoll();
    void casterPaperdollShowsTwoHandedStaffAndDisablesShield();
    void unusableGearIsListedButDisabled();
    void stavesPassThroughBothHands();
    void headgearIsCenteredAndFullyVisible();

private:
    static bool loadWholeParty(GameEngine* engine);
    static void clickSpell(QListWidget* list, int row, bool twice = false);
    static void defeatParty(GameEngine* engine);
    QTimer m_clicker;
    int m_questions = 0;
};

void TestMainWindow::initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    m_clicker.setInterval(10);
    // Decline every question and dismiss every other message.
    connect(&m_clicker, &QTimer::timeout, this, [this]() {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (!box) return;
        if (QAbstractButton* no = box->button(QMessageBox::No)) {
            ++m_questions;
            no->click();
        } else if (QAbstractButton* ok = box->button(QMessageBox::Ok)) {
            ok->click();
        }
    });
}

void TestMainWindow::init() {
    QFile::remove(GameEngine::defaultSavePath());
    m_questions = 0;
    m_clicker.start();
}

void TestMainWindow::cleanup() {
    m_clicker.stop();
    QFile::remove(GameEngine::defaultSavePath());
}

void TestMainWindow::defeatParty(GameEngine* engine) {
    const int px = engine->playerX();
    const int py = engine->playerY();
    // Several attackers, so that some still have a turn left after the party falls.
    const QVector<QPoint> spots = { {px + 1, py}, {px - 1, py}, {px, py - 1}, {px, py + 1} };
    for (const QPoint& s : spots) {
        engine->currentZoneMutable().monsters.append({ QStringLiteral("test_ogre"), QStringLiteral("ogre"), QStringLiteral("cult_acolyte"),
            s.x(), s.y(), 99999, 99999, 9999, 0, 0, 0, 5, 0, true, true, QString(), QString(), QString() });
    }
    QSignalSpy defeated(engine, &GameEngine::partyDefeated);
    for (int i = 0; i < 10 && defeated.isEmpty(); ++i) {
        engine->cycleActivePartyMember();
        engine->attackAtTile(px + 1, py);
    }
    QCOMPARE(defeated.count(), 1);
}

void TestMainWindow::loadingFromDefeatDialogIsSafe() {
    MainWindow w;
    GameEngine* engine = w.engine();
    const int gold = engine->gold();
    QVERIFY(engine->saveToFile(GameEngine::defaultSavePath()));

    defeatParty(engine);
    QTRY_COMPARE(m_questions, 1);
    QTRY_VERIFY(!engine->isPartyDefeated());
    QCOMPARE(engine->gold(), gold);
    // The monsters of the abandoned fight must not hurt the loaded party.
    for (const Character& c : engine->party()) QCOMPARE(c.hp, c.maxHp);
}

void TestMainWindow::decliningReviveWithoutSaveIsNotStuck() {
    MainWindow w;
    GameEngine* engine = w.engine();
    defeatParty(engine);
    QTRY_COMPARE(m_questions, 1);
    QTRY_VERIFY(!engine->isPartyDefeated());
    for (const Character& c : engine->party()) QVERIFY(c.hp > 0);
}

void TestMainWindow::shopOffersEveryItem_data() {
    QTest::addColumn<QString>("zoneId");
    QTest::addColumn<QString>("npcId");
    QTest::newRow("blacksmith") << QStringLiteral("harborwatch") << QStringLiteral("hw_merchant");
    QTest::newRow("quartermaster") << QStringLiteral("ironcrest") << QStringLiteral("ic_merchant");
    QTest::newRow("snow_smith") << QStringLiteral("snow_town") << QStringLiteral("snow_smith");
    QTest::newRow("snow_yu") << QStringLiteral("snow_town") << QStringLiteral("snow_yu");
}

void TestMainWindow::shopOffersEveryItem() {
    QFETCH(QString, zoneId);
    QFETCH(QString, npcId);

    MainWindow w;
    w.show();
    GameEngine* engine = w.engine();
    if (engine->currentZoneId() != zoneId) {
        auto& z = engine->currentZoneMutable();
        const int px = engine->playerX();
        const int py = engine->playerY() + 1;
        z.setTile(px, py, TileType::StoneFloor);
        z.portals.prepend({ px, py, zoneId, 5, 5, QString(), QString(), QString() });
        engine->movePlayer(Direction::South);
    }
    engine->talkToNpc(npcId);
    QCOMPARE(engine->activeNpcId(), npcId);
    QCoreApplication::processEvents();

    QStringList shopItems;
    for (const NPC& n : engine->currentZone().npcs) {
        if (n.id == npcId) shopItems = n.shopItemIds;
    }
    QVERIFY(shopItems.size() > 3);
    for (const QString& id : shopItems) {
        const Item item = engine->itemDb().value(id);
        QPushButton* found = nullptr;
        for (QPushButton* b : w.findChildren<QPushButton*>()) {
            if (b->toolTip().contains(QStringLiteral("購買 ") + item.name)) found = b;
        }
        QVERIFY2(found, qPrintable(id));
        QVERIFY2(found->isVisible(), qPrintable(id));
        QVERIFY2(w.rect().contains(QRect(found->mapTo(&w, QPoint(0, 0)), found->size())), qPrintable(id));
    }
    const QString shot = qEnvironmentVariable("SHOP_SCREENSHOT_DIR");
    if (!shot.isEmpty()) w.grab().save(shot + QLatin1Char('/') + npcId + QStringLiteral(".png"));
}

void TestMainWindow::clickSpell(QListWidget* list, int row, bool twice) {
    const QPoint pos = list->visualItemRect(list->item(row)).center();
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, pos);
    if (twice) QTest::mouseDClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, pos);
}

void TestMainWindow::highlightedSpellIsTheOneCast() {
    MainWindow w;
    w.show();
    w.findChild<StatusPanelWidget*>()->showTab(StatusPanelWidget::Spells);
    GameEngine* engine = w.engine();
    auto* list = w.findChild<QListWidget*>(QStringLiteral("spellList"));
    QVERIFY(list);
    auto highlighted = [list]() { return static_cast<SpellId>(list->currentItem()->data(Qt::UserRole).toInt()); };
    const QVector<SpellId> spells = engine->party()[0].spells;
    QVERIFY(spells.size() >= 2);
    QCOMPARE(highlighted(), engine->selectedSpell());

    clickSpell(list, 1);
    QCOMPARE(engine->selectedSpell(), spells[1]);
    QCOMPARE(engine->commandMode(), CommandMode::CastTarget);
    QCOMPARE(highlighted(), spells[1]);

    // Any later refresh keeps the highlight.
    engine->setCommandMode(CommandMode::Explore);
    QCOMPARE(highlighted(), spells[1]);

    // Clicking the highlighted spell again prepares it again.
    clickSpell(list, 1);
    QCOMPARE(engine->commandMode(), CommandMode::CastTarget);

    // Learning a spell rebuilds the list and selects the new spell.
    engine->addItem(QStringLiteral("dragonfire_ale"), 1);
    engine->talkToNpc(QStringLiteral("aldous"));
    engine->submitDialogueKeyword(QStringLiteral("麥酒"));
    QCOMPARE(engine->selectedSpell(), SpellId::AstralSlash);
    QCOMPARE(list->count(), spells.size() + 1);
    QCOMPARE(highlighted(), SpellId::AstralSlash);
}

void TestMainWindow::doubleClickCastsSpell() {
    MainWindow w;
    w.show();
    w.findChild<StatusPanelWidget*>()->showTab(StatusPanelWidget::Spells);
    GameEngine* engine = w.engine();
    auto* list = w.findChild<QListWidget*>(QStringLiteral("spellList"));
    int row = -1;
    for (int i = 0; i < list->count(); ++i) {
        const auto id = static_cast<SpellId>(list->item(i)->data(Qt::UserRole).toInt());
        if (engine->spellDb().value(id).targetType != SpellTargetType::SingleEnemy) row = i;
    }
    QVERIFY(row >= 0);
    const auto id = static_cast<SpellId>(list->item(row)->data(Qt::UserRole).toInt());
    const int mp = engine->party()[0].mp;
    clickSpell(list, row, true);
    QCOMPARE(engine->party()[0].mp, mp - engine->spellDb().value(id).mpCost);
    QCOMPARE(engine->commandMode(), CommandMode::Explore);
}

void TestMainWindow::sundialFitsInsideTopBar() {
    MainWindow w;
    w.show();
    auto* sundial = w.findChild<CelestialSundialWidget*>();
    QVERIFY(sundial);
    const QWidget* bar = sundial->parentWidget();
    const int border = 2;
    const QRect inside = bar->rect().adjusted(border, border, -border, -border);
    QVERIFY2(inside.contains(sundial->geometry()),
             qPrintable(QStringLiteral("sundial bottom %1, bar inside bottom %2").arg(sundial->geometry().bottom()).arg(inside.bottom())));
}

void TestMainWindow::cinematicsFollowGameProgress() {
    MainWindow w;
    w.show();
    auto cinematic = [&]() { return w.findChild<QDialog*>(QStringLiteral("cinematicDialog")); };

    w.showWelcomeIfInteractive(false);
    QVERIFY(!cinematic());
    w.showWelcomeIfInteractive(true);
    QTRY_VERIFY(cinematic() && cinematic()->isVisible());
    QCOMPARE(cinematic()->windowTitle(), QStringLiteral("序章 · 望港村的晨霧"));
    QVERIFY(!QPixmap(QStringLiteral(":/assets/cinematics/opening.jpg")).isNull());
    QTest::keyClick(cinematic()->findChild<QPushButton*>(), Qt::Key_Return);
    QTRY_VERIFY(!cinematic());

    GameEngine* engine = w.engine();
    MapZone& zone = engine->currentZoneMutable();
    zone.monsters.clear();
    const int x = engine->playerX(), y = engine->playerY() + 1;
    zone.setTile(x, y, TileType::Cobble);

    Monster boss;
    boss.x = x;
    boss.y = y;
    boss.hp = boss.maxHp = 1;
    boss.def = 0;
    for (const QString& tag : {QStringLiteral("malakor"), QStringLiteral("leviathan")}) {
        boss.id = boss.name = boss.bossTag = tag;
        zone.monsters.append(boss);
        engine->attackAtTile(x, y);
        if (tag == QStringLiteral("malakor")) QVERIFY(!cinematic());
    }

    QVERIFY(engine->isGameWon());
    QTRY_VERIFY(cinematic() && cinematic()->isVisible());
    QCOMPARE(cinematic()->windowTitle(), QStringLiteral("尾聲 · 雙月重輝"));
    QVERIFY(!QPixmap(QStringLiteral(":/assets/cinematics/ending.jpg")).isNull());
    QTest::keyClick(cinematic(), Qt::Key_Escape);
    QTRY_VERIFY(!cinematic());

    QTimer::singleShot(0, &w, []() {
        auto* confirmation = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        QVERIFY(confirmation);
        confirmation->button(QMessageBox::Yes)->click();
    });
    QVERIFY(QMetaObject::invokeMethod(&w, "onNewGame"));
    QVERIFY(!engine->isGameWon());
    QTRY_VERIFY(cinematic() && cinematic()->isVisible());
    QCOMPARE(cinematic()->windowTitle(), QStringLiteral("序章 · 望港村的晨霧"));
}

void TestMainWindow::equipmentFollowsSelectedMemberAndChangesPortrait() {
    MainWindow w;
    GameEngine* engine = w.engine();
    QTemporaryFile save;
    QVERIFY(save.open());
    QJsonObject seraphina{
        {QStringLiteral("id"), QStringLiteral("seraphina")},
        {QStringLiteral("name"), QStringLiteral("瑟拉菲娜")},
        {QStringLiteral("portraitId"), QStringLiteral("seraphina")}
    };
    QJsonObject rowan{
        {QStringLiteral("id"), QStringLiteral("rowan")},
        {QStringLiteral("name"), QStringLiteral("羅溫")},
        {QStringLiteral("portraitId"), QStringLiteral("rowan")}
    };
    const QJsonObject root{{QStringLiteral("party"), QJsonArray{rowan, seraphina}}};
    QVERIFY(save.write(QJsonDocument(root).toJson()) > 0);
    QVERIFY(save.flush());
    QVERIFY(engine->loadFromFile(save.fileName()));
    w.show();
    auto* panel = w.findChild<StatusPanelWidget*>();
    panel->showTab(StatusPanelWidget::Equipment);
    auto* portrait = panel->findChild<PaperdollWidget*>();
    QVERIFY(portrait && portrait->isVisible());
    QVERIFY(!QPixmap(QStringLiteral(":/assets/portraits/party.png")).isNull());
    QVERIFY(!QPixmap(QStringLiteral(":/assets/portraits/equipment.png")).isNull());
    const QImage rowanArt = portrait->grab().toImage();
    auto* second = panel->findChild<QPushButton*>(QStringLiteral("partyMember1"));
    QVERIFY(second);
    QTest::mouseClick(second, Qt::LeftButton);
    QCOMPARE(engine->activePartyIndex(), 1);
    QVERIFY(second->isChecked());
    const QImage lyraArt = portrait->grab().toImage();
    QVERIFY(lyraArt != rowanArt);
    const struct { EquipSlot slot; const char* control; const char* id; } gear[] = {
        {EquipSlot::Weapon, "weaponChoice", "wooden_sword"},
        {EquipSlot::Weapon, "weaponChoice", "iron_blade"},
        {EquipSlot::Weapon, "weaponChoice", "knight_longsword"},
        {EquipSlot::Weapon, "weaponChoice", "astral_greatsword"},
        {EquipSlot::Shield, "shieldChoice", "iron_shield"},
        {EquipSlot::Shield, "shieldChoice", "kite_shield"},
        {EquipSlot::Helm, "helmChoice", "steel_helm"},
        {EquipSlot::Helm, "helmChoice", "moon_circlet"},
        {EquipSlot::Helm, "helmChoice", "seraphic_circlet"},
        {EquipSlot::Armor, "armorChoice", "leather_brigandine"},
        {EquipSlot::Armor, "armorChoice", "chainmail_hauberk"},
        {EquipSlot::Accessory, "accessoryChoice", "silver_ring"}
    };
    for (const auto& piece : gear) {
        const QString id = QString::fromLatin1(piece.id);
        engine->addItem(id, 1);
        engine->setActivePartyIndex(1);
        auto* choice = panel->findChild<QComboBox*>(QString::fromLatin1(piece.control));
        QVERIFY(choice);
        QCOMPARE(choice->focusPolicy(), Qt::NoFocus);
        const int index = choice->findData(id);
        QVERIFY(index >= 0);
        QVERIFY(QMetaObject::invokeMethod(choice, "activated", Q_ARG(int, index)));
        QCOMPARE(engine->party()[1].equipped.value(piece.slot), id);
        QVERIFY(!engine->party()[0].equipped.contains(piece.slot));
        QVERIFY(portrait->grab().toImage() != lyraArt);
        const int empty = choice->findData(QString());
        QVERIFY(empty >= 0);
        QVERIFY(QMetaObject::invokeMethod(choice, "activated", Q_ARG(int, empty)));
        QVERIFY(!engine->party()[1].equipped.contains(piece.slot));
        QCOMPARE(portrait->grab().toImage(), lyraArt);
    }
}

void TestMainWindow::equippedSwordKeepsFingersInFrontOfHilt() {
    MainWindow w;
    w.show();
    auto* engine = w.engine();
    auto* portrait = w.findChild<PaperdollWidget*>();
    QVERIFY(portrait && portrait->isVisible());
    for (const QString& id : { QStringLiteral("rowan"), QStringLiteral("lyra"),
                               QStringLiteral("seraphina"), QStringLiteral("pippa") }) {
        QVERIFY(!QPixmap(QStringLiteral(":/assets/portraits/battle-%1.png").arg(id)).isNull());
    }

    // Wearing a shield keeps Rowan in the same combat pose when he removes the sword.
    engine->addItem(QStringLiteral("iron_shield"), 1);
    QVERIFY(engine->equipItem(QStringLiteral("iron_shield")));
    QVERIFY(engine->unequipSlot(EquipSlot::Weapon));
    const QImage emptyHand = portrait->grab().toImage();
    QVERIFY(engine->equipItem(QStringLiteral("wooden_sword")));
    const QImage holdingSword = portrait->grab().toImage();
    QVERIFY(emptyHand != holdingSword);

    const double units = 981.0 / 565.0;
    const double scale = qMin((portrait->width() - 10) / (441 * units),
                              (portrait->height() - 4) / (630 * units));
    const QPointF center(portrait->width() / 2.0, portrait->height() / 2.0);
    const QPointF framingCenter(265, 996 - 282 * units);
    const QPoint grip = ((center + (QPointF(160, 373) - framingCenter) * scale)
                         * emptyHand.devicePixelRatio()).toPoint();
    const QRect knuckles(grip - QPoint(2, 2), QSize(5, 5));
    QCOMPARE(holdingSword.copy(knuckles), emptyHand.copy(knuckles));
    // The hilt passes through the fist: crossguard right above it, pommel right below.
    const double pixel = scale * emptyHand.devicePixelRatio();
    for (const double dy : { -36.0, 38.0 }) {
        const QPoint at = grip + QPointF(-1 * pixel, dy * pixel).toPoint();
        QVERIFY(holdingSword.pixel(at) != emptyHand.pixel(at));
    }
}

bool TestMainWindow::loadWholeParty(GameEngine* engine) {
    QJsonArray party;
    for (const char* id : { "rowan", "lyra", "seraphina", "pippa" }) {
        party.append(QJsonObject{{QStringLiteral("id"), QString::fromLatin1(id)},
                                 {QStringLiteral("name"), QString::fromLatin1(id)},
                                 {QStringLiteral("portraitId"), QString::fromLatin1(id)},
                                 {QStringLiteral("isCaster"), QLatin1String(id) == QLatin1String("pippa")}});
    }
    party[1] = QJsonObject{{QStringLiteral("id"), QStringLiteral("lyra")}, {QStringLiteral("name"), QStringLiteral("lyra")},
                           {QStringLiteral("portraitId"), QStringLiteral("lyra")},
                           {QStringLiteral("isCaster"), true},
                           {QStringLiteral("hp"), 5}, {QStringLiteral("maxHp"), 90},
                           {QStringLiteral("mp"), 12}, {QStringLiteral("maxMp"), 60}};
    QTemporaryFile save;
    if (!save.open()) return false;
    save.write(QJsonDocument(QJsonObject{{QStringLiteral("party"), party}}).toJson());
    return save.flush() && engine->loadFromFile(save.fileName());
}

void TestMainWindow::idleHeadgearAndRingFitTheBody() {
    MainWindow w;
    auto* engine = w.engine();
    QVERIFY(loadWholeParty(engine));
    w.show();
    auto* portrait = w.findChild<PaperdollWidget*>();
    QVERIFY(portrait && portrait->isVisible());
    // The idle figure is about 565 units tall; its head is about 60 wide and a finger about 7.
    // Positions are measured from the middle of the portrait.
    const struct { const char* id; double widest, tallest; QRectF centerWithin; } gear[] = {
        {"moon_circlet", 64, 20, {-8, -270, 16, 40}},
        {"seraphic_circlet", 64, 28, {-8, -275, 16, 45}},
        {"steel_helm", 74, 90, {-8, -275, 16, 50}},
        {"snow_fur_hat", 80, 67, {-8, -285, 16, 40}},
        {"silver_ring", 9, 6, {76, 8, 24, 22}}
    };
    for (int member = 0; member < 4; ++member) {
        engine->setActivePartyIndex(member);
        const QImage bare = portrait->grab().toImage();
        const double unit = qMin((portrait->width() - 10) / 441.0, (portrait->height() - 4) / 630.0)
                            * bare.devicePixelRatio();
        for (const auto& piece : gear) {
            const QString id = QString::fromLatin1(piece.id);
            engine->addItem(id, 1);
            QVERIFY(engine->equipItem(id));
            const QImage worn = portrait->grab().toImage();
            QRect changed;
            for (int y = 0; y < bare.height(); ++y) {
                for (int x = 0; x < bare.width(); ++x) {
                    if (bare.pixel(x, y) != worn.pixel(x, y)) changed |= QRect(x, y, 1, 1);
                }
            }
            QVERIFY(!changed.isEmpty());
            // Allow one partly covered pixel on each side.
            QVERIFY2(changed.width() <= piece.widest * unit + 2,
                     qPrintable(QStringLiteral("member %1, %2: %3 px wide, unit %4")
                                    .arg(member).arg(id).arg(changed.width()).arg(unit)));
            QVERIFY2(changed.height() <= piece.tallest * unit + 2,
                     qPrintable(QStringLiteral("member %1, %2: %3 px tall, unit %4")
                                    .arg(member).arg(id).arg(changed.height()).arg(unit)));
            const QPointF center = (QRectF(changed).center() - QRectF(bare.rect()).center()) / unit;
            QVERIFY2(piece.centerWithin.contains(center),
                     qPrintable(QStringLiteral("member %1, %2 is at %3, %4")
                                    .arg(member).arg(id).arg(center.x()).arg(center.y())));
            if (id == QLatin1String("snow_fur_hat")) {
                // The brim curves around the forehead, which shows below its middle but not at the temples.
                const int x = changed.center().x(), y = changed.bottom() - qRound(3 * unit);
                QCOMPARE(worn.pixel(x, y), bare.pixel(x, y));
            }
            QVERIFY(engine->unequipSlot(engine->itemDb().value(id).slot));
        }
    }
}

void TestMainWindow::partyButtonsShowEveryMembersHealth() {
    MainWindow w;
    auto* engine = w.engine();
    QVERIFY(loadWholeParty(engine));
    w.show();
    QCOMPARE(engine->activePartyIndex(), 0);
    auto* lyra = w.findChild<QPushButton*>(QStringLiteral("partyMember1"));
    QVERIFY(lyra);
    auto* hp = lyra->findChild<QProgressBar*>(QStringLiteral("hpBar"));
    auto* mp = lyra->findChild<QProgressBar*>(QStringLiteral("mpBar"));
    QVERIFY(hp && hp->isVisible() && mp && mp->isVisible());
    QCOMPARE(hp->value(), 5);
    QCOMPARE(hp->maximum(), 90);
    QCOMPARE(mp->value(), 12);
    QCOMPARE(mp->maximum(), 60);
    QVERIFY(lyra->toolTip().contains(QStringLiteral("HP 5/90")));
    // The bars must not hide the button from the mouse: it needs clicks, hover and tooltips.
    QCOMPARE(w.childAt(hp->mapTo(&w, hp->rect().center())), lyra);
    QCOMPARE(w.childAt(mp->mapTo(&w, mp->rect().center())), lyra);
    QTest::mouseClick(w.windowHandle(), Qt::LeftButton, {}, hp->mapTo(&w, hp->rect().center()));
    QCOMPARE(engine->activePartyIndex(), 1);
}

void TestMainWindow::languageSelectorSwitchesLocaleAndCinematics() {
    MainWindow w;
    w.show();
    auto* combo = w.findChild<QComboBox*>(QStringLiteral("languageSelector"));
    QVERIFY(combo);
    QCOMPARE(combo->focusPolicy(), Qt::NoFocus);

    auto* tabs = w.findChild<QTabWidget*>();
    auto* combatBtn = w.findChild<QPushButton*>(QStringLiteral("combatToggle"));
    auto* weaponCombo = w.findChild<QComboBox*>(QStringLiteral("weaponChoice"));
    auto* shieldCombo = w.findChild<QComboBox*>(QStringLiteral("shieldChoice"));
    auto* askBtn = w.findChild<QPushButton*>(QStringLiteral("askKeywordBtn"));
    auto* endDlgBtn = w.findChild<QPushButton*>(QStringLiteral("endDialogueBtn"));
    auto* spellList = w.findChild<QListWidget*>(QStringLiteral("spellList"));
    QVERIFY(tabs && combatBtn && weaponCombo && shieldCombo && askBtn && endDlgBtn && spellList);

    const int enIdx = combo->findData(QStringLiteral("en"));
    QVERIFY(enIdx >= 0);
    combo->setCurrentIndex(enIdx);
    QCOMPARE(w.engine()->locale(), QStringLiteral("en"));
    QCOMPARE(w.engine()->currentZone().name, QStringLiteral("Harborwatch"));
    QVERIFY(w.windowTitle().contains(QStringLiteral("Chronicles of the Astral Blade")));
    QCOMPARE(tabs->tabText(StatusPanelWidget::Equipment), QStringLiteral("Party && Gear"));
    QCOMPARE(tabs->tabText(StatusPanelWidget::Spells), QStringLiteral("Spells"));
    QCOMPARE(tabs->tabText(StatusPanelWidget::Quests), QStringLiteral("Quests"));
    QCOMPARE(combatBtn->text(), QStringLiteral("[F] Combat: OFF"));
    QCOMPARE(shieldCombo->currentText(), QStringLiteral("Unequipped"));
    QCOMPARE(weaponCombo->currentText(), QStringLiteral("Practice Blade"));
    QCOMPARE(askBtn->text(), QStringLiteral("Ask"));
    QCOMPARE(endDlgBtn->text(), QStringLiteral("Leave"));
    QVERIFY(spellList->count() > 0 && spellList->item(0)->text().contains(QStringLiteral("Gale Blade")));
    bool foundNewEn = false;
    for (QPushButton* b : w.findChildren<QPushButton*>()) {
        if (b->text() == QStringLiteral("New")) foundNewEn = true;
    }
    QVERIFY(foundNewEn);

    w.showWelcomeIfInteractive(true);
    auto* dlg = w.findChild<QDialog*>(QStringLiteral("cinematicDialog"));
    QTRY_VERIFY(dlg && dlg->isVisible());
    QCOMPARE(dlg->windowTitle(), QStringLiteral("Prologue · Morning Mist at Harborwatch"));
    QTest::keyClick(dlg, Qt::Key_Escape);
    QTRY_VERIFY(!w.findChild<QDialog*>(QStringLiteral("cinematicDialog")));

    const int zhIdx = combo->findData(QStringLiteral("zh-Hant"));
    QVERIFY(zhIdx >= 0);
    combo->setCurrentIndex(zhIdx);
    QCOMPARE(w.engine()->locale(), QStringLiteral("zh-Hant"));
    QCOMPARE(w.engine()->currentZone().name, QStringLiteral("望港村"));
    QCOMPARE(tabs->tabText(StatusPanelWidget::Equipment), QStringLiteral("隊伍與裝備"));
    QCOMPARE(tabs->tabText(StatusPanelWidget::Spells), QStringLiteral("法術"));
    QCOMPARE(tabs->tabText(StatusPanelWidget::Quests), QStringLiteral("任務"));
    QCOMPARE(combatBtn->text(), QStringLiteral("[F] 戰鬥模式：關"));
    QCOMPARE(shieldCombo->currentText(), QStringLiteral("未裝備"));
    QCOMPARE(askBtn->text(), QStringLiteral("詢問"));
    QCOMPARE(endDlgBtn->text(), QStringLiteral("結束對話"));
    QVERIFY(spellList->count() > 0 && spellList->item(0)->text().contains(QStringLiteral("疾風刃")));
}

void TestMainWindow::snowTownEquipmentUpdatesPaperdoll() {
    MainWindow w;
    w.show();
    auto* engine = w.engine();
    auto* portrait = w.findChild<PaperdollWidget*>();
    QVERIFY(portrait && portrait->isVisible());
    QVERIFY(engine->unequipSlot(EquipSlot::Weapon));
    const QImage bare = portrait->grab().toImage();

    QVERIFY(!QPixmap(QStringLiteral(":/assets/portraits/equipment-ext.png")).isNull());
    for (const QString& id : { QStringLiteral("rowan"), QStringLiteral("lyra"),
                               QStringLiteral("seraphina"), QStringLiteral("pippa") }) {
        QVERIFY(!QPixmap(QStringLiteral(":/assets/portraits/battle-ext-%1.png").arg(id)).isNull());
    }

    const QStringList gear = {
        QStringLiteral("snow_broadsword"), QStringLiteral("syndicator_dagger"),
        QStringLiteral("silver_sword"), QStringLiteral("slasher_sword"),
        QStringLiteral("vance_rapier"), QStringLiteral("vance_buckler"),
        QStringLiteral("snow_buckler"), QStringLiteral("snow_fur_hat"),
        QStringLiteral("brass_helmet"), QStringLiteral("snow_leather_armor"),
        QStringLiteral("white_silk_robe"), QStringLiteral("moonborn_vestments"),
        QStringLiteral("crimson_duelist_coat"), QStringLiteral("druid_mantle"),
        QStringLiteral("ancient_coin"), QStringLiteral("lunar_jade_ring"),
        QStringLiteral("amber_leaf_ring")
    };
    QImage whiteSilkImg, moonbornImg, druidImg, chainmailImg, furHatImg, steelHelmImg, slasherImg, astralImg, silverImg, knightImg, brassImg;
    for (const QString& id : gear) {
        engine->addItem(id, 1);
        QVERIFY2(engine->equipItem(id), qPrintable(id));
        const QImage worn = portrait->grab().toImage();
        QVERIFY2(worn != bare, qPrintable(QStringLiteral("Paperdoll unchanged for ") + id));
        if (id == QStringLiteral("white_silk_robe")) whiteSilkImg = worn;
        if (id == QStringLiteral("moonborn_vestments")) moonbornImg = worn;
        if (id == QStringLiteral("druid_mantle")) druidImg = worn;
        if (id == QStringLiteral("snow_fur_hat")) furHatImg = worn;
        if (id == QStringLiteral("slasher_sword")) slasherImg = worn;
        if (id == QStringLiteral("silver_sword")) silverImg = worn;
        if (id == QStringLiteral("brass_helmet")) brassImg = worn;
        QVERIFY(engine->unequipSlot(engine->itemDb().value(id).slot));
    }
    engine->addItem(QStringLiteral("chainmail_hauberk"), 1);
    QVERIFY(engine->equipItem(QStringLiteral("chainmail_hauberk")));
    chainmailImg = portrait->grab().toImage();
    QVERIFY(engine->unequipSlot(EquipSlot::Armor));
    QVERIFY2(whiteSilkImg != chainmailImg, "white_silk_robe must look distinct from chainmail_hauberk");
    QVERIFY2(moonbornImg != chainmailImg && moonbornImg != whiteSilkImg, "moonborn_vestments must be distinct");
    QVERIFY2(druidImg != chainmailImg && druidImg != whiteSilkImg && druidImg != moonbornImg, "druid_mantle must be distinct");

    engine->addItem(QStringLiteral("steel_helm"), 1);
    QVERIFY(engine->equipItem(QStringLiteral("steel_helm")));
    steelHelmImg = portrait->grab().toImage();
    QVERIFY(engine->unequipSlot(EquipSlot::Helm));
    QVERIFY2(furHatImg != steelHelmImg, "snow_fur_hat must look distinct from steel_helm");
    QVERIFY2(brassImg != steelHelmImg, "brass_helmet must look distinct from steel_helm");

    engine->addItem(QStringLiteral("astral_greatsword"), 1);
    QVERIFY(engine->equipItem(QStringLiteral("astral_greatsword")));
    astralImg = portrait->grab().toImage();
    QVERIFY(engine->unequipSlot(EquipSlot::Weapon));
    QVERIFY2(slasherImg != astralImg, "slasher_sword must look distinct from astral_greatsword");

    engine->addItem(QStringLiteral("knight_longsword"), 1);
    QVERIFY(engine->equipItem(QStringLiteral("knight_longsword")));
    knightImg = portrait->grab().toImage();
    QVERIFY(engine->unequipSlot(EquipSlot::Weapon));
    QVERIFY2(silverImg != knightImg, "silver_sword must look distinct from knight_longsword");
}

void TestMainWindow::casterPaperdollShowsTwoHandedStaffAndDisablesShield() {
    MainWindow w;
    auto* engine = w.engine();
    QVERIFY(loadWholeParty(engine));
    w.show();
    auto* panel = w.findChild<StatusPanelWidget*>();
    panel->showTab(StatusPanelWidget::Equipment);
    auto* portrait = panel->findChild<PaperdollWidget*>();
    auto* shieldCombo = panel->findChild<QComboBox*>(QStringLiteral("shieldChoice"));
    auto* accessoryCombo = panel->findChild<QComboBox*>(QStringLiteral("accessoryChoice"));
    QVERIFY(portrait && shieldCombo && accessoryCombo);

    // Lyra is a spellcaster: shield disabled, rings enabled
    engine->setActivePartyIndex(1);
    QCoreApplication::processEvents();
    QVERIFY(!shieldCombo->isEnabled());
    QVERIFY(accessoryCombo->isEnabled());
    const QImage bare = portrait->grab().toImage();

    engine->addItem(QStringLiteral("moonlight_staff"), 1);
    QVERIFY(engine->equipItem(QStringLiteral("moonlight_staff")));
    const QImage moon = portrait->grab().toImage();
    QVERIFY(moon != bare);

    engine->addItem(QStringLiteral("verdant_staff"), 1);
    QVERIFY(engine->equipItem(QStringLiteral("verdant_staff")));
    const QImage verdant = portrait->grab().toImage();
    QVERIFY(verdant != moon);

    engine->addItem(QStringLiteral("astral_scepter"), 1);
    QVERIFY(engine->equipItem(QStringLiteral("astral_scepter")));
    const QImage astral = portrait->grab().toImage();
    QVERIFY(astral != verdant);
    QVERIFY(astral != moon);
}

void TestMainWindow::stavesPassThroughBothHands() {
    MainWindow w;
    auto* engine = w.engine();
    QVERIFY(loadWholeParty(engine));
    w.show();
    auto* portrait = w.findChild<PaperdollWidget*>();
    QVERIFY(portrait);
    QVERIFY(portrait->weaponGrip().handle.isNull());

    // How far a point is from the handle, and where along it, from 0 at the bottom to 1 at the top.
    auto distance = [](const QLineF& handle, const QPointF& at) {
        const QLineF normal = handle.normalVector().unitVector();
        return qAbs(QPointF::dotProduct(at - handle.p1(), normal.p2() - normal.p1()));
    };
    auto along = [](const QLineF& handle, const QPointF& at) {
        return QPointF::dotProduct(at - handle.p1(), handle.p2() - handle.p1()) / (handle.length() * handle.length());
    };
    const QStringList armors = { QString(), QStringLiteral("leather_brigandine"), QStringLiteral("chainmail_hauberk"),
                                 QStringLiteral("white_silk_robe"), QStringLiteral("moonborn_vestments"),
                                 QStringLiteral("crimson_duelist_coat"), QStringLiteral("druid_mantle") };
    int staves = 0, swords = 0;
    for (int member = 0; member < engine->party().size(); ++member) {
        engine->setActivePartyIndex(member);
        for (const QString& armor : armors) {
            if (!armor.isEmpty()) {
                engine->addItem(armor, 1);
                QVERIFY2(engine->equipItem(armor), qPrintable(armor));
            }
            for (const Item& item : engine->itemDb()) {
                if (item.type != ItemType::Weapon || item.isStaff != engine->party()[member].isCaster) continue;
                engine->addItem(item.id, 1);
                QVERIFY2(engine->equipItem(item.id), qPrintable(item.id));
                const auto grip = portrait->weaponGrip();
                const QString what = QStringLiteral("%1 %2 %3").arg(engine->party()[member].id, armor, item.id);
                QVERIFY2(!grip.handle.isNull(), qPrintable(what));
                const double fist = portrait->height() * 0.03;
                QVERIFY2(distance(grip.handle, grip.rightHand) < fist, qPrintable(what));
                if (item.isStaff) {
                    ++staves;
                    const double lower = along(grip.handle, grip.leftHand), upper = along(grip.handle, grip.rightHand);
                    QVERIFY2(distance(grip.handle, grip.leftHand) < fist, qPrintable(what));
                    QVERIFY2(lower > 0.15 && upper > lower && upper < 0.85, qPrintable(what));
                } else {
                    ++swords;
                    QVERIFY2(distance(grip.handle, grip.leftHand) > 2 * fist, qPrintable(what));
                }
            }
            QVERIFY(engine->unequipSlot(EquipSlot::Weapon));
        }
        QVERIFY(engine->unequipSlot(EquipSlot::Armor));
    }
    QVERIFY(staves > 0 && swords > 0);
}

void TestMainWindow::headgearIsCenteredAndFullyVisible() {
    MainWindow w;
    auto* engine = w.engine();
    QVERIFY(loadWholeParty(engine));
    w.show();
    auto* portrait = w.findChild<PaperdollWidget*>();
    QVERIFY(portrait);
    QVERIFY(portrait->headgear().picture.isNull());
    int worn = 0;
    for (int member = 0; member < engine->party().size(); ++member) {
        engine->setActivePartyIndex(member);
        for (const QString& armor : { QString(), QStringLiteral("chainmail_hauberk"), QStringLiteral("druid_mantle") }) {
            if (!armor.isEmpty()) {
                engine->addItem(armor, 1);
                QVERIFY(engine->equipItem(armor));
            }
            for (const Item& item : engine->itemDb()) {
                if (item.type != ItemType::Helm) continue;
                engine->addItem(item.id, 1);
                QVERIFY2(engine->equipItem(item.id), qPrintable(item.id));
                const auto gear = portrait->headgear();
                const QString what = QStringLiteral("member %1 %2 %3").arg(member).arg(armor, item.id);
                QVERIFY2(!gear.picture.isNull(), qPrintable(what));
                QVERIFY2(QRectF(portrait->rect()).contains(gear.picture), qPrintable(what));
                // The plume of the brass helmet sticks out on the right, so its opening is left of the middle.
                const double middle = item.id == QLatin1String("brass_helmet") ? 0.45 : 0.5;
                const double face = (gear.forehead.x() - gear.picture.left()) / gear.picture.width();
                QVERIFY2(qAbs(face - middle) < 0.02, qPrintable(what));
                ++worn;
            }
            QVERIFY(engine->unequipSlot(EquipSlot::Helm));
        }
        QVERIFY(engine->unequipSlot(EquipSlot::Armor));
    }
    QVERIFY(worn > 0);
}

void TestMainWindow::unusableGearIsListedButDisabled() {
    MainWindow w;
    auto* engine = w.engine();
    QVERIFY(loadWholeParty(engine));
    auto* combo = w.findChild<QComboBox*>(QStringLiteral("weaponChoice"));
    QVERIFY(combo);
    const QString scepter = QStringLiteral("astral_scepter");
    engine->setActivePartyIndex(1);
    engine->addItem(scepter, 1);
    engine->addItem(QStringLiteral("iron_blade"), 1);
    engine->setActivePartyIndex(0);
    auto enabled = [combo](const QString& id) {
        return bool(combo->model()->flags(combo->model()->index(combo->findData(id), 0)) & Qt::ItemIsEnabled);
    };
    // Rowan sees the staff he cannot use, and Lyra can choose it.
    QVERIFY(combo->findData(scepter) >= 0);
    QVERIFY(!enabled(scepter));
    QVERIFY(enabled(QStringLiteral("iron_blade")));
    QVERIFY(!combo->itemData(combo->findData(scepter), Qt::ToolTipRole).toString().isEmpty());
    engine->setActivePartyIndex(1);
    QVERIFY(enabled(scepter));
    QVERIFY(!enabled(QStringLiteral("iron_blade")));
}

QTEST_MAIN(TestMainWindow)
#include "tst_mainwindow.moc"
