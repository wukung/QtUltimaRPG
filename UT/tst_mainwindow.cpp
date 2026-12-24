#include <QtTest>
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

private:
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

QTEST_MAIN(TestMainWindow)
#include "tst_mainwindow.moc"
