#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QTimer>
#include "MainWindow.h"
#include "StatusPanelWidget.h"
#include "WorldData.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("QtUltimaRPG"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Chronicles of the Astral Blade — Qt 6 Ultima VI RPG"));
    parser.addHelpOption();
    QCommandLineOption dataDirOpt(QStringLiteral("data-dir"), QStringLiteral("Override external data directory containing maps/, story/, locales/."), QStringLiteral("path"));
    QCommandLineOption langOpt(QStringLiteral("lang"), QStringLiteral("Initial UI/dialogue locale code (e.g. zh-Hant, en)."), QStringLiteral("locale"));
    QCommandLineOption shotOpt(QStringLiteral("screenshot"), QStringLiteral("Render gameplay window to PNG and exit."), QStringLiteral("path"));
    QCommandLineOption shotDlgOpt(QStringLiteral("screenshot-dialogue"), QStringLiteral("Open NPC dialogue, render window to PNG and exit."), QStringLiteral("path"));
    QCommandLineOption shotEqOpt(QStringLiteral("screenshot-equip"), QStringLiteral("Open equipment paperdoll tab, render window to PNG and exit."), QStringLiteral("path"));
    parser.addOption(dataDirOpt);
    parser.addOption(langOpt);
    parser.addOption(shotOpt);
    parser.addOption(shotDlgOpt);
    parser.addOption(shotEqOpt);
    parser.process(app);

    if (parser.isSet(dataDirOpt)) WorldData::setDataRoot(parser.value(dataDirOpt));
    if (parser.isSet(langOpt)) WorldData::setDefaultLocale(parser.value(langOpt));

    if (parser.isSet(dataDirOpt)) WorldData::reportDataProblems();

    MainWindow win;
    win.show();

    const bool hasShot = parser.isSet(shotOpt);
    const bool hasShotDlg = parser.isSet(shotDlgOpt);
    const bool hasShotEq = parser.isSet(shotEqOpt);
    if (hasShot || hasShotDlg || hasShotEq) {
        const QString outPath = hasShotEq ? parser.value(shotEqOpt)
                              : (hasShotDlg ? parser.value(shotDlgOpt) : parser.value(shotOpt));
        if (hasShotDlg) {
            win.engine()->addItem(QStringLiteral("dragonfire_ale"), 1);
            win.engine()->talkToNpc(QStringLiteral("aldous"));
            win.engine()->submitDialogueKeyword(QStringLiteral("ale"));
        } else if (hasShotEq) {
            win.engine()->addItem(QStringLiteral("iron_shield"), 1);
            win.engine()->addItem(QStringLiteral("steel_helm"), 1);
            win.engine()->equipItem(QStringLiteral("iron_shield"));
            win.engine()->equipItem(QStringLiteral("steel_helm"));
            if (auto* sp = win.findChild<StatusPanelWidget*>()) sp->showTab(StatusPanelWidget::Equipment);
        }
        QTimer::singleShot(250, &win, [&win, &app, outPath]() {
            win.grab().save(outPath);
            app.quit();
        });
    } else {
        win.showWelcomeIfInteractive(true);
    }

    return app.exec();
}
