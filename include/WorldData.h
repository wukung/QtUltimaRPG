#ifndef WORLDDATA_H
#define WORLDDATA_H

#include "GameTypes.h"
#include "StoryData.h"
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

namespace WorldData {

struct LocaleInfo {
    QString code;
    QString displayName;
};

void setDataRoot(const QString& dirPath);
QString dataRoot();
void setDefaultLocale(const QString& locale);
QString defaultLocale();
QVector<LocaleInfo> availableLocales();

QMap<SpellId, Spell> createSpells();
QMap<SpellId, Spell> createSpells(const QString& locale);

QMap<QString, Item> createItems();
QMap<QString, Item> createItems(const QString& locale);

QVector<Character> createInitialParty();
QVector<Character> createInitialParty(const QString& locale);

QVector<QuestEntry> createInitialQuests();
QVector<QuestEntry> createInitialQuests(const QString& locale);

QStringList listZoneIds();
MapZone loadZone(const QString& zoneId, const QString& locale = QString(), bool deferChunks = false);

QMap<QString, MapZone> createWorldMaps();
QMap<QString, MapZone> createWorldMaps(const QString& locale);

StoryData loadStoryData(const QString& locale = QString());

// Members the data does not know keep the name and title they already have.
void applyLocaleToParty(const QString& locale, QVector<Character>& party);

void applyLocaleToWorld(const QString& locale,
                        QMap<QString, MapZone>& zones,
                        QVector<Character>& party,
                        QVector<QuestEntry>& quests,
                        QMap<QString, Item>& itemDb,
                        QMap<SpellId, Spell>& spellDb,
                        StoryData& story);

QStringList validateAllData();

// Logs a missing data directory and everything validateAllData() finds.
void reportDataProblems();

} // namespace WorldData

#endif // WORLDDATA_H
