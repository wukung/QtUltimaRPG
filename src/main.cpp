#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QTimer>
#include "MainWindow.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("QtUltimaRPG"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Chronicles of the Astral Blade — Qt 6 Ultima VI RPG"));
    parser.addHelpOption();
    QCommandLineOption shotOpt(QStringLiteral("screenshot"), QStringLiteral("Render gameplay window to PNG and exit."), QStringLiteral("path"));
    QCommandLineOption shotDlgOpt(QStringLiteral("screenshot-dialogue"), QStringLiteral("Open NPC dialogue, render window to PNG and exit."), QStringLiteral("path"));
    parser.addOption(shotOpt);
    parser.addOption(shotDlgOpt);
    parser.process(app);

    MainWindow win;
    win.show();

    const bool hasShot = parser.isSet(shotOpt);
    const bool hasShotDlg = parser.isSet(shotDlgOpt);
    if (hasShot || hasShotDlg) {
        const QString outPath = hasShotDlg ? parser.value(shotDlgOpt) : parser.value(shotOpt);
        if (hasShotDlg) {
            win.engine()->addItem(QStringLiteral("dragonfire_ale"), 1);
            win.engine()->talkToNpc(QStringLiteral("aldous"));
            win.engine()->submitDialogueKeyword(QStringLiteral("麥酒"));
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
