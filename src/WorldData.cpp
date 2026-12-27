#include "WorldData.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <algorithm>
#include <iterator>

static void initGameDataResources() { Q_INIT_RESOURCE(game_data); }

namespace {

QString g_dataRoot;
QString g_defaultLocale = QStringLiteral("zh-Hant");

QSet<QString> g_reportedProblems;

// The same file is read many times, so report each problem only once per data root.
void warnOnce(const QString& problem) {
    if (g_reportedProblems.contains(problem)) return;
    g_reportedProblems.insert(problem);
    qWarning("%s", qUtf8Printable(problem));
}

bool parseJsonFile(const QString& path, QJsonObject* out, QString* error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        *error = QStringLiteral("Cannot open %1").arg(path);
        return false;
    }
    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseErr);
    if (parseErr.error != QJsonParseError::NoError) {
        *error = QStringLiteral("Invalid JSON in %1 at offset %2: %3")
                     .arg(path).arg(parseErr.offset).arg(parseErr.errorString());
        return false;
    }
    if (!doc.isObject()) {
        *error = QStringLiteral("Invalid JSON in %1: the top level must be an object").arg(path);
        return false;
    }
    *out = doc.object();
    return true;
}

// Values in overlay win. Nested objects are merged key by key, arrays are replaced whole.
QJsonObject mergeObjects(QJsonObject base, const QJsonObject& overlay) {
    for (auto it = overlay.constBegin(); it != overlay.constEnd(); ++it) {
        const QJsonValue current = base.value(it.key());
        base[it.key()] = current.isObject() && it.value().isObject()
            ? QJsonValue(mergeObjects(current.toObject(), it.value().toObject()))
            : it.value();
    }
    return base;
}

enum class OverrideMode { Replace, Merge };

// Reads a data file, preferring the one below the data root. A broken override is reported and
// the embedded copy is used instead. Problems go to the log, or to `error` when it is given.
bool readJsonObject(const QString& relativePath, QJsonObject* out, QString* error = nullptr,
                    OverrideMode mode = OverrideMode::Replace) {
    initGameDataResources();
    const QString embeddedPath = QStringLiteral(":/data/") + relativePath;
    QString problem;
    QJsonObject overlay;
    bool hasOverlay = false;
    if (!g_dataRoot.isEmpty()) {
        const QString diskPath = QDir(g_dataRoot).filePath(relativePath);
        if (QFile::exists(diskPath)) hasOverlay = parseJsonFile(diskPath, &overlay, &problem);
    }

    bool found = hasOverlay;
    QJsonObject result = overlay;
    if (!hasOverlay || (mode == OverrideMode::Merge && QFile::exists(embeddedPath))) {
        QJsonObject embedded;
        QString embeddedProblem;
        if (parseJsonFile(embeddedPath, &embedded, &embeddedProblem)) {
            result = mergeObjects(embedded, overlay);
            found = true;
        } else if (problem.isEmpty()) {
            problem = embeddedProblem;
        }
    }

    if (!problem.isEmpty()) {
        if (error) *error = problem;
        else warnOnce(problem);
    }
    if (found && out) *out = result;
    return found;
}

// Locale files may override single texts; everything else keeps the embedded text.
bool readLocaleObject(const QString& locale, const QString& fileName, QJsonObject* out,
                      QString* error = nullptr) {
    return readJsonObject(QStringLiteral("locales/%1/%2").arg(locale, fileName), out, error,
                          OverrideMode::Merge);
}

QString effectiveLocale(const QString& locale) {
    return locale.isEmpty() ? g_defaultLocale : locale;
}

struct LocaleBundle {
    QJsonObject dialogues;
    QJsonObject story;
    QJsonObject ui;
    QJsonObject fallbackDialogues;
    QJsonObject fallbackStory;
    QJsonObject fallbackUi;
};

LocaleBundle loadLocaleBundle(const QString& locale) {
    const QString lang = effectiveLocale(locale);
    LocaleBundle b;
    readLocaleObject(QStringLiteral("zh-Hant"), QStringLiteral("dialogues.json"), &b.fallbackDialogues);
    readLocaleObject(QStringLiteral("zh-Hant"), QStringLiteral("story.json"), &b.fallbackStory);
    readLocaleObject(QStringLiteral("zh-Hant"), QStringLiteral("ui.json"), &b.fallbackUi);
    if (lang == QStringLiteral("zh-Hant")) {
        b.dialogues = b.fallbackDialogues;
        b.story = b.fallbackStory;
        b.ui = b.fallbackUi;
    } else {
        if (!readLocaleObject(lang, QStringLiteral("dialogues.json"), &b.dialogues)) {
            b.dialogues = b.fallbackDialogues;
        }
        if (!readLocaleObject(lang, QStringLiteral("story.json"), &b.story)) {
            b.story = b.fallbackStory;
        }
        if (!readLocaleObject(lang, QStringLiteral("ui.json"), &b.ui)) {
            b.ui = b.fallbackUi;
        }
    }
    return b;
}

QJsonObject locObj(const QJsonObject& primary, const QJsonObject& fallback,
                   const QString& section, const QString& key) {
    const QJsonObject pSec = primary.value(section).toObject();
    if (pSec.contains(key)) return pSec.value(key).toObject();
    return fallback.value(section).toObject().value(key).toObject();
}

QString locStr(const QJsonObject& primary, const QJsonObject& fallback,
               const QString& section, const QString& key, const QString& inlineFallback = QString()) {
    const QJsonObject pSec = primary.value(section).toObject();
    if (pSec.contains(key) && pSec.value(key).isString()) return pSec.value(key).toString();
    const QJsonObject fSec = fallback.value(section).toObject();
    if (fSec.contains(key) && fSec.value(key).isString()) return fSec.value(key).toString();
    return inlineFallback;
}

QString locField(const QJsonObject& pObj, const QJsonObject& fObj,
                 const QString& field, const QString& inlineFallback = QString()) {
    if (pObj.contains(field) && pObj.value(field).isString()) return pObj.value(field).toString();
    if (fObj.contains(field) && fObj.value(field).isString()) return fObj.value(field).toString();
    return inlineFallback;
}

QColor parseColor(const QString& hex, const QColor& fallback = QColor()) {
    if (hex.isEmpty()) return fallback;
    const QColor c(hex);
    return c.isValid() ? c : fallback;
}

QVector<QPoint> parseOffsets(const QJsonArray& arr) {
    QVector<QPoint> out;
    for (const QJsonValue& v : arr) {
        const QJsonArray pair = v.toArray();
        if (pair.size() >= 2) out.append(QPoint(pair[0].toInt(), pair[1].toInt()));
    }
    return out;
}

QVector<StoryAction> parseActions(const QJsonArray& arr) {
    QVector<StoryAction> out;
    for (const QJsonValue& v : arr) {
        const QJsonObject ao = v.toObject();
        StoryAction a;
        a.type = ao.value(QStringLiteral("type")).toString();
        a.targetId = ao.value(QStringLiteral("targetId")).toString();
        a.zoneId = ao.value(QStringLiteral("zoneId")).toString();
        a.onceFlag = ao.value(QStringLiteral("onceFlag")).toString();
        a.spriteId = ao.value(QStringLiteral("spriteId")).toString();
        a.npcState = ao.value(QStringLiteral("npcState")).toString();
        a.textKey = ao.value(QStringLiteral("textKey")).toString();
        a.color = ao.value(QStringLiteral("color")).toString();
        a.qty = ao.value(QStringLiteral("qty")).toInt(1);
        a.partyIndex = ao.value(QStringLiteral("partyIndex")).toInt(0);
        a.selectSpell = ao.value(QStringLiteral("selectSpell")).toBool(false);
        a.hideNpc = ao.value(QStringLiteral("hideNpc")).toBool(false);
        a.enabled = ao.value(QStringLiteral("enabled")).toBool(true);
        if (ao.contains(QStringLiteral("offsets"))) a.offsets = parseOffsets(ao.value(QStringLiteral("offsets")).toArray());
        out.append(a);
    }
    return out;
}

Character parseCharacterTemplate(const QJsonObject& co) {
    Character c;
    c.id = co.value(QStringLiteral("id")).toString();
    c.spriteId = co.value(QStringLiteral("spriteId")).toString();
    c.portraitId = co.value(QStringLiteral("portraitId")).toString();
    c.level = co.value(QStringLiteral("level")).toInt(1);
    c.xp = co.value(QStringLiteral("xp")).toInt(0);
    c.nextLevelXp = co.value(QStringLiteral("nextLevelXp")).toInt(100);
    c.hp = co.value(QStringLiteral("hp")).toInt(100);
    c.maxHp = co.value(QStringLiteral("maxHp")).toInt(c.hp);
    c.mp = co.value(QStringLiteral("mp")).toInt(40);
    c.maxMp = co.value(QStringLiteral("maxMp")).toInt(c.mp);
    c.baseAtk = co.value(QStringLiteral("baseAtk")).toInt(10);
    c.baseDef = co.value(QStringLiteral("baseDef")).toInt(8);
    c.baseInt = co.value(QStringLiteral("baseInt")).toInt(10);
    c.isCaster = co.value(QStringLiteral("isCaster")).toBool(false);
    for (const QJsonValue& sv : co.value(QStringLiteral("spells")).toArray()) {
        SpellId sid = SpellId::GaleStep;
        if (spellIdFromName(sv.toString(), &sid)) c.spells.append(sid);
    }
    const QJsonObject eq = co.value(QStringLiteral("equipped")).toObject();
    for (auto it = eq.constBegin(); it != eq.constEnd(); ++it) {
        EquipSlot slot = EquipSlot::Weapon;
        if (equipSlotFromName(it.key(), &slot)) c.equipped[slot] = it.value().toString();
    }
    return c;
}

Monster parseMonsterTemplate(const QJsonObject& mo) {
    Monster m;
    m.id = mo.value(QStringLiteral("id")).toString();
    m.spriteId = mo.value(QStringLiteral("spriteId")).toString();
    m.x = mo.value(QStringLiteral("x")).toInt(0);
    m.y = mo.value(QStringLiteral("y")).toInt(0);
    m.hp = mo.value(QStringLiteral("hp")).toInt(40);
    m.maxHp = mo.value(QStringLiteral("maxHp")).toInt(m.hp);
    m.atk = mo.value(QStringLiteral("atk")).toInt(10);
    m.def = mo.value(QStringLiteral("def")).toInt(4);
    m.xpReward = mo.value(QStringLiteral("xpReward")).toInt(25);
    m.goldReward = mo.value(QStringLiteral("goldReward")).toInt(15);
    m.aggroRange = mo.value(QStringLiteral("aggroRange")).toInt(5);
    m.stunTurns = 0;
    m.alive = true;
    m.hostile = mo.value(QStringLiteral("hostile")).toBool(true);
    m.bossTag = mo.value(QStringLiteral("bossTag")).toString();
    m.dropItemId = mo.value(QStringLiteral("dropItemId")).toString();
    Direction dir = Direction::South;
    if (directionFromName(mo.value(QStringLiteral("facing")).toString(), &dir)) m.facing = dir;
    return m;
}

TileType charToTile(QChar ch) {
    switch (ch.toLatin1()) {
    case '.': return TileType::Grass;
    case ',': return TileType::TallGrass;
    case ':': return TileType::Path;
    case 'c': return TileType::Cobble;
    case 'w': return TileType::WoodFloor;
    case 's': return TileType::StoneFloor;
    case 'd': return TileType::DarkFloor;
    case 'a': return TileType::Sand;
    case '~': return TileType::ShallowWater;
    case 'W': return TileType::DeepWater;
    case 'b': return TileType::Bridge;
    case 'p': return TileType::Pier;
    case 'L': return TileType::Lava;
    case 'r': return TileType::CarpetRed;
    case 'u': return TileType::CarpetBlue;
    case 'A': return TileType::Altar;
    case '#': return TileType::StoneWall;
    case 'H': return TileType::WoodWall;
    case 'D': return TileType::DungeonWall;
    case 'R': return TileType::RoofRed;
    case 'U': return TileType::RoofBlue;
    case 'K': return TileType::RoofDark;
    case 'T': return TileType::Tree;
    case 'P': return TileType::PineTree;
    case 'Y': return TileType::BanyanTree;
    case 'f': return TileType::Bush;
    case '^': return TileType::Mountain;
    case 'F': return TileType::Fence;
    case 'z': return TileType::BambooFence;
    case 'm': return TileType::MoonGrass;
    case 'v': return TileType::MossFloor;
    case 'o': return TileType::ObsidianFloor;
    case 'k': return TileType::SunkenFloor;
    case 'g': return TileType::FlagstonePath;
    case 'J': return TileType::CoastalPalm;
    case 'I': return TileType::MoonWillow;
    case 'y': return TileType::CypressTree;
    case 'Z': return TileType::BambooClump;
    case 'Q': return TileType::MarbleWall;
    case 'E': return TileType::EasternWall;
    case 't': return TileType::Table;
    case '=': return TileType::Counter;
    case '+': return TileType::DoorClosed;
    case '/': return TileType::DoorOpen;
    case 'G': return TileType::PortcullisClosed;
    case 'C': return TileType::ChestClosed;
    case 'i': return TileType::TorchWall;
    case '*': return TileType::Campfire;
    case 'B': return TileType::Bed;
    case '!': return TileType::Signpost;
    case 'V': return TileType::Boat;
    case 'l': return TileType::LeverOff;
    case 'M': return TileType::MoonStatueOff;
    case '7': return TileType::SevenStarPillarOff;
    case 'X': return TileType::MistBarrier;
    case 'O': return TileType::Portal;
    case '>': return TileType::StairsDown;
    case '<': return TileType::StairsUp;
    default: return TileType::Grass;
    }
}

void inferGroundTiles(MapZone& z) {
    const TileType fallback = z.isDungeon ? TileType::DarkFloor : TileType::Grass;
    const QPoint ortho[4] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
    const QPoint diag[4] = { {1,1}, {1,-1}, {-1,1}, {-1,-1} };

    auto isCarpetLike = [](TileType t) {
        return t == TileType::CarpetRed || t == TileType::CarpetBlue || t == TileType::Altar;
    };

    auto pickNeighborFloor = [&](int x, int y, TileType fallback) {
        QMap<TileType, int> counts;
        for (const QPoint& d : ortho) {
            int nx = x + d.x(), ny = y + d.y();
            if (!z.inBounds(nx, ny)) continue;
            const TileType nt = z.tileAt(nx, ny);
            if (!isOverlayTile(nt) && isTileWalkable(nt)) counts[nt] += 2;
        }
        if (counts.isEmpty()) {
            for (const QPoint& d : diag) {
                int nx = x + d.x(), ny = y + d.y();
                if (!z.inBounds(nx, ny)) continue;
                const TileType nt = z.tileAt(nx, ny);
                if (!isOverlayTile(nt) && isTileWalkable(nt)) counts[nt] += 1;
            }
        }
        if (counts.isEmpty()) {
            for (const QPoint& d : ortho) {
                if (z.inBounds(x + d.x(), y + d.y()) && isCarpetLike(z.tileAt(x + d.x(), y + d.y())))
                    return z.groundAt(x + d.x(), y + d.y());
            }
            return fallback;
        }
        TileType best = fallback;
        int bestCount = -1;
        for (auto it = counts.constBegin(); it != counts.constEnd(); ++it) {
            if (it.value() > bestCount) { bestCount = it.value(); best = it.key(); }
        }
        return best;
    };

    // Whichever natural ground covers most of the zone.
    const TileType woodland = [&] {
        TileType best = TileType::Grass;
        for (const TileType t : { TileType::MossFloor, TileType::MoonGrass }) {
            if (z.tiles.count(t) > z.tiles.count(best)) best = t;
        }
        return best;
    }();

    // Plants take natural ground from beside them, so a palm between beach and path stands on sand.
    // Failing that they stand on the zone's own ground, unless paving surrounds them.
    auto pickPlantGround = [&](int x, int y) {
        for (const auto& directions : { ortho, diag }) {
            QMap<TileType, int> counts;
            for (int i = 0; i < 4; ++i) {
                const QPoint n = QPoint(x, y) + directions[i];
                if (z.inBounds(n.x(), n.y()) && isNaturalGround(z.tileAt(n.x(), n.y()))) ++counts[z.tileAt(n.x(), n.y())];
            }
            TileType best = woodland;
            for (auto it = counts.constBegin(); it != counts.constEnd(); ++it) {
                if (it.value() > counts.value(best)) best = it.key();
            }
            if (!counts.isEmpty()) return best;
        }
        const bool paved = std::all_of(std::begin(ortho), std::end(ortho), [&](const QPoint& d) {
            if (!z.inBounds(x + d.x(), y + d.y())) return false;
            const TileType t = z.tileAt(x + d.x(), y + d.y());
            return isTileWalkable(t) && !isOverlayTile(t) && t != TileType::TallGrass;
        });
        return paved ? pickNeighborFloor(x, y, woodland) : woodland;
    };

    if (z.groundTiles.size() != z.width * z.height) z.groundTiles = z.tiles;

    QVector<bool> carpetDone(z.width * z.height, false);
    for (int start = 0; start < carpetDone.size(); ++start) {
        if (carpetDone[start] || !isCarpetLike(z.tiles[start])) continue;
        QVector<QPoint> region = { QPoint(start % z.width, start / z.width) };
        carpetDone[start] = true;
        QMap<TileType, int> counts;
        for (int i = 0; i < region.size(); ++i) {
            const QPoint cur = region[i];
            for (const QPoint& d : ortho) {
                const QPoint n = cur + d;
                if (!z.inBounds(n.x(), n.y())) continue;
                const TileType nt = z.tileAt(n.x(), n.y());
                const int idx = n.y() * z.width + n.x();
                if (isCarpetLike(nt)) {
                    if (!carpetDone[idx]) {
                        carpetDone[idx] = true;
                        region.append(n);
                    }
                } else if (!isOverlayTile(nt) && isTileWalkable(nt)) {
                    ++counts[nt];
                }
            }
        }
        TileType floor = z.isDungeon ? TileType::DarkFloor : TileType::StoneFloor;
        int bestCount = 0;
        for (auto it = counts.constBegin(); it != counts.constEnd(); ++it) {
            if (it.value() > bestCount) { bestCount = it.value(); floor = it.key(); }
        }
        for (const QPoint& c : region) z.setGround(c.x(), c.y(), floor);
    }

    for (int y = 0; y < z.height; ++y) {
        for (int x = 0; x < z.width; ++x) {
            const TileType t = z.tileAt(x, y);
            if (!isOverlayTile(t)) {
                z.setGround(x, y, t);
                continue;
            }
            if (isCarpetLike(t)) continue;
            if (t == TileType::Bridge || t == TileType::Pier || t == TileType::Boat) {
                z.setGround(x, y, TileType::ShallowWater);
            } else if (t == TileType::TorchWall) {
                z.setGround(x, y, z.isDungeon ? TileType::DungeonWall : TileType::StoneWall);
            } else if (isFoliage(t)) {
                z.setGround(x, y, pickPlantGround(x, y));
            } else {
                z.setGround(x, y, pickNeighborFloor(x, y, fallback));
            }
        }
    }
}

void applyNpcLocale(NPC& npc, const LocaleBundle& bundle) {
    const QJsonObject pCommon = bundle.dialogues.value(QStringLiteral("commonTopics")).toObject();
    const QJsonObject fCommon = bundle.fallbackDialogues.value(QStringLiteral("commonTopics")).toObject();
    const QJsonObject pNpc = locObj(bundle.dialogues, QJsonObject(), QStringLiteral("npcs"), npc.id);
    const QJsonObject fNpc = locObj(bundle.fallbackDialogues, QJsonObject(), QStringLiteral("npcs"), npc.id);

    npc.name = locField(pNpc, fNpc, QStringLiteral("name"), npc.name);
    npc.role = locField(pNpc, fNpc, QStringLiteral("role"), npc.role);
    npc.greeting = locField(pNpc, fNpc, QStringLiteral("greeting"), npc.greeting);
    npc.lookDescription = locField(pNpc, fNpc, QStringLiteral("lookDescription"), npc.lookDescription);

    npc.keywords.clear();
    npc.aliases.clear();
    npc.suggestedKeywords.clear();
    npc.topicLabels.clear();
    npc.eventReplies.clear();
    npc.states.clear();

    const QJsonObject pTopics = pNpc.value(QStringLiteral("topics")).toObject();
    const QJsonObject fTopics = fNpc.value(QStringLiteral("topics")).toObject();
    QSet<QString> topicIds;
    for (auto it = pTopics.constBegin(); it != pTopics.constEnd(); ++it) topicIds.insert(it.key());
    for (auto it = fTopics.constBegin(); it != fTopics.constEnd(); ++it) topicIds.insert(it.key());

    for (const QString& topicId : topicIds) {
        const QJsonObject pt = pTopics.value(topicId).toObject();
        const QJsonObject ft = fTopics.value(topicId).toObject();
        const QJsonObject pc = pCommon.value(topicId).toObject();
        const QJsonObject fc = fCommon.value(topicId).toObject();

        const QString text = locField(pt, ft, QStringLiteral("text"));
        if (!text.isEmpty()) npc.keywords[topicId] = text;

        QString label = locField(pt, pc, QStringLiteral("label"));
        if (label.isEmpty()) label = locField(ft, fc, QStringLiteral("label"), topicId);
        npc.topicLabels[topicId] = label;

        npc.aliases[topicId.toLower()] = topicId;
        npc.aliases[label.toLower()] = topicId;
        const QString fallbackLabel = locField(ft, fc, QStringLiteral("label"));
        if (!fallbackLabel.isEmpty()) npc.aliases[fallbackLabel.toLower()] = topicId;

        auto addAliases = [&](const QJsonArray& arr) {
            for (const QJsonValue& av : arr) {
                const QString a = av.toString().trimmed().toLower();
                if (!a.isEmpty()) npc.aliases[a] = topicId;
            }
        };
        addAliases(fc.value(QStringLiteral("aliases")).toArray());
        addAliases(pc.value(QStringLiteral("aliases")).toArray());
        addAliases(ft.value(QStringLiteral("aliases")).toArray());
        addAliases(pt.value(QStringLiteral("aliases")).toArray());
    }

    const QJsonArray suggested = pNpc.contains(QStringLiteral("suggestedTopics"))
        ? pNpc.value(QStringLiteral("suggestedTopics")).toArray()
        : fNpc.value(QStringLiteral("suggestedTopics")).toArray();
    for (const QJsonValue& sv : suggested) {
        const QString tid = sv.toString();
        const QString label = npc.topicLabels.value(tid, tid);
        npc.suggestedKeywords.append(label);
    }

    const QJsonObject fReplies = fNpc.value(QStringLiteral("eventReplies")).toObject();
    for (auto it = fReplies.constBegin(); it != fReplies.constEnd(); ++it) {
        npc.eventReplies[it.key()] = it.value().toString();
    }
    const QJsonObject pReplies = pNpc.value(QStringLiteral("eventReplies")).toObject();
    for (auto it = pReplies.constBegin(); it != pReplies.constEnd(); ++it) {
        npc.eventReplies[it.key()] = it.value().toString();
    }

    const QJsonObject fStates = fNpc.value(QStringLiteral("states")).toObject();
    const QJsonObject pStates = pNpc.value(QStringLiteral("states")).toObject();
    QSet<QString> stateNames;
    for (auto it = fStates.constBegin(); it != fStates.constEnd(); ++it) stateNames.insert(it.key());
    for (auto it = pStates.constBegin(); it != pStates.constEnd(); ++it) stateNames.insert(it.key());
    for (const QString& sn : stateNames) {
        const QJsonObject ps = pStates.value(sn).toObject();
        const QJsonObject fs = fStates.value(sn).toObject();
        NpcStateText st;
        st.greeting = locField(ps, fs, QStringLiteral("greeting"));
        st.lookDescription = locField(ps, fs, QStringLiteral("lookDescription"));
        npc.states[sn] = st;
    }
}

void applyZoneLocale(MapZone& z, const LocaleBundle& bundle) {
    const QJsonObject pz = locObj(bundle.story, QJsonObject(), QStringLiteral("zones"), z.id);
    const QJsonObject fz = locObj(bundle.fallbackStory, QJsonObject(), QStringLiteral("zones"), z.id);
    z.name = locField(pz, fz, QStringLiteral("name"), z.name);
    z.subtitle = locField(pz, fz, QStringLiteral("subtitle"), z.subtitle);

    for (SignData& s : z.signs) {
        if (!s.id.isEmpty()) {
            s.text = locStr(bundle.story, bundle.fallbackStory, QStringLiteral("signs"), s.id, s.text);
        }
    }
    for (Portal& p : z.portals) {
        if (!p.id.isEmpty()) {
            const QJsonObject pp = locObj(bundle.story, QJsonObject(), QStringLiteral("portals"), p.id);
            const QJsonObject fp = locObj(bundle.fallbackStory, QJsonObject(), QStringLiteral("portals"), p.id);
            p.description = locField(pp, fp, QStringLiteral("description"), p.description);
            if (!p.requiredFlag.isEmpty() || pp.contains(QStringLiteral("lockedMessage")) || fp.contains(QStringLiteral("lockedMessage"))) {
                p.lockedMessage = locField(pp, fp, QStringLiteral("lockedMessage"), p.lockedMessage);
            }
        }
    }
    for (ChestData& c : z.chests) {
        if (!c.id.isEmpty()) {
            c.description = locStr(bundle.story, bundle.fallbackStory, QStringLiteral("chests"), c.id, c.description);
        }
    }
    for (MapObject& obj : z.objects) {
        if (!obj.id.isEmpty()) {
            obj.lookDescription = locStr(bundle.story, bundle.fallbackStory, QStringLiteral("objects"), obj.id, obj.lookDescription);
        }
    }
    for (Monster& m : z.monsters) {
        const QJsonObject pm = locObj(bundle.story, QJsonObject(), QStringLiteral("monsters"), m.id);
        const QJsonObject fm = locObj(bundle.fallbackStory, QJsonObject(), QStringLiteral("monsters"), m.id);
        m.name = locField(pm, fm, QStringLiteral("name"), m.name);
        m.lookDescription = locField(pm, fm, QStringLiteral("lookDescription"), m.lookDescription);
    }
    for (NPC& npc : z.npcs) {
        applyNpcLocale(npc, bundle);
    }
}

void applyCharacterLocale(Character& c, const LocaleBundle& bundle) {
    const QJsonObject pc = locObj(bundle.story, QJsonObject(), QStringLiteral("characters"), c.id);
    const QJsonObject fc = locObj(bundle.fallbackStory, QJsonObject(), QStringLiteral("characters"), c.id);
    c.name = locField(pc, fc, QStringLiteral("name"), c.name);
    c.title = locField(pc, fc, QStringLiteral("title"), c.title);
}

void applyQuestLocale(QuestEntry& q, const LocaleBundle& bundle) {
    const QJsonObject pq = locObj(bundle.story, QJsonObject(), QStringLiteral("quests"), q.id);
    const QJsonObject fq = locObj(bundle.fallbackStory, QJsonObject(), QStringLiteral("quests"), q.id);
    q.title = locField(pq, fq, QStringLiteral("title"), q.title);
    q.description = locField(pq, fq, QStringLiteral("description"), q.description);
}

void applyItemLocale(Item& item, const LocaleBundle& bundle) {
    const QJsonObject pi = locObj(bundle.story, QJsonObject(), QStringLiteral("items"), item.id);
    const QJsonObject fi = locObj(bundle.fallbackStory, QJsonObject(), QStringLiteral("items"), item.id);
    item.name = locField(pi, fi, QStringLiteral("name"), item.name);
    item.description = locField(pi, fi, QStringLiteral("description"), item.description);
}

void applySpellLocale(Spell& spell, const QString& key, const LocaleBundle& bundle) {
    const QJsonObject ps = locObj(bundle.story, QJsonObject(), QStringLiteral("spells"), key);
    const QJsonObject fs = locObj(bundle.fallbackStory, QJsonObject(), QStringLiteral("spells"), key);
    spell.name = locField(ps, fs, QStringLiteral("name"), spell.name);
    spell.description = locField(ps, fs, QStringLiteral("description"), spell.description);
}

QString spellIdToName(SpellId id) {
    switch (id) {
    case SpellId::AstralSlash: return QStringLiteral("AstralSlash");
    case SpellId::GaleStep: return QStringLiteral("GaleStep");
    case SpellId::TempestOfBlades: return QStringLiteral("TempestOfBlades");
    case SpellId::AegisHeal: return QStringLiteral("AegisHeal");
    case SpellId::FrostNova: return QStringLiteral("FrostNova");
    case SpellId::SilverLash: return QStringLiteral("SilverLash");
    case SpellId::GildedBarrage: return QStringLiteral("GildedBarrage");
    case SpellId::VerdantMend: return QStringLiteral("VerdantMend");
    case SpellId::ThornSnare: return QStringLiteral("ThornSnare");
    case SpellId::SeraphicWrath: return QStringLiteral("SeraphicWrath");
    case SpellId::CrimsonTempest: return QStringLiteral("CrimsonTempest");
    }
    return QString();
}

MapZone buildZoneFromJson(const QJsonObject& jo, const LocaleBundle& bundle) {
    MapZone z;
    z.id = jo.value(QStringLiteral("id")).toString();
    z.isDungeon = jo.value(QStringLiteral("isDungeon")).toBool(false);
    z.baseLightRadius = jo.value(QStringLiteral("baseLightRadius")).toInt(z.isDungeon ? 5 : 8);

    QStringList rows;
    for (const QJsonValue& rv : jo.value(QStringLiteral("rows")).toArray()) {
        rows.append(rv.toString());
    }
    z.height = rows.size();
    z.width = rows.isEmpty() ? 0 : rows[0].size();
    z.tiles.resize(z.width * z.height);
    z.groundTiles.resize(z.width * z.height);
    z.explored.fill(false, z.width * z.height);
    for (int y = 0; y < z.height; ++y) {
        for (int x = 0; x < z.width; ++x) {
            const QChar ch = (x < rows[y].size()) ? rows[y][x] : QChar('.');
            const TileType t = charToTile(ch);
            z.tiles[y * z.width + x] = t;
            z.groundTiles[y * z.width + x] = t;
        }
    }

    for (const QJsonValue& ov : jo.value(QStringLiteral("tileOverrides")).toArray()) {
        const QJsonObject o = ov.toObject();
        TileType tile = TileType::Grass;
        if (!tileTypeFromName(o.value(QStringLiteral("tile")).toString(), &tile)) continue;
        if (o.contains(QStringLiteral("x1"))) {
            const int x1 = o.value(QStringLiteral("x1")).toInt();
            const int y1 = o.value(QStringLiteral("y1")).toInt();
            const int x2 = o.value(QStringLiteral("x2")).toInt();
            const int y2 = o.value(QStringLiteral("y2")).toInt();
            for (int y = y1; y <= y2; ++y) {
                for (int x = x1; x <= x2; ++x) z.setTile(x, y, tile);
            }
        } else {
            z.setTile(o.value(QStringLiteral("x")).toInt(), o.value(QStringLiteral("y")).toInt(), tile);
        }
    }

    for (const QJsonValue& iv : jo.value(QStringLiteral("items")).toArray()) {
        const QJsonObject o = iv.toObject();
        z.items.append({
            o.value(QStringLiteral("id")).toString(),
            o.value(QStringLiteral("itemId")).toString(),
            o.value(QStringLiteral("x")).toInt(),
            o.value(QStringLiteral("y")).toInt(),
            o.value(QStringLiteral("quantity")).toInt(1),
            false
        });
    }

    for (const QJsonValue& cv : jo.value(QStringLiteral("chests")).toArray()) {
        const QJsonObject o = cv.toObject();
        QStringList itemIds;
        for (const QJsonValue& iv : o.value(QStringLiteral("itemIds")).toArray()) itemIds.append(iv.toString());
        z.chests.append({
            o.value(QStringLiteral("x")).toInt(),
            o.value(QStringLiteral("y")).toInt(),
            itemIds,
            o.value(QStringLiteral("gold")).toInt(0),
            false,
            o.value(QStringLiteral("description")).toString(),
            o.value(QStringLiteral("id")).toString()
        });
    }

    for (const QJsonValue& sv : jo.value(QStringLiteral("signs")).toArray()) {
        const QJsonObject o = sv.toObject();
        z.signs.append({
            o.value(QStringLiteral("x")).toInt(),
            o.value(QStringLiteral("y")).toInt(),
            o.value(QStringLiteral("text")).toString(),
            o.value(QStringLiteral("id")).toString()
        });
    }

    for (const QJsonValue& pv : jo.value(QStringLiteral("portals")).toArray()) {
        const QJsonObject o = pv.toObject();
        z.portals.append({
            o.value(QStringLiteral("x")).toInt(),
            o.value(QStringLiteral("y")).toInt(),
            o.value(QStringLiteral("targetZoneId")).toString(),
            o.value(QStringLiteral("targetX")).toInt(),
            o.value(QStringLiteral("targetY")).toInt(),
            o.value(QStringLiteral("requiredFlag")).toString(),
            o.value(QStringLiteral("lockedMessage")).toString(),
            o.value(QStringLiteral("description")).toString(),
            o.value(QStringLiteral("id")).toString()
        });
    }

    for (const QJsonValue& nv : jo.value(QStringLiteral("npcs")).toArray()) {
        const QJsonObject o = nv.toObject();
        NPC npc;
        npc.id = o.value(QStringLiteral("id")).toString();
        npc.name = o.value(QStringLiteral("name")).toString();
        npc.role = o.value(QStringLiteral("role")).toString();
        npc.spriteId = o.value(QStringLiteral("spriteId")).toString();
        npc.portraitId = o.value(QStringLiteral("portraitId")).toString();
        npc.x = o.value(QStringLiteral("x")).toInt();
        npc.y = o.value(QStringLiteral("y")).toInt();
        Direction dir = Direction::South;
        if (directionFromName(o.value(QStringLiteral("facing")).toString(), &dir)) npc.facing = dir;
        npc.visible = o.value(QStringLiteral("visible")).toBool(true);
        npc.specialTrigger = o.value(QStringLiteral("specialTrigger")).toString();
        for (const QJsonValue& sv : o.value(QStringLiteral("shopItemIds")).toArray()) {
            npc.shopItemIds.append(sv.toString());
        }
        z.npcs.append(npc);
    }

    for (const QJsonValue& mv : jo.value(QStringLiteral("monsters")).toArray()) {
        z.monsters.append(parseMonsterTemplate(mv.toObject()));
    }

    for (const QJsonValue& ov : jo.value(QStringLiteral("objects")).toArray()) {
        const QJsonObject o = ov.toObject();
        z.objects.append({
            o.value(QStringLiteral("id")).toString(),
            o.value(QStringLiteral("objectId")).toString(),
            o.value(QStringLiteral("x")).toInt(),
            o.value(QStringLiteral("y")).toInt(),
            o.value(QStringLiteral("zOrder")).toInt(0),
            o.value(QStringLiteral("offsetY")).toInt(0),
            o.value(QStringLiteral("blocksMovement")).toBool(false),
            o.value(QStringLiteral("emitsLight")).toBool(false),
            parseColor(o.value(QStringLiteral("lightColor")).toString()),
            o.value(QStringLiteral("lookDescription")).toString()
        });
    }

    inferGroundTiles(z);
    for (const QJsonValue& gv : jo.value(QStringLiteral("groundOverrides")).toArray()) {
        const QJsonObject o = gv.toObject();
        TileType tile = TileType::Grass;
        if (tileTypeFromName(o.value(QStringLiteral("tile")).toString(), &tile)) {
            z.setGround(o.value(QStringLiteral("x")).toInt(), o.value(QStringLiteral("y")).toInt(), tile);
        }
    }

    z.name = jo.value(QStringLiteral("name")).toString();
    z.subtitle = jo.value(QStringLiteral("subtitle")).toString();
    applyZoneLocale(z, bundle);
    return z;
}

void applyStoryTextLocale(StoryData& story, const LocaleBundle& bundle) {
    // Messages
    story.messages.clear();
    const QJsonObject fMsgs = bundle.fallbackStory.value(QStringLiteral("messages")).toObject();
    for (auto it = fMsgs.constBegin(); it != fMsgs.constEnd(); ++it) {
        story.messages[it.key()] = it.value().toString();
    }
    const QJsonObject pMsgs = bundle.story.value(QStringLiteral("messages")).toObject();
    for (auto it = pMsgs.constBegin(); it != pMsgs.constEnd(); ++it) {
        story.messages[it.key()] = it.value().toString();
    }

    // Opening log
    story.openingLogLines.clear();
    const QJsonArray lines = bundle.story.contains(QStringLiteral("openingLog"))
        ? bundle.story.value(QStringLiteral("openingLog")).toArray()
        : bundle.fallbackStory.value(QStringLiteral("openingLog")).toArray();
    for (const QJsonValue& lv : lines) {
        const QJsonObject lo = lv.toObject();
        story.openingLogLines.append({
            lo.value(QStringLiteral("text")).toString(),
            lo.value(QStringLiteral("color")).toString(QStringLiteral("#2d1d10"))
        });
    }

    // Cinematics
    for (auto it = story.cinematics.begin(); it != story.cinematics.end(); ++it) {
        const QJsonObject pc = locObj(bundle.story, QJsonObject(), QStringLiteral("cinematics"), it.key());
        const QJsonObject fc = locObj(bundle.fallbackStory, QJsonObject(), QStringLiteral("cinematics"), it.key());
        it->title = locField(pc, fc, QStringLiteral("title"), it->title);
        it->caption = locField(pc, fc, QStringLiteral("caption"), it->caption);
        it->continueText = locField(pc, fc, QStringLiteral("continueText"), it->continueText);
    }

    // Recruit templates
    for (auto it = story.recruits.begin(); it != story.recruits.end(); ++it) {
        applyCharacterLocale(it->templateChar, bundle);
    }

    // Spawned monster templates
    for (auto it = story.spawnedMonsters.begin(); it != story.spawnedMonsters.end(); ++it) {
        const QJsonObject pm = locObj(bundle.story, QJsonObject(), QStringLiteral("monsters"), it.key());
        const QJsonObject fm = locObj(bundle.fallbackStory, QJsonObject(), QStringLiteral("monsters"), it.key());
        it->name = locField(pm, fm, QStringLiteral("name"), it->name);
        it->lookDescription = locField(pm, fm, QStringLiteral("lookDescription"), it->lookDescription);
    }

    // Dialogue fallbacks
    story.defaultFarewell = bundle.dialogues.contains(QStringLiteral("defaultFarewell"))
        ? bundle.dialogues.value(QStringLiteral("defaultFarewell")).toString()
        : bundle.fallbackDialogues.value(QStringLiteral("defaultFarewell")).toString();
    story.unknownTopicTemplate = bundle.dialogues.contains(QStringLiteral("unknownTopicTemplate"))
        ? bundle.dialogues.value(QStringLiteral("unknownTopicTemplate")).toString()
        : bundle.fallbackDialogues.value(QStringLiteral("unknownTopicTemplate")).toString();

    // UI & system strings
    auto mergeSection = [](QMap<QString, QString>& dest, const QJsonObject& primary,
                           const QJsonObject& fallback, const QString& section) {
        dest.clear();
        const QJsonObject fSec = fallback.value(section).toObject();
        for (auto it = fSec.constBegin(); it != fSec.constEnd(); ++it) {
            dest[it.key()] = it.value().toString();
        }
        const QJsonObject pSec = primary.value(section).toObject();
        for (auto it = pSec.constBegin(); it != pSec.constEnd(); ++it) {
            dest[it.key()] = it.value().toString();
        }
    };
    mergeSection(story.uiStrings, bundle.ui, bundle.fallbackUi, QStringLiteral("ui"));
    mergeSection(story.systemStrings, bundle.ui, bundle.fallbackUi, QStringLiteral("system"));

    // Tile display names
    story.tileNames.clear();
    const QJsonObject fTiles = bundle.fallbackUi.value(QStringLiteral("tiles")).toObject();
    const QJsonObject pTiles = bundle.ui.value(QStringLiteral("tiles")).toObject();
    for (int i = 0; i <= static_cast<int>(TileType::Count); ++i) {
        const TileType t = static_cast<TileType>(i);
        const QString key = tileTypeToName(t);
        if (pTiles.contains(key)) story.tileNames[t] = pTiles.value(key).toString();
        else if (fTiles.contains(key)) story.tileNames[t] = fTiles.value(key).toString();
        else story.tileNames[t] = tileDisplayName(t);
    }
}

} // namespace

namespace WorldData {

void setDataRoot(const QString& dirPath) {
    g_dataRoot = dirPath.trimmed();
    g_reportedProblems.clear();
}

QString dataRoot() {
    return g_dataRoot;
}

void setDefaultLocale(const QString& locale) {
    if (!locale.trimmed().isEmpty()) g_defaultLocale = locale.trimmed();
}

QString defaultLocale() {
    return g_defaultLocale;
}

QVector<LocaleInfo> availableLocales() {
    QVector<LocaleInfo> list;
    QJsonObject idx;
    if (readJsonObject(QStringLiteral("locales/index.json"), &idx)) {
        for (const QJsonValue& v : idx.value(QStringLiteral("locales")).toArray()) {
            const QJsonObject o = v.toObject();
            const QString code = o.value(QStringLiteral("code")).toString();
            if (!code.isEmpty()) list.append({ code, o.value(QStringLiteral("name")).toString(code) });
        }
    }
    if (list.isEmpty()) {
        list.append({ QStringLiteral("zh-Hant"), QStringLiteral("繁體中文") });
    }
    return list;
}

QMap<SpellId, Spell> createSpells() { return createSpells(g_defaultLocale); }

QMap<SpellId, Spell> createSpells(const QString& locale) {
    QMap<SpellId, Spell> db;
    QJsonObject catalog;
    if (!readJsonObject(QStringLiteral("story/catalog.json"), &catalog)) return db;
    const LocaleBundle bundle = loadLocaleBundle(locale);

    for (const QJsonValue& v : catalog.value(QStringLiteral("spells")).toArray()) {
        const QJsonObject o = v.toObject();
        const QString key = o.value(QStringLiteral("id")).toString();
        SpellId id = SpellId::GaleStep;
        if (!spellIdFromName(key, &id)) continue;
        SpellTargetType target = SpellTargetType::SingleEnemy;
        spellTargetFromName(o.value(QStringLiteral("targetType")).toString(), &target);
        Spell sp;
        sp.id = id;
        sp.mpCost = o.value(QStringLiteral("mpCost")).toInt(6);
        sp.goldCost = o.value(QStringLiteral("goldCost")).toInt(0);
        sp.power = o.value(QStringLiteral("power")).toInt(20);
        sp.range = o.value(QStringLiteral("range")).toInt(4);
        sp.targetType = target;
        sp.stuns = o.value(QStringLiteral("stuns")).toBool(false);
        sp.effectColor = parseColor(o.value(QStringLiteral("effectColor")).toString(), QColor(255, 220, 120));
        applySpellLocale(sp, key, bundle);
        db[id] = sp;
    }
    return db;
}

QMap<QString, Item> createItems() { return createItems(g_defaultLocale); }

QMap<QString, Item> createItems(const QString& locale) {
    QMap<QString, Item> db;
    QJsonObject catalog;
    if (!readJsonObject(QStringLiteral("story/catalog.json"), &catalog)) return db;
    const LocaleBundle bundle = loadLocaleBundle(locale);

    for (const QJsonValue& v : catalog.value(QStringLiteral("items")).toArray()) {
        const QJsonObject o = v.toObject();
        Item item;
        item.id = o.value(QStringLiteral("id")).toString();
        item.iconId = o.value(QStringLiteral("iconId")).toString();
        itemTypeFromName(o.value(QStringLiteral("type")).toString(), &item.type);
        equipSlotFromName(o.value(QStringLiteral("slot")).toString(), &item.slot);
        item.price = o.value(QStringLiteral("price")).toInt(0);
        item.atkBonus = o.value(QStringLiteral("atkBonus")).toInt(0);
        item.defBonus = o.value(QStringLiteral("defBonus")).toInt(0);
        item.intBonus = o.value(QStringLiteral("intBonus")).toInt(0);
        item.healHp = o.value(QStringLiteral("healHp")).toInt(0);
        item.healMp = o.value(QStringLiteral("healMp")).toInt(0);
        item.curesParty = o.value(QStringLiteral("curesParty")).toBool(false);
        item.twoHanded = o.value(QStringLiteral("twoHanded")).toBool(false);
        item.isStaff = o.value(QStringLiteral("isStaff")).toBool(false);
        applyItemLocale(item, bundle);
        db[item.id] = item;
    }
    return db;
}

QVector<Character> createInitialParty() { return createInitialParty(g_defaultLocale); }

QVector<Character> createInitialParty(const QString& locale) {
    QVector<Character> party;
    QJsonObject campaign;
    if (!readJsonObject(QStringLiteral("story/campaign.json"), &campaign)) return party;
    const LocaleBundle bundle = loadLocaleBundle(locale);
    for (const QJsonValue& v : campaign.value(QStringLiteral("initialParty")).toArray()) {
        Character c = parseCharacterTemplate(v.toObject());
        applyCharacterLocale(c, bundle);
        party.append(c);
    }
    return party;
}

QVector<QuestEntry> createInitialQuests() { return createInitialQuests(g_defaultLocale); }

QVector<QuestEntry> createInitialQuests(const QString& locale) {
    QVector<QuestEntry> quests;
    QJsonObject campaign;
    if (!readJsonObject(QStringLiteral("story/campaign.json"), &campaign)) return quests;
    const LocaleBundle bundle = loadLocaleBundle(locale);
    for (const QJsonValue& v : campaign.value(QStringLiteral("quests")).toArray()) {
        QuestEntry q;
        q.id = v.toString();
        q.completed = false;
        applyQuestLocale(q, bundle);
        quests.append(q);
    }
    return quests;
}

QMap<QString, MapZone> createWorldMaps() { return createWorldMaps(g_defaultLocale); }

QMap<QString, MapZone> createWorldMaps(const QString& locale) {
    QMap<QString, MapZone> maps;
    QJsonObject index;
    if (!readJsonObject(QStringLiteral("maps/index.json"), &index)) return maps;
    const LocaleBundle bundle = loadLocaleBundle(locale);

    for (const QJsonValue& v : index.value(QStringLiteral("maps")).toArray()) {
        const QString mapId = v.toString();
        QJsonObject mapObj;
        if (!readJsonObject(QStringLiteral("maps/%1.json").arg(mapId), &mapObj)) continue;
        MapZone z = buildZoneFromJson(mapObj, bundle);
        maps[z.id] = z;
    }
    return maps;
}

StoryData loadStoryData(const QString& locale) {
    StoryData story;
    const LocaleBundle bundle = loadLocaleBundle(locale);

    QJsonObject campaign;
    if (readJsonObject(QStringLiteral("story/campaign.json"), &campaign)) {
        const QJsonObject st = campaign.value(QStringLiteral("start")).toObject();
        story.start.zoneId = st.value(QStringLiteral("zoneId")).toString(story.start.zoneId);
        story.start.x = st.value(QStringLiteral("x")).toInt(story.start.x);
        story.start.y = st.value(QStringLiteral("y")).toInt(story.start.y);
        directionFromName(st.value(QStringLiteral("facing")).toString(), &story.start.facing);
        story.start.gold = st.value(QStringLiteral("gold")).toInt(story.start.gold);
        story.start.gameMinutes = st.value(QStringLiteral("gameMinutes")).toInt(story.start.gameMinutes);
        story.start.torchTurns = st.value(QStringLiteral("torchTurns")).toInt(story.start.torchTurns);
        spellIdFromName(st.value(QStringLiteral("selectedSpell")).toString(), &story.start.selectedSpell);
        const QJsonObject inv = st.value(QStringLiteral("inventory")).toObject();
        for (auto it = inv.constBegin(); it != inv.constEnd(); ++it) {
            story.start.inventory[it.key()] = it.value().toInt();
        }
        story.start.reviveZoneId = st.value(QStringLiteral("reviveZoneId")).toString(story.start.zoneId);
        story.start.reviveX = st.value(QStringLiteral("reviveX")).toInt(story.start.reviveX);
        story.start.reviveY = st.value(QStringLiteral("reviveY")).toInt(story.start.reviveY);

        for (const QJsonValue& cv : campaign.value(QStringLiteral("cinematics")).toArray()) {
            const QJsonObject co = cv.toObject();
            CinematicSpec spec;
            spec.id = co.value(QStringLiteral("id")).toString();
            spec.imagePath = co.value(QStringLiteral("imagePath")).toString();
            story.cinematics[spec.id] = spec;
        }

        for (const QJsonValue& rv : campaign.value(QStringLiteral("recruits")).toArray()) {
            const QJsonObject ro = rv.toObject();
            RecruitSpec r;
            r.id = ro.value(QStringLiteral("id")).toString();
            r.flag = ro.value(QStringLiteral("flag")).toString();
            r.completeQuest = ro.value(QStringLiteral("completeQuest")).toString();
            r.hideNpcZone = ro.value(QStringLiteral("hideNpcZone")).toString();
            r.hideNpcId = ro.value(QStringLiteral("hideNpcId")).toString();
            r.fullHealParty = ro.value(QStringLiteral("fullHealParty")).toBool(false);
            r.floatingKey = ro.value(QStringLiteral("floatingKey")).toString();
            r.floatingColor = parseColor(ro.value(QStringLiteral("floatingColor")).toString(), r.floatingColor);
            r.logKey = ro.value(QStringLiteral("logKey")).toString();
            r.logColor = ro.value(QStringLiteral("logColor")).toString(r.logColor);
            r.templateChar = parseCharacterTemplate(ro.value(QStringLiteral("character")).toObject());
            story.recruits[r.id] = r;
        }

        for (const QJsonValue& mv : campaign.value(QStringLiteral("spawnedMonsters")).toArray()) {
            Monster m = parseMonsterTemplate(mv.toObject());
            story.spawnedMonsters[m.id] = m;
        }
    }

    QJsonObject events;
    if (readJsonObject(QStringLiteral("story/events.json"), &events)) {
        for (const QJsonValue& dv : events.value(QStringLiteral("dialogueEvents")).toArray()) {
            const QJsonObject d = dv.toObject();
            DialogueEventRule rule;
            rule.trigger = d.value(QStringLiteral("trigger")).toString();
            rule.topic = d.value(QStringLiteral("topic")).toString();
            for (const QJsonValue& bv : d.value(QStringLiteral("branches")).toArray()) {
                const QJsonObject b = bv.toObject();
                DialogueEventBranch br;
                br.requireFlag = b.value(QStringLiteral("requireFlag")).toString();
                br.forbidFlag = b.value(QStringLiteral("forbidFlag")).toString();
                br.requireItem = b.value(QStringLiteral("requireItem")).toString();
                br.actions = parseActions(b.value(QStringLiteral("actions")).toArray());
                br.replyKey = b.value(QStringLiteral("replyKey")).toString();
                br.logColor = b.value(QStringLiteral("logColor")).toString();
                br.endDialogue = b.value(QStringLiteral("endDialogue")).toBool(false);
                rule.branches.append(br);
            }
            story.dialogueEvents.append(rule);
        }

        for (const QJsonValue& bv : events.value(QStringLiteral("bossDefeatEvents")).toArray()) {
            const QJsonObject b = bv.toObject();
            BossDefeatRule rule;
            rule.bossTag = b.value(QStringLiteral("bossTag")).toString();
            rule.actions = parseActions(b.value(QStringLiteral("actions")).toArray());
            story.bossDefeatEvents.append(rule);
        }

        for (const QJsonValue& pv : events.value(QStringLiteral("puzzles")).toArray()) {
            const QJsonObject p = pv.toObject();
            PuzzleRule rule;
            rule.id = p.value(QStringLiteral("id")).toString();
            tileTypeFromName(p.value(QStringLiteral("offTile")).toString(), &rule.offTile);
            tileTypeFromName(p.value(QStringLiteral("onTile")).toString(), &rule.onTile);
            tileTypeFromName(p.value(QStringLiteral("replaceTile")).toString(), &rule.replaceTile);
            tileTypeFromName(p.value(QStringLiteral("withTile")).toString(), &rule.withTile);
            rule.setFlag = p.value(QStringLiteral("setFlag")).toString();
            rule.logDoneKey = p.value(QStringLiteral("logDoneKey")).toString();
            rule.logDoneColor = p.value(QStringLiteral("logDoneColor")).toString(rule.logDoneColor);
            rule.logStepKey = p.value(QStringLiteral("logStepKey")).toString();
            rule.logStepColor = p.value(QStringLiteral("logStepColor")).toString(rule.logStepColor);
            rule.logAlreadyKey = p.value(QStringLiteral("logAlreadyKey")).toString();
            rule.logAlreadyColor = p.value(QStringLiteral("logAlreadyColor")).toString(rule.logAlreadyColor);
            rule.floatingKey = p.value(QStringLiteral("floatingKey")).toString();
            rule.floatingColor = parseColor(p.value(QStringLiteral("floatingColor")).toString(), rule.floatingColor);
            rule.fxColor = parseColor(p.value(QStringLiteral("fxColor")).toString());
            story.puzzles.append(rule);
        }

        const QJsonObject v = events.value(QStringLiteral("victory")).toObject();
        for (const QJsonValue& fv : v.value(QStringLiteral("requiredFlags")).toArray()) {
            story.victory.requiredFlags.append(fv.toString());
        }
        story.victory.completeQuest = v.value(QStringLiteral("completeQuest")).toString();
        story.victory.logKey = v.value(QStringLiteral("logKey")).toString();
        story.victory.logColor = v.value(QStringLiteral("logColor")).toString(story.victory.logColor);

        for (const QJsonValue& hv : events.value(QStringLiteral("stateHooks")).toArray()) {
            const QJsonObject h = hv.toObject();
            NpcStateHook hook;
            hook.requiredFlag = h.value(QStringLiteral("requiredFlag")).toString();
            hook.zoneId = h.value(QStringLiteral("zoneId")).toString();
            hook.npcId = h.value(QStringLiteral("npcId")).toString();
            hook.spriteId = h.value(QStringLiteral("spriteId")).toString();
            hook.npcState = h.value(QStringLiteral("npcState")).toString();
            hook.besideOffsets = parseOffsets(h.value(QStringLiteral("besideOffsets")).toArray());
            story.stateHooks.append(hook);
        }

        for (const QJsonValue& zv : events.value(QStringLiteral("zoneEnterEvents")).toArray()) {
            const QJsonObject z = zv.toObject();
            ZoneEnterRule rule;
            rule.zoneId = z.value(QStringLiteral("zoneId")).toString();
            rule.forbidFlag = z.value(QStringLiteral("forbidFlag")).toString();
            rule.requireFlag = z.value(QStringLiteral("requireFlag")).toString();
            rule.actions = parseActions(z.value(QStringLiteral("actions")).toArray());
            story.zoneEnterEvents.append(rule);
        }
    }

    applyStoryTextLocale(story, bundle);
    return story;
}

void applyLocaleToParty(const QString& locale, QVector<Character>& party) {
    const LocaleBundle bundle = loadLocaleBundle(locale);
    for (Character& c : party) applyCharacterLocale(c, bundle);
}

void applyLocaleToWorld(const QString& locale,
                        QMap<QString, MapZone>& zones,
                        QVector<Character>& party,
                        QVector<QuestEntry>& quests,
                        QMap<QString, Item>& itemDb,
                        QMap<SpellId, Spell>& spellDb,
                        StoryData& story) {
    const LocaleBundle bundle = loadLocaleBundle(locale);
    for (MapZone& z : zones) applyZoneLocale(z, bundle);
    for (Character& c : party) applyCharacterLocale(c, bundle);
    for (QuestEntry& q : quests) applyQuestLocale(q, bundle);
    for (Item& item : itemDb) applyItemLocale(item, bundle);
    for (auto it = spellDb.begin(); it != spellDb.end(); ++it) {
        applySpellLocale(*it, spellIdToName(it.key()), bundle);
    }
    applyStoryTextLocale(story, bundle);
}

QStringList validateAllData() {
    QStringList errors;
    auto checkJson = [&](const QString& path, QJsonObject* out) {
        QString err;
        const bool ok = readJsonObject(path, out, &err);
        if (!err.isEmpty()) errors.append(err);
        return ok;
    };
    auto checkLocale = [&](const QString& locale, const QString& fileName, QJsonObject* out) {
        QString err;
        const bool ok = readLocaleObject(locale, fileName, out, &err);
        if (!err.isEmpty() && !errors.contains(err)) errors.append(err);
        return ok;
    };

    QJsonObject mapIdx, catalog, campaign, events, locIdx;
    if (!checkJson(QStringLiteral("maps/index.json"), &mapIdx)) return errors;
    if (!checkJson(QStringLiteral("story/catalog.json"), &catalog)) return errors;
    if (!checkJson(QStringLiteral("story/campaign.json"), &campaign)) return errors;
    if (!checkJson(QStringLiteral("story/events.json"), &events)) return errors;
    if (!checkJson(QStringLiteral("locales/index.json"), &locIdx)) return errors;

    QSet<QString> itemIds, spellIds, questIds, recruitIds, spawnedIds, mapIds, npcIds;
    for (const QJsonValue& v : catalog.value(QStringLiteral("items")).toArray()) {
        const QJsonObject o = v.toObject();
        itemIds.insert(o.value(QStringLiteral("id")).toString());
        ItemType t;
        EquipSlot s;
        if (!itemTypeFromName(o.value(QStringLiteral("type")).toString(), &t))
            errors.append(QStringLiteral("Unknown item type for %1").arg(o.value(QStringLiteral("id")).toString()));
        if (!equipSlotFromName(o.value(QStringLiteral("slot")).toString(), &s))
            errors.append(QStringLiteral("Unknown equip slot for %1").arg(o.value(QStringLiteral("id")).toString()));
    }
    for (const QJsonValue& v : catalog.value(QStringLiteral("spells")).toArray()) {
        const QJsonObject o = v.toObject();
        const QString id = o.value(QStringLiteral("id")).toString();
        spellIds.insert(id);
        SpellId sid;
        SpellTargetType st;
        if (!spellIdFromName(id, &sid))
            errors.append(QStringLiteral("Unknown spell id: %1").arg(id));
        if (!spellTargetFromName(o.value(QStringLiteral("targetType")).toString(), &st))
            errors.append(QStringLiteral("Unknown spell targetType for %1").arg(id));
    }
    for (const QJsonValue& v : campaign.value(QStringLiteral("quests")).toArray()) questIds.insert(v.toString());
    for (const QJsonValue& v : campaign.value(QStringLiteral("recruits")).toArray()) {
        const QJsonObject ro = v.toObject();
        const QString rid = ro.value(QStringLiteral("id")).toString();
        recruitIds.insert(rid);
        const QJsonObject eq = ro.value(QStringLiteral("character")).toObject().value(QStringLiteral("equipped")).toObject();
        for (auto it = eq.constBegin(); it != eq.constEnd(); ++it) {
            if (!itemIds.contains(it.value().toString()))
                errors.append(QStringLiteral("Recruit %1 unknown equipped item: %2").arg(rid, it.value().toString()));
        }
    }
    for (const QJsonValue& v : campaign.value(QStringLiteral("spawnedMonsters")).toArray())
        spawnedIds.insert(v.toObject().value(QStringLiteral("id")).toString());

    QVector<QJsonObject> mapObjs;
    for (const QJsonValue& v : mapIdx.value(QStringLiteral("maps")).toArray()) {
        const QString mid = v.toString();
        QJsonObject mo;
        if (!checkJson(QStringLiteral("maps/%1.json").arg(mid), &mo)) continue;
        mapIds.insert(mid);
        mapObjs.append(mo);
        const QJsonArray rows = mo.value(QStringLiteral("rows")).toArray();
        const int w = rows.isEmpty() ? 0 : rows[0].toString().size();
        const int h = rows.size();
        for (int y = 0; y < h; ++y) {
            if (rows[y].toString().size() != w)
                errors.append(QStringLiteral("Map %1 row %2 width mismatch").arg(mid).arg(y));
        }
        for (const QJsonValue& ov : mo.value(QStringLiteral("tileOverrides")).toArray()) {
            const QString tn = ov.toObject().value(QStringLiteral("tile")).toString();
            TileType tt;
            if (!tileTypeFromName(tn, &tt))
                errors.append(QStringLiteral("Map %1 invalid tile override: %2").arg(mid, tn));
        }
        for (const QJsonValue& nv : mo.value(QStringLiteral("npcs")).toArray())
            npcIds.insert(nv.toObject().value(QStringLiteral("id")).toString());
    }

    const StoryData story = loadStoryData();
    if (!mapIds.contains(story.start.zoneId))
        errors.append(QStringLiteral("Campaign has an unknown start zone: %1").arg(story.start.zoneId));
    if (!mapIds.contains(story.start.reviveZoneId))
        errors.append(QStringLiteral("Campaign has an unknown revive zone: %1").arg(story.start.reviveZoneId));

    // Check events references
    for (const QJsonValue& pv : events.value(QStringLiteral("puzzles")).toArray()) {
        const QJsonObject p = pv.toObject();
        for (const char* field : { "offTile", "onTile", "replaceTile", "withTile" }) {
            TileType tt;
            const QString val = p.value(QString::fromLatin1(field)).toString();
            if (!tileTypeFromName(val, &tt))
                errors.append(QStringLiteral("Puzzle %1 invalid %2: %3").arg(p.value(QStringLiteral("id")).toString(), QString::fromLatin1(field), val));
        }
    }

    auto checkActions = [&](const QString& where, const QJsonArray& arr) {
        for (const QJsonValue& av : arr) {
            const QJsonObject a = av.toObject();
            const QString type = a.value(QStringLiteral("type")).toString();
            const QString target = a.value(QStringLiteral("targetId")).toString();
            if ((type == QStringLiteral("addItem") || type == QStringLiteral("removeItem")) && !itemIds.contains(target))
                errors.append(QStringLiteral("%1 unknown item: %2").arg(where, target));
            if (type == QStringLiteral("completeQuest") && !questIds.contains(target))
                errors.append(QStringLiteral("%1 unknown quest: %2").arg(where, target));
            if (type == QStringLiteral("learnSpell") && !spellIds.contains(target))
                errors.append(QStringLiteral("%1 unknown spell: %2").arg(where, target));
            if (type == QStringLiteral("recruit") && !recruitIds.contains(target))
                errors.append(QStringLiteral("%1 unknown recruit: %2").arg(where, target));
            if ((type == QStringLiteral("spawnMonster") || type == QStringLiteral("spawnMonsterAtNpc")) && !spawnedIds.contains(target))
                errors.append(QStringLiteral("%1 unknown spawned monster: %2").arg(where, target));
        }
    };
    for (const QJsonValue& dv : events.value(QStringLiteral("dialogueEvents")).toArray()) {
        const QJsonObject d = dv.toObject();
        for (const QJsonValue& bv : d.value(QStringLiteral("branches")).toArray()) {
            const QJsonObject b = bv.toObject();
            const QString reqItem = b.value(QStringLiteral("requireItem")).toString();
            if (!reqItem.isEmpty() && !itemIds.contains(reqItem))
                errors.append(QStringLiteral("Dialogue %1 unknown requireItem: %2").arg(d.value(QStringLiteral("trigger")).toString(), reqItem));
            checkActions(d.value(QStringLiteral("trigger")).toString(), b.value(QStringLiteral("actions")).toArray());
        }
    }
    for (const QJsonValue& bv : events.value(QStringLiteral("bossDefeatEvents")).toArray()) {
        checkActions(bv.toObject().value(QStringLiteral("bossTag")).toString(), bv.toObject().value(QStringLiteral("actions")).toArray());
    }

    QJsonObject baseUi;
    checkLocale(QStringLiteral("zh-Hant"), QStringLiteral("ui.json"), &baseUi);

    // Check every locale covers all IDs
    for (const QJsonValue& lv : locIdx.value(QStringLiteral("locales")).toArray()) {
        const QString code = lv.toObject().value(QStringLiteral("code")).toString();
        QJsonObject dlg, st, ui;
        if (!checkLocale(code, QStringLiteral("dialogues.json"), &dlg)) continue;
        if (!checkLocale(code, QStringLiteral("story.json"), &st)) continue;
        if (!checkLocale(code, QStringLiteral("ui.json"), &ui)) continue;

        for (const char* secName : { "ui", "system", "tiles" }) {
            const QString sn = QString::fromLatin1(secName);
            const QJsonObject baseSec = baseUi.value(sn).toObject();
            const QJsonObject curSec = ui.value(sn).toObject();
            for (auto it = baseSec.constBegin(); it != baseSec.constEnd(); ++it) {
                if (!curSec.contains(it.key()))
                    errors.append(QStringLiteral("Locale %1 ui.%2 missing '%3'").arg(code, sn, it.key()));
            }
        }
        const QJsonObject curTiles = ui.value(QStringLiteral("tiles")).toObject();
        for (int i = 0; i < static_cast<int>(TileType::Count); ++i) {
            const QString tn = tileTypeToName(static_cast<TileType>(i));
            if (!curTiles.contains(tn))
                errors.append(QStringLiteral("Locale %1 ui.tiles missing TileType '%2'").arg(code, tn));
        }

        auto requireKeys = [&](const QString& section, const QSet<QString>& keys) {
            const QJsonObject sec = st.value(section).toObject();
            for (const QString& k : keys) {
                if (!sec.contains(k))
                    errors.append(QStringLiteral("Locale %1 story.%2 missing '%3'").arg(code, section, k));
            }
        };
        requireKeys(QStringLiteral("zones"), mapIds);
        requireKeys(QStringLiteral("items"), itemIds);
        requireKeys(QStringLiteral("spells"), spellIds);
        requireKeys(QStringLiteral("quests"), questIds);

        QSet<QString> charIds = recruitIds;
        for (const QJsonValue& v : campaign.value(QStringLiteral("initialParty")).toArray())
            charIds.insert(v.toObject().value(QStringLiteral("id")).toString());
        requireKeys(QStringLiteral("characters"), charIds);

        QSet<QString> cinIds;
        for (const QJsonValue& v : campaign.value(QStringLiteral("cinematics")).toArray())
            cinIds.insert(v.toObject().value(QStringLiteral("id")).toString());
        requireKeys(QStringLiteral("cinematics"), cinIds);

        QSet<QString> signIds, portalIds, chestIds, objectIds, monsterIds = spawnedIds;
        for (const QJsonObject& mo : mapObjs) {
            for (const QJsonValue& v : mo.value(QStringLiteral("signs")).toArray()) signIds.insert(v.toObject().value(QStringLiteral("id")).toString());
            for (const QJsonValue& v : mo.value(QStringLiteral("portals")).toArray()) portalIds.insert(v.toObject().value(QStringLiteral("id")).toString());
            for (const QJsonValue& v : mo.value(QStringLiteral("chests")).toArray()) chestIds.insert(v.toObject().value(QStringLiteral("id")).toString());
            for (const QJsonValue& v : mo.value(QStringLiteral("objects")).toArray()) objectIds.insert(v.toObject().value(QStringLiteral("id")).toString());
            for (const QJsonValue& v : mo.value(QStringLiteral("monsters")).toArray()) monsterIds.insert(v.toObject().value(QStringLiteral("id")).toString());
        }
        requireKeys(QStringLiteral("signs"), signIds);
        requireKeys(QStringLiteral("portals"), portalIds);
        requireKeys(QStringLiteral("chests"), chestIds);
        requireKeys(QStringLiteral("objects"), objectIds);
        requireKeys(QStringLiteral("monsters"), monsterIds);

        const QJsonObject dlgNpcs = dlg.value(QStringLiteral("npcs")).toObject();
        for (const QString& nid : npcIds) {
            if (!dlgNpcs.contains(nid))
                errors.append(QStringLiteral("Locale %1 dialogues.npcs missing '%2'").arg(code, nid));
        }

        // Check event reply keys and state hooks exist
        for (const QJsonValue& dv : events.value(QStringLiteral("dialogueEvents")).toArray()) {
            const QJsonObject d = dv.toObject();
            const QString trig = d.value(QStringLiteral("trigger")).toString();
            for (const QJsonObject& mo : mapObjs) {
                for (const QJsonValue& nv : mo.value(QStringLiteral("npcs")).toArray()) {
                    const QJsonObject n = nv.toObject();
                    if (n.value(QStringLiteral("specialTrigger")).toString() != trig &&
                        n.value(QStringLiteral("id")).toString() != trig) continue;
                    const QJsonObject replies = dlgNpcs.value(n.value(QStringLiteral("id")).toString()).toObject().value(QStringLiteral("eventReplies")).toObject();
                    for (const QJsonValue& bv : d.value(QStringLiteral("branches")).toArray()) {
                        const QString rk = bv.toObject().value(QStringLiteral("replyKey")).toString();
                        if (!rk.isEmpty() && !replies.contains(rk))
                            errors.append(QStringLiteral("Locale %1 npc '%2' missing eventReply '%3'").arg(code, n.value(QStringLiteral("id")).toString(), rk));
                    }
                }
            }
        }
        for (const QJsonValue& hv : events.value(QStringLiteral("stateHooks")).toArray()) {
            const QJsonObject h = hv.toObject();
            const QString nid = h.value(QStringLiteral("npcId")).toString();
            const QString sn = h.value(QStringLiteral("npcState")).toString();
            if (!sn.isEmpty() && !dlgNpcs.value(nid).toObject().value(QStringLiteral("states")).toObject().contains(sn))
                errors.append(QStringLiteral("Locale %1 npc '%2' missing state '%3'").arg(code, nid, sn));
        }
    }

    return errors;
}

void reportDataProblems() {
    if (!g_dataRoot.isEmpty() && !QDir(g_dataRoot).exists()) {
        warnOnce(QStringLiteral("Data directory does not exist: %1").arg(QDir(g_dataRoot).absolutePath()));
    }
    const QStringList errors = validateAllData();
    for (const QString& error : errors) warnOnce(error);
}

} // namespace WorldData
