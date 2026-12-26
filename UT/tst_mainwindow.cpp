#include <QtTest>
#include <QDialog>
#include <QMessageBox>
#include <QStandardPaths>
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

private:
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
    w.findChild<StatusPanelWidget*>()->showTab(2);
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
    w.findChild<StatusPanelWidget*>()->showTab(2);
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

QTEST_MAIN(TestMainWindow)
#include "tst_mainwindow.moc"
