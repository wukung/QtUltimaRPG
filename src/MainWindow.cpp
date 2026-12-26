#include "MainWindow.h"
#include <QDialog>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QSplitter>
#include <QVBoxLayout>
#include <cmath>

static void initCinematicResources() { Q_INIT_RESOURCE(cinematics); }

namespace {

class CinematicArt final : public QWidget {
public:
    CinematicArt(const QPixmap& art, QWidget* parent) : QWidget(parent), m_art(art) {
        setAccessibleName(QStringLiteral("劇情插畫"));
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        const QSize fitted = m_art.size().scaled(size(), Qt::KeepAspectRatio);
        const QRect target(QPoint((width() - fitted.width()) / 2, (height() - fitted.height()) / 2), fitted);
        painter.drawPixmap(target, m_art);
    }

private:
    QPixmap m_art;
};

} // namespace

CelestialSundialWidget::CelestialSundialWidget(GameEngine* engine, QWidget* parent)
    : QWidget(parent), m_engine(engine) {
    setFixedSize(54, 54);
}

void CelestialSundialWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    double dl = m_engine ? m_engine->daylightFactor() : 0.8;
    int mins = m_engine ? (m_engine->gameMinutes() % 1440) : 510;
    double angle = (mins / 1440.0) * 2.0 * M_PI - M_PI / 2.0;

    // Outer engraved brass armillary ring
    p.setBrush(QColor(18, 22, 38));
    p.setPen(QPen(QColor(218, 174, 76), 2.8));
    p.drawEllipse(QRectF(2.5, 2.5, 49, 49));
    p.setPen(QPen(QColor(108, 76, 28), 1.0));
    p.drawEllipse(QRectF(5.5, 5.5, 43, 43));

    // Smooth sky hemisphere gradient
    QLinearGradient sky(27, 6, 27, 27);
    sky.setColorAt(0.0, QColor(static_cast<int>(16 + dl * 48), static_cast<int>(28 + dl * 92), static_cast<int>(58 + dl * 124)));
    sky.setColorAt(1.0, QColor(static_cast<int>(38 + dl * 96), static_cast<int>(52 + dl * 110), static_cast<int>(82 + dl * 118)));
    p.setBrush(sky);
    p.setPen(Qt::NoPen);
    p.drawChord(QRectF(5.5, 5.5, 43, 43), 0, 180 * 16);

    // Subtle stars at night
    if (dl < 0.65) {
        p.setBrush(QColor(248, 244, 224, static_cast<int>((0.65 - dl) * 340)));
        p.drawEllipse(QPointF(18, 15), 1.0, 1.0);
        p.drawEllipse(QPointF(34, 13), 1.0, 1.0);
        p.drawEllipse(QPointF(26, 10), 0.9, 0.9);
    }

    // Distant mountain horizon silhouette
    p.setBrush(QColor(28, 34, 42));
    QPolygonF mtn;
    mtn << QPointF(6, 27) << QPointF(16, 20) << QPointF(24, 25) << QPointF(34, 19) << QPointF(48, 27);
    p.drawPolygon(mtn);

    // Sun & Twin Moons
    double cx = 27.0, cy = 27.0, r = 15.0;
    QPointF sunPos(cx + std::cos(angle) * r, cy + std::sin(angle) * r);
    QRadialGradient sunGlow(sunPos, 8.0);
    sunGlow.setColorAt(0.0, QColor(255, 242, 168, 255));
    sunGlow.setColorAt(0.5, QColor(255, 204, 72, 140));
    sunGlow.setColorAt(1.0, QColor(255, 180, 42, 0));
    p.setBrush(sunGlow);
    p.drawEllipse(sunPos, 8.0, 8.0);
    p.setBrush(QColor(255, 228, 104));
    p.drawEllipse(sunPos, 4.2, 4.2);

    p.setBrush(QColor(226, 240, 255));
    p.drawEllipse(QPointF(cx + std::cos(angle + M_PI) * r, cy + std::sin(angle + M_PI) * r), 3.2, 3.2);
    p.setBrush(QColor(122, 238, 218));
    p.drawEllipse(QPointF(cx + std::cos(angle + 2.2) * (r - 2.2), cy + std::sin(angle + 2.2) * (r - 2.2)), 2.4, 2.4);

    // Engraved brass horizon bar
    p.setPen(QPen(QColor(214, 168, 72), 2.2));
    p.drawLine(4, 27, 50, 27);
}

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("《星劍奇譚：妖靈血脈》 — Qt 6 Ultima VI RPG"));
    resize(1220, 760);
    setFocusPolicy(Qt::StrongFocus);

    m_atlas = new TileAtlas();
    m_engine = new GameEngine(this);

    setStyleSheet(QStringLiteral(
        "QMainWindow { background:#1a1008; }"
        "QTabWidget::pane { border:2px solid #c49434; background:#f0e0b0; }"
        "QTabBar::tab { background:#3a2410; color:#f0d8a0; padding:5px 12px; border:1px solid #8a6020; margin-right:2px; font-weight:bold; }"
        "QTabBar::tab:selected { background:#6a4418; color:#ffe8b0; border-bottom-color:#f0e0b0; }"
        "QListWidget { background:#f6ead0; color:#2b1b0e; border:1px solid #8a6020; font-size:11.5px; }"
        "QPushButton { font-family:'PingFang TC',sans-serif; }"
    ));

    auto* central = new QWidget(this);
    auto* mainLayout = new QVBoxLayout(central);
    mainLayout->setContentsMargins(8, 8, 8, 8);
    mainLayout->setSpacing(6);

    // Top Celestial Bar
    auto* topBar = new QWidget(central);
    topBar->setObjectName(QStringLiteral("topBar"));
    topBar->setFixedHeight(62);
    topBar->setStyleSheet(QStringLiteral("QWidget#topBar { background:#2a1c0c; border:2px solid #c49434; }"));
    auto* topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(10, 4, 10, 4);
    topLayout->setSpacing(12);

    m_sundial = new CelestialSundialWidget(m_engine, topBar);
    topLayout->addWidget(m_sundial);

    auto* titleCol = new QVBoxLayout();
    titleCol->setSpacing(1);
    m_zoneLabel = new QLabel();
    m_zoneLabel->setStyleSheet(QStringLiteral("color:#fae5b4; font-size:15px; font-weight:bold; border:none;"));
    titleCol->addWidget(m_zoneLabel);
    m_statsLabel = new QLabel();
    m_statsLabel->setStyleSheet(QStringLiteral("color:#d5b988; font-size:11.5px; border:none;"));
    titleCol->addWidget(m_statsLabel);
    topLayout->addLayout(titleCol, 1);

    auto makeTopBtn = [&](const QString& label) {
        auto* btn = new QPushButton(label);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setStyleSheet(QStringLiteral(
            "QPushButton { background:#45311f; border:1px solid #b5883a; color:#f7e2b2; padding:5px 12px; border-radius:3px; font-size:12px; }"
            "QPushButton:hover { background:#5c422a; }"
        ));
        return btn;
    };
    auto* btnNew = makeTopBtn(QStringLiteral("新遊戲"));
    auto* btnSave = makeTopBtn(QStringLiteral("存檔"));
    auto* btnLoad = makeTopBtn(QStringLiteral("讀檔"));
    auto* btnHelp = makeTopBtn(QStringLiteral("說明"));
    topLayout->addWidget(btnNew);
    topLayout->addWidget(btnSave);
    topLayout->addWidget(btnLoad);
    topLayout->addWidget(btnHelp);
    mainLayout->addWidget(topBar);

    // Main Split Pane (Left 62% Viewport / Right 38% UI stack)
    auto* bodyLayout = new QHBoxLayout();
    bodyLayout->setSpacing(8);

    auto* leftCol = new QVBoxLayout();
    leftCol->setSpacing(4);
    m_viewport = new MapViewportWidget(m_engine, m_atlas, central);
    leftCol->addWidget(m_viewport, 1);

    m_hoverLabel = new QLabel(QStringLiteral("滑鼠移動檢視地塊 · 左鍵行走/互動 · 右鍵觀察"));
    m_hoverLabel->setFixedHeight(22);
    m_hoverLabel->setStyleSheet(QStringLiteral("color:#dec492; background:#241b13; border:1px solid #6b4e27; padding:0 8px; font-size:11.5px;"));
    leftCol->addWidget(m_hoverLabel);
    bodyLayout->addLayout(leftCol, 62);

    auto* rightCol = new QVBoxLayout();
    rightCol->setSpacing(6);

    m_statusPanel = new StatusPanelWidget(m_engine, m_atlas, central);
    rightCol->addWidget(m_statusPanel, 5);

    auto* cmdFrame = new QWidget(central);
    cmdFrame->setObjectName(QStringLiteral("cmdFrame"));
    cmdFrame->setStyleSheet(QStringLiteral("QWidget#cmdFrame { background:#2a1f16; border:2px solid #9c7435; border-radius:4px; }"));
    auto* cmdLayout = new QVBoxLayout(cmdFrame);
    cmdLayout->setContentsMargins(2, 2, 2, 2);
    m_commandBar = new CommandBarWidget(m_engine, m_atlas, cmdFrame);
    cmdLayout->addWidget(m_commandBar);
    rightCol->addWidget(cmdFrame, 0);

    auto* logFrame = new QWidget(central);
    logFrame->setObjectName(QStringLiteral("logFrame"));
    logFrame->setStyleSheet(QStringLiteral("QWidget#logFrame { background:#eddcb7; border:2px solid #9c7435; border-radius:4px; }"));
    auto* logLayout = new QVBoxLayout(logFrame);
    logLayout->setContentsMargins(2, 2, 2, 2);
    m_scrollLog = new ScrollLogWidget(m_engine, m_atlas, logFrame);
    logLayout->addWidget(m_scrollLog);
    rightCol->addWidget(logFrame, 2);

    bodyLayout->addLayout(rightCol, 38);
    mainLayout->addLayout(bodyLayout, 1);
    setCentralWidget(central);

    // Wiring
    connect(m_engine, &GameEngine::stateChanged, this, &MainWindow::refreshHeader);
    connect(m_engine, &GameEngine::zoneChanged, this, &MainWindow::refreshHeader);
    connect(m_engine, &GameEngine::victoryAchieved, this, &MainWindow::onVictory);
    // Queued: the signal is emitted in the middle of the monsters' turn, and the dialog may load a save,
    // which replaces the zone (and its monsters) that the engine is still iterating over.
    connect(m_engine, &GameEngine::partyDefeated, this, &MainWindow::onPartyDefeated, Qt::QueuedConnection);

    connect(m_viewport, &MapViewportWidget::tileHovered, this, [this](const QString& desc) {
        m_hoverLabel->setText(desc.isEmpty()
            ? QStringLiteral("滑鼠移動檢視地塊 · 左鍵行走/互動 · 右鍵觀察")
            : QStringLiteral("目標：%1").arg(desc));
    });

    connect(m_commandBar, &CommandBarWidget::openInventoryRequested, this, [this]() { m_statusPanel->showTab(StatusPanelWidget::Equipment); });
    connect(m_commandBar, &CommandBarWidget::openSpellsRequested, this, [this]() { m_statusPanel->showTab(StatusPanelWidget::Spells); });
    connect(m_commandBar, &CommandBarWidget::openJournalRequested, this, [this]() { m_statusPanel->showTab(StatusPanelWidget::Quests); });
    connect(m_commandBar, &CommandBarWidget::saveRequested, this, &MainWindow::onSaveGame);
    connect(m_scrollLog, &ScrollLogWidget::escapeFromInput, this, [this]() { setFocus(); });

    connect(btnNew, &QPushButton::clicked, this, &MainWindow::onNewGame);
    connect(btnSave, &QPushButton::clicked, this, &MainWindow::onSaveGame);
    connect(btnLoad, &QPushButton::clicked, this, &MainWindow::onLoadGame);
    connect(btnHelp, &QPushButton::clicked, this, &MainWindow::onShowHelp);

    refreshHeader();
    m_scrollLog->appendLog(QStringLiteral("<span style='color:#7a2a1e;'>═══ 《星劍奇譚：妖靈血脈》 ═══</span>"));
    m_scrollLog->appendLog(QStringLiteral("<span style='color:#2d1d10;'>海風拂過望港村的鹽燈旅店。瑪塔姨媽昨夜突染寒疾，旅店北牆旁藏著一壺「龍焰麥酒」，廣場上的醉劍聖奧爾多斯正嗜酒如命……</span>"));
    m_scrollLog->appendLog(QStringLiteral("<span style='color:#4c3e2a;'>提示：以 WASD / 方向鍵移動，滑鼠左鍵互動或點擊 NPC，右鍵直接觀察。</span>"));
}

void MainWindow::showCinematic(const QString& title, const QString& imagePath,
                               const QString& caption, const QString& continueText) {
    initCinematicResources();
    auto* dialog = new QDialog(this);
    dialog->setObjectName(QStringLiteral("cinematicDialog"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(title);
    dialog->setStyleSheet(QStringLiteral(
        "QDialog#cinematicDialog { background: #151210; }"
        "QLabel { color: #f0dfc1; }"
        "QPushButton { color: #fae5ba; background: #302115; border: 1px solid #b28b51;"
        " border-radius: 3px; padding: 7px 22px; }"
        "QPushButton:hover, QPushButton:focus { background: #503720; }"));

    auto* layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(16, 14, 16, 16);
    layout->setSpacing(10);
    const QPixmap art(imagePath);
    if (!art.isNull()) {
        layout->addWidget(new CinematicArt(art, dialog), 1);
    }
    auto* heading = new QLabel(title, dialog);
    heading->setAlignment(Qt::AlignCenter);
    QFont headingFont = heading->font();
    headingFont.setBold(true);
    headingFont.setPointSize(headingFont.pointSize() + 4);
    heading->setFont(headingFont);
    layout->addWidget(heading);

    auto* narration = new QLabel(caption, dialog);
    narration->setTextFormat(Qt::PlainText);
    narration->setWordWrap(true);
    narration->setAlignment(Qt::AlignCenter);
    layout->addWidget(narration);

    auto* button = new QPushButton(continueText, dialog);
    button->setDefault(true);
    layout->addWidget(button, 0, Qt::AlignHCenter);
    connect(button, &QPushButton::clicked, dialog, &QDialog::accept);
    connect(dialog, &QDialog::finished, this, [this]() { setFocus(); });

    const QSize available = screen()->availableGeometry().size();
    const int width = qMin(1000, available.width() * 9 / 10);
    dialog->resize(width, qMin(width * 9 / 16 + 125, available.height() * 9 / 10));
    dialog->open();
    button->setFocus();
}

void MainWindow::showWelcomeIfInteractive(bool showModal) {
    if (!showModal) return;
    showCinematic(
        QStringLiteral("序章 · 望港村的晨霧"),
        QStringLiteral(":/assets/cinematics/opening.jpg"),
        QStringLiteral(
            "瑪塔姨媽一夜之間染上寒疾。羅溫守在鹽燈旅店的床邊，望見遠處的霧紗聖島。"
            "據說島上的晨星靈藥能救她，而往南走到碼頭，就能搭上前往聖島的渡輪。"),
        QStringLiteral("踏上旅程"));
}

void MainWindow::refreshHeader() {
    if (!m_engine) return;
    const MapZone& z = m_engine->currentZone();
    m_zoneLabel->setText(QStringLiteral("%1  —  %2").arg(z.name, z.subtitle));
    m_statsLabel->setText(QStringLiteral("%1 · 金幣 %2 G · 火把 %3 回合 · 隊員 %4 人")
                              .arg(m_engine->timeOfDayString())
                              .arg(m_engine->gold())
                              .arg(m_engine->torchTurns())
                              .arg(m_engine->party().size()));
    m_sundial->update();
}

void MainWindow::keyPressEvent(QKeyEvent* event) {
    if (m_scrollLog && m_scrollLog->isInputFocused()) {
        QMainWindow::keyPressEvent(event);
        return;
    }

    switch (event->key()) {
    case Qt::Key_W:
    case Qt::Key_Up:
        m_engine->movePlayer(Direction::North);
        break;
    case Qt::Key_S:
    case Qt::Key_Down:
        m_engine->movePlayer(Direction::South);
        break;
    case Qt::Key_A:
    case Qt::Key_Left:
        m_engine->movePlayer(Direction::West);
        break;
    case Qt::Key_D:
    case Qt::Key_Right:
        m_engine->movePlayer(Direction::East);
        break;
    case Qt::Key_1:
    case Qt::Key_K:
        m_engine->setCommandMode(CommandMode::AttackTarget);
        break;
    case Qt::Key_2:
    case Qt::Key_C:
        m_engine->setCommandMode(CommandMode::CastTarget);
        m_statusPanel->showTab(StatusPanelWidget::Spells);
        break;
    case Qt::Key_3:
    case Qt::Key_T:
        m_engine->setCommandMode(CommandMode::TalkTarget);
        break;
    case Qt::Key_4:
    case Qt::Key_L:
        m_engine->setCommandMode(CommandMode::LookTarget);
        break;
    case Qt::Key_5:
    case Qt::Key_G:
        m_engine->setCommandMode(CommandMode::GetTarget);
        break;
    case Qt::Key_6:
    case Qt::Key_U:
    case Qt::Key_E:
        m_engine->setCommandMode(CommandMode::UseTarget);
        break;
    case Qt::Key_7:
    case Qt::Key_I:
        m_statusPanel->showTab(StatusPanelWidget::Equipment);
        break;
    case Qt::Key_8:
    case Qt::Key_R:
        m_engine->restParty();
        break;
    case Qt::Key_9:
    case Qt::Key_F5:
        onSaveGame();
        break;
    case Qt::Key_0:
    case Qt::Key_J:
        m_statusPanel->showTab(StatusPanelWidget::Quests);
        break;
    case Qt::Key_F:
        m_engine->toggleCombatMode();
        break;
    case Qt::Key_Tab:
        m_engine->cycleActivePartyMember();
        break;
    case Qt::Key_Escape:
        m_engine->setCommandMode(CommandMode::Explore);
        if (m_engine->isInDialogue()) m_engine->endDialogue();
        break;
    default:
        QMainWindow::keyPressEvent(event);
        return;
    }
    m_viewport->update();
}

void MainWindow::onNewGame() {
    auto res = QMessageBox::question(this, QStringLiteral("新遊戲"),
                                     QStringLiteral("確定要重新開始新的冒險嗎？未儲存的進度將會遺失。"));
    if (res == QMessageBox::Yes) {
        m_scrollLog->clearLog();
        m_engine->newGame();
        showWelcomeIfInteractive(true);
    }
}

void MainWindow::onSaveGame() {
    QString path = GameEngine::defaultSavePath();
    if (m_engine->saveToFile(path)) {
        m_scrollLog->appendLog(QStringLiteral("<span style='color:#2f6b48;'>✓ 進度已儲存至：%1</span>").arg(path));
    } else {
        QMessageBox::warning(this, QStringLiteral("存檔失敗"), QStringLiteral("無法寫入存檔檔案。"));
    }
    setFocus();
}

bool MainWindow::onLoadGame() {
    QString path = GameEngine::defaultSavePath();
    const bool loaded = m_engine->loadFromFile(path);
    if (loaded) {
        m_statusPanel->refresh();
        m_viewport->update();
    } else {
        QMessageBox::information(this, QStringLiteral("讀取存檔"), QStringLiteral("尚未找到存檔檔案：%1").arg(path));
    }
    setFocus();
    return loaded;
}

void MainWindow::onShowHelp() {
    QMessageBox::information(this, QStringLiteral("操作說明"),
        QStringLiteral(
            "<b>移動與互動</b><br/>"
            "• W/A/S/D 或 方向鍵：移動（撞門自動開門；戰鬥模式下撞敵直接攻擊）<br/>"
            "• 滑鼠左鍵：依目前動詞操作（自由模式下自動行走／互動）<br/>"
            "• 滑鼠右鍵：觀察任意地塊、物件、NPC 或怪物<br/><br/>"
            "<b>十動詞指令快捷鍵</b><br/>"
            "1/K 攻擊 · 2/C 施法 · 3/T 交談 · 4/L 觀察 · 5/G 拾取<br/>"
            "6/U/E 互動 · 7/I 裝備背包 · 8/R 紮營休息 · 9/F5 存檔 · 0/J 任務日誌<br/>"
            "F 切換戰鬥模式 · Tab 輪換操控隊員 · Esc 取消目標／退出對話框"
        ));
    setFocus();
}

void MainWindow::onVictory() {
    showCinematic(
        QStringLiteral("尾聲 · 雙月重輝"),
        QStringLiteral(":/assets/cinematics/ending.jpg"),
        QStringLiteral(
            "大審判官馬拉科爾的蝕月陰謀破滅，深淵海獸沉回黑海。"
            "羅溫、萊拉、瑟拉菲娜與皮帕並肩望向重現的雙月，艾瑟蘭迎來了久候的黎明。"),
        QStringLiteral("返回遊戲"));
}

void MainWindow::onPartyDefeated() {
    if (!m_engine->isPartyDefeated()) return;
    auto res = QMessageBox::question(this, QStringLiteral("隊伍力竭"),
                                     QStringLiteral("全隊皆已昏迷。要在望港村的鹽燈旅店甦醒（損失一半金幣）嗎？\n選擇「否」將讀取存檔；若沒有可用的存檔，仍會在旅店甦醒。"));
    if (res == QMessageBox::Yes) {
        m_engine->reviveAtInn();
    } else if (!onLoadGame()) {
        // Without a usable save, the inn is the only way to go on.
        m_engine->reviveAtInn();
    }
}
