#ifndef WORLDDATA_H
#define WORLDDATA_H

#include "GameTypes.h"
#include <QMap>
#include <QString>
#include <QVector>

namespace WorldData {

QMap<SpellId, Spell> createSpells();
QMap<QString, Item> createItems();
QVector<Character> createInitialParty();
QVector<QuestEntry> createInitialQuests();
QMap<QString, MapZone> createWorldMaps();

} // namespace WorldData

#endif // WORLDDATA_H
