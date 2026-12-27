#ifndef STORYDATA_H
#define STORYDATA_H

#include "GameTypes.h"
#include <QColor>
#include <QMap>
#include <QPoint>
#include <QString>
#include <QStringList>
#include <QVector>

struct CinematicSpec {
    QString id;
    QString imagePath;
    QString title;
    QString caption;
    QString continueText;
};

struct RecruitSpec {
    QString id;
    QString flag;
    QString completeQuest;
    QString hideNpcZone;
    QString hideNpcId;
    bool fullHealParty = false;
    QString floatingKey;
    QColor floatingColor = QColor(126, 226, 255);
    QString logKey;
    QString logColor = QStringLiteral("#25537a");
    Character templateChar;
};

struct CampaignStart {
    QString zoneId = QStringLiteral("harborwatch");
    int x = 13;
    int y = 7;
    Direction facing = Direction::South;
    int gold = 120;
    int gameMinutes = 8 * 60 + 30;
    int torchTurns = 25;
    SpellId selectedSpell = SpellId::GaleStep;
    QMap<QString, int> inventory;
    QString reviveZoneId = QStringLiteral("harborwatch");
    int reviveX = 6;
    int reviveY = 4;
};

struct StoryAction {
    QString type; // removeItem, addItem, setFlag, completeQuest, learnSpell, recruit,
                  // spawnMonster, spawnMonsterAtNpc, moveNpcBesideTile, fullHealParty,
                  // setCombatMode, floating, log, endDialogue
    QString targetId;
    QString zoneId;
    QString onceFlag;
    QString spriteId;
    QString npcState;
    QString textKey;
    QString color;
    int qty = 1;
    int partyIndex = 0;
    bool selectSpell = false;
    bool hideNpc = false;
    bool enabled = true;
    QVector<QPoint> offsets;
};

struct DialogueEventBranch {
    QString requireFlag;
    QString forbidFlag;
    QString requireItem;
    QVector<StoryAction> actions;
    QString replyKey;
    QString logColor;
    bool endDialogue = false;
};

struct DialogueEventRule {
    QString trigger;
    QString topic;
    QVector<DialogueEventBranch> branches;
};

struct BossDefeatRule {
    QString bossTag;
    QVector<StoryAction> actions;
};

struct PuzzleRule {
    QString id;
    TileType offTile = TileType::LeverOff;
    TileType onTile = TileType::LeverOn;
    TileType replaceTile = TileType::PortcullisClosed;
    TileType withTile = TileType::PortcullisOpen;
    QString setFlag;
    QString logDoneKey;
    QString logDoneColor = QStringLiteral("#2f6b48");
    QString logStepKey;
    QString logStepColor = QStringLiteral("#25537a");
    QString logAlreadyKey;
    QString logAlreadyColor = QStringLiteral("#5b4631");
    QString floatingKey;
    QColor floatingColor = QColor(120, 236, 158);
    QColor fxColor;
};

struct VictoryRule {
    QStringList requiredFlags;
    QString completeQuest;
    QString logKey;
    QString logColor = QStringLiteral("#875d12");
};

struct NpcStateHook {
    QString requiredFlag;
    QString zoneId;
    QString npcId;
    QString spriteId;
    QString npcState;
    QVector<QPoint> besideOffsets;
};

struct ZoneEnterRule {
    QString zoneId;
    QString forbidFlag;
    QString requireFlag;
    QVector<StoryAction> actions;
};

struct OpeningLogLine {
    QString text;
    QString color;
};

struct StoryData {
    CampaignStart start;
    QMap<QString, CinematicSpec> cinematics;
    QMap<QString, RecruitSpec> recruits;
    QMap<QString, Monster> spawnedMonsters;
    QVector<DialogueEventRule> dialogueEvents;
    QVector<BossDefeatRule> bossDefeatEvents;
    QVector<PuzzleRule> puzzles;
    VictoryRule victory;
    QVector<NpcStateHook> stateHooks;
    QVector<ZoneEnterRule> zoneEnterEvents;
    QMap<QString, QString> messages;
    QMap<QString, QString> uiStrings;
    QMap<QString, QString> systemStrings;
    QMap<TileType, QString> tileNames;
    QVector<OpeningLogLine> openingLogLines;
    QString defaultFarewell;
    QString unknownTopicTemplate;

    QString message(const QString& key, const QString& fallback = QString()) const {
        return messages.value(key, fallback);
    }

    QString ui(const QString& key, const QString& fallback = QString()) const {
        return uiStrings.value(key, fallback.isEmpty() ? key : fallback);
    }

    QString sys(const QString& key, const QString& fallback = QString()) const {
        return systemStrings.value(key, fallback.isEmpty() ? key : fallback);
    }

    QString tileName(TileType t) const {
        return tileNames.value(t, tileDisplayName(t));
    }
};

#endif // STORYDATA_H
