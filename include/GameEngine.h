#ifndef GAMEENGINE_H
#define GAMEENGINE_H

#include "GameTypes.h"
#include "StoryData.h"
#include <QMap>
#include <QObject>
#include <QSet>
#include <QString>
#include <QVector>

class GameEngine : public QObject {
    Q_OBJECT
public:
    explicit GameEngine(QObject* parent = nullptr);

    void newGame();

    // State getters
    const MapZone& currentZone() const;
    MapZone& currentZoneMutable();
    QString currentZoneId() const { return m_currentZoneId; }
    int loadedZoneCount() const { return m_zones.size(); }
    int playerX() const { return m_playerX; }
    int playerY() const { return m_playerY; }
    Direction playerFacing() const { return m_facing; }
    int gold() const { return m_gold; }
    int gameMinutes() const { return m_gameMinutes; }
    int torchTurns() const { return m_torchTurns; }
    bool combatMode() const { return m_combatMode; }
    CommandMode commandMode() const { return m_commandMode; }
    int activePartyIndex() const { return m_activePartyIndex; }
    SpellId selectedSpell() const { return m_selectedSpell; }
    bool isGameWon() const { return m_gameWon; }
    bool isPartyDefeated() const { return m_partyDefeated; }
    bool isInDialogue() const { return !m_activeNpcId.isEmpty(); }
    QString activeNpcId() const { return m_activeNpcId; }

    const QVector<Character>& party() const { return m_party; }
    const QMap<QString, int>& inventory() const { return m_inventory; }
    const QVector<QuestEntry>& quests() const { return m_quests; }
    const QSet<QString>& flags() const { return m_flags; }
    const QMap<QString, Item>& itemDb() const { return m_itemDb; }
    const QMap<SpellId, Spell>& spellDb() const { return m_spellDb; }
    const QVector<FloatingText>& floatingTexts() const { return m_floatingTexts; }
    const QVector<SpellEffect>& spellEffects() const { return m_spellEffects; }
    QVector<QPoint> partyTrail() const { return m_partyTrail; }

    // Localization & story data
    QString locale() const { return m_locale; }
    void setLocale(const QString& locale);
    CinematicSpec cinematic(const QString& id) const;
    const StoryData& storyData() const { return m_story; }
    QString uiText(const QString& key, const QString& fallback = QString()) const { return m_story.ui(key, fallback); }
    QString sysText(const QString& key, const QString& fallback = QString()) const { return m_story.sys(key, fallback); }
    QString tileName(TileType t) const { return m_story.tileName(t); }

    // Visibility & lighting
    bool isTileVisible(int x, int y) const;
    int currentLightRadius() const;
    QString timeOfDayString() const;
    double daylightFactor() const; // 0.0 night .. 1.0 noon
    void computeVisibility();

    // Commands & actions
    void setCommandMode(CommandMode mode);
    void setCombatMode(bool enabled);
    void toggleCombatMode();
    void setActivePartyIndex(int idx);
    void cycleActivePartyMember();
    void selectSpell(SpellId spellId);

    bool movePlayer(Direction dir);
    void executeCommandAtTile(int tx, int ty);
    void lookAtTile(int tx, int ty);
    void getItemAt(int tx, int ty);
    void useTile(int tx, int ty);
    void attackAtTile(int tx, int ty);
    void castSpellAt(int tx, int ty);
    void talkAtTile(int tx, int ty);
    void talkToNpc(const QString& npcId);
    void submitDialogueKeyword(const QString& rawKeyword);
    void endDialogue();

    bool canEquipItem(const Character& ch, const QString& itemId) const;
    bool equipItem(const QString& itemId);
    bool unequipSlot(EquipSlot slot);
    bool useInventoryItem(const QString& itemId);
    bool buyShopItem(const QString& itemId);
    void restParty();
    void reviveAtInn();

    // Helper queries
    const NPC* npcAt(int x, int y) const;
    const Monster* monsterAt(int x, int y) const;
    const MapItem* mapItemAt(int x, int y) const;
    const ChestData* chestAt(int x, int y) const;
    const Portal* portalAt(int x, int y) const;
    QString describeTileBrief(int x, int y) const;
    bool hasItem(const QString& itemId) const;
    void addItem(const QString& itemId, int qty = 1);
    bool removeItem(const QString& itemId, int qty = 1);
    void completeQuest(const QString& questId);
    void setFlag(const QString& flag);
    bool hasFlag(const QString& flag) const;

    // Effect cleanup
    void pruneVisualEffects();

    // Save / Load
    bool saveToFile(const QString& filePath) const;
    bool loadFromFile(const QString& filePath);
    static QString defaultSavePath();

signals:
    void stateChanged();
    void logMessage(const QString& htmlMessage);
    void dialogueStarted(const NPC& npc, const QString& text);
    void dialogueUpdated(const NPC& npc, const QString& text);
    void dialogueEnded();
    void floatingTextSpawned(const FloatingText& ft);
    void spellEffectSpawned(const SpellEffect& fx);
    void zoneChanged(const QString& zoneName, const QString& subtitle);
    void victoryAchieved();
    void partyDefeated();
    void localeChanged(const QString& locale);

private:
    void advanceTime(int minutes);
    bool tryPortal(int x, int y);
    void openChest(int x, int y);
    void toggleLever(int x, int y);
    void activateMoonStatue(int x, int y);
    void activateSevenStarPillar(int x, int y);
    void activatePuzzleTile(int x, int y, const QString& puzzleId);
    void processMonsterTurns();
    void tickMonsterRespawns();
    // Returns nullptr if the zone does not exist or its file cannot be read.
    MapZone* ensureZoneLoaded(const QString& zoneId);
    void applyStateHooksForZone(MapZone& zone, bool movePositions);
    // Hides recruited NPCs and opens solved puzzles, going by the story flags alone.
    void applyStoryProgress(MapZone& zone);
    void handleMonsterDefeat(Monster& monster);
    void resolveDefeatEvents();
    void damageMonster(Monster& monster, int damage, const QString& sourceLabel);
    void damageRandomPartyMember(int damage, const QString& attackerName);
    void awardPartyXpAndGold(int xp, int gold);
    void spawnFloating(int tx, int ty, const QString& text, const QColor& color);
    void spawnSpellFx(int tx, int ty, const QColor& color, int radius = 1);
    bool hasLineOfSight(int x0, int y0, int x1, int y1) const;
    void movePlayerOffBlockedTile();
    void returnUnusableGear(Character& ch, bool beforeCasterRules);
    void moveNpcBesideTile(MapZone& zone, NPC& npc, const QVector<QPoint>& offsets,
                           const QString& newSpriteId, const QString& npcState);
    bool isPathClear(int x0, int y0, int x1, int y1) const;
    bool canPlayerReach(int tx, int ty) const;
    NPC* findNpcByIdMutable(const QString& npcId);
    void executeStoryActions(const QVector<StoryAction>& actions, NPC* contextNpc = nullptr);
    void recruitCharacter(const QString& recruitId);
    void logStyled(const QString& text, const QString& colorHex = QStringLiteral("#2d1d10"));
    void checkPartyDefeat();
    int manhattan(int x0, int y0, int x1, int y1) const { return qAbs(x0 - x1) + qAbs(y0 - y1); }

    QString m_locale;
    StoryData m_story;
    QStringList m_knownZoneIds;
    QMap<QString, MapZone> m_zones;
    QMap<QString, Item> m_itemDb;
    QMap<SpellId, Spell> m_spellDb;
    QVector<Character> m_party;
    QMap<QString, int> m_inventory;
    QVector<QuestEntry> m_quests;
    QSet<QString> m_flags;
    QStringList m_defeatedBossTags; // Waiting for resolveDefeatEvents().

    QString m_currentZoneId;
    int m_playerX = 13;
    int m_playerY = 7;
    Direction m_facing = Direction::South;
    QVector<QPoint> m_partyTrail;
    int m_gold = 120;
    int m_gameMinutes = 8 * 60 + 30;
    int m_torchTurns = 25;
    bool m_combatMode = false;
    CommandMode m_commandMode = CommandMode::Explore;
    int m_activePartyIndex = 0;
    SpellId m_selectedSpell = SpellId::GaleStep;
    QString m_activeNpcId;
    bool m_gameWon = false;
    bool m_partyDefeated = false;

    QVector<bool> m_visibility;
    QVector<FloatingText> m_floatingTexts;
    QVector<SpellEffect> m_spellEffects;
};

#endif // GAMEENGINE_H
