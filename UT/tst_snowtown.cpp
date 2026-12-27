// The Snow Town expansion, and the rules for casters and two-handed weapons that came with it.
#include <QtTest>
#include <QJsonArray>
#include "TestSupport.h"

class TestSnowTown : public QObject {
    Q_OBJECT
private slots:
    void snowTownPassageAndQuestsWorkInBothLocales();
    void castersUseStavesCannotUseShieldsAndRecruitsHaveStartingGear();
    void twoHandedWeaponsRuleOutShields();
};

void TestSnowTown::snowTownPassageAndQuestsWorkInBothLocales() {
    GameEngine engine;
    teleport(engine, QStringLiteral("ironcrest"), 13, 1);
    QVERIFY(engine.movePlayer(Direction::North));
    QCOMPARE(engine.currentZoneId(), QStringLiteral("snow_town"));
    QCOMPARE(QPoint(engine.playerX(), engine.playerY()), QPoint(2, 11));
    QVERIFY(engine.hasFlag(QStringLiteral("snow_town_entered")));

    // Return west to Ironcrest.
    teleport(engine, QStringLiteral("snow_town"), 1, 11);
    QVERIFY(engine.movePlayer(Direction::West));
    QCOMPARE(engine.currentZoneId(), QStringLiteral("ironcrest"));
    QCOMPARE(QPoint(engine.playerX(), engine.playerY()), QPoint(13, 2));

    // Travel back to Snow Town and complete Arbao's quest in zh-Hant.
    teleport(engine, QStringLiteral("ironcrest"), 13, 1);
    QVERIFY(engine.movePlayer(Direction::North));
    engine.addItem(QStringLiteral("roast_chicken"), 1);
    engine.talkToNpc(QStringLiteral("snow_arbao"));
    engine.submitDialogueKeyword(QStringLiteral("紅燒雞"));
    QVERIFY(engine.hasFlag(QStringLiteral("snow_arbao_fed")));
    QVERIFY(!engine.hasItem(QStringLiteral("roast_chicken")));
    QVERIFY(engine.hasItem(QStringLiteral("syndicator_dagger")));

    // Switch to English and complete the Girl in White and Chen Weisha quests.
    engine.setLocale(QStringLiteral("en"));
    QCOMPARE(engine.currentZone().name, QStringLiteral("Snow Town"));
    engine.addItem(QStringLiteral("bronze_hairpin"), 1);
    engine.talkToNpc(QStringLiteral("snow_girl"));
    engine.submitDialogueKeyword(QStringLiteral("Hairpin"));
    QVERIFY(engine.hasFlag(QStringLiteral("snow_got_invitation")));
    QVERIFY(!engine.hasItem(QStringLiteral("bronze_hairpin")));
    QVERIFY(engine.hasItem(QStringLiteral("hero_invitation")));
    // She no longer asks for the hairpin once she has it back.
    QString reply;
    QString alreadyGiven;
    const auto watching = connect(&engine, &GameEngine::dialogueUpdated, this, [&](const NPC& npc, const QString& text) {
        reply = text;
        alreadyGiven = npc.eventReplies.value(QStringLiteral("already_given"));
    });
    engine.submitDialogueKeyword(QStringLiteral("Invitation"));
    disconnect(watching);
    QVERIFY(!alreadyGiven.isEmpty());
    QCOMPARE(reply, alreadyGiven);

    // Defeat the Old Pine Bandit Chief, then collect the Silver-Washed Sword.
    for (Monster& m : engine.currentZoneMutable().monsters) {
        if (m.id == QStringLiteral("snow_bandit_chief")) {
            m.x = engine.playerX() + 1;
            m.y = engine.playerY();
            m.hp = 1;
            break;
        }
    }
    engine.attackAtTile(engine.playerX() + 1, engine.playerY());
    QVERIFY(engine.hasFlag(QStringLiteral("oldpine_chief_defeated")));
    engine.talkToNpc(QStringLiteral("snow_alchemist"));
    engine.submitDialogueKeyword(QStringLiteral("Bandits"));
    QVERIFY(engine.hasFlag(QStringLiteral("snow_alchemist_rewarded")));
    QVERIFY(engine.hasItem(QStringLiteral("silver_sword")));

    // Round-trip save & load in Snow Town preserves progress.
    QTemporaryDir dir;
    const QString savePath = dir.filePath(QStringLiteral("snow_save.json"));
    QVERIFY(engine.saveToFile(savePath));
    GameEngine loaded;
    QVERIFY(loaded.loadFromFile(savePath));
    QCOMPARE(loaded.currentZoneId(), QStringLiteral("snow_town"));
    QVERIFY(loaded.hasFlag(QStringLiteral("snow_arbao_fed")));
    QVERIFY(loaded.hasFlag(QStringLiteral("snow_got_invitation")));
    QVERIFY(loaded.hasFlag(QStringLiteral("snow_alchemist_rewarded")));
    QVERIFY(loaded.hasItem(QStringLiteral("syndicator_dagger")));
    QVERIFY(loaded.hasItem(QStringLiteral("hero_invitation")));
    QVERIFY(loaded.hasItem(QStringLiteral("silver_sword")));
}

void TestSnowTown::castersUseStavesCannotUseShieldsAndRecruitsHaveStartingGear() {
    GameEngine engine;
    // Recruit Lyra (caster)
    teleport(engine, QStringLiteral("mistveil"), 12, 4);
    engine.talkToNpc(QStringLiteral("evelyn"));
    engine.submitDialogueKeyword(QStringLiteral("靈藥"));
    QCOMPARE(engine.party().size(), 2);
    const Character& lyra = engine.party()[1];
    QVERIFY(lyra.isCaster);
    QCOMPARE(lyra.equipped.value(EquipSlot::Weapon), QStringLiteral("moonlight_staff"));
    QCOMPARE(lyra.equipped.value(EquipSlot::Armor), QStringLiteral("moonborn_vestments"));
    QCOMPARE(lyra.equipped.value(EquipSlot::Accessory), QStringLiteral("lunar_jade_ring"));

    // Lyra can wear rings and caster staves, cannot equip shields or swords
    engine.setActivePartyIndex(1);
    engine.addItem(QStringLiteral("iron_shield"), 1);
    engine.addItem(QStringLiteral("wooden_sword"), 1);
    engine.addItem(QStringLiteral("astral_scepter"), 1);
    engine.addItem(QStringLiteral("silver_ring"), 1);
    QVERIFY(!engine.equipItem(QStringLiteral("iron_shield")));
    QVERIFY(!engine.equipItem(QStringLiteral("wooden_sword")));
    QVERIFY(engine.equipItem(QStringLiteral("astral_scepter")));
    QVERIFY(engine.equipItem(QStringLiteral("silver_ring")));

    // Rowan (martial) cannot equip caster staves
    engine.setActivePartyIndex(0);
    engine.addItem(QStringLiteral("moonlight_staff"), 1);
    QVERIFY(!engine.equipItem(QStringLiteral("moonlight_staff")));

    // Recruit Pippa (caster)
    teleport(engine, QStringLiteral("sunken_temple"), 12, 17);
    engine.talkToNpc(QStringLiteral("pippa"));
    engine.submitDialogueKeyword(QStringLiteral("同行"));
    QCOMPARE(engine.party().size(), 3);
    const Character& pippa = engine.party()[2];
    QVERIFY(pippa.isCaster);
    QCOMPARE(pippa.equipped.value(EquipSlot::Weapon), QStringLiteral("verdant_staff"));
    QCOMPARE(pippa.equipped.value(EquipSlot::Armor), QStringLiteral("druid_mantle"));
    QCOMPARE(pippa.equipped.value(EquipSlot::Accessory), QStringLiteral("amber_leaf_ring"));

    // Save & load preserves isCaster and starting gear
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("caster_save.json"));
    QVERIFY(engine.saveToFile(path));
    GameEngine loaded;
    QVERIFY(loaded.loadFromFile(path));
    QVERIFY(loaded.party()[1].isCaster);
    QVERIFY(loaded.party()[2].isCaster);
    QCOMPARE(loaded.party()[1].equipped.value(EquipSlot::Weapon), QStringLiteral("astral_scepter"));
    QCOMPARE(loaded.party()[2].equipped.value(EquipSlot::Weapon), QStringLiteral("verdant_staff"));
}

void TestSnowTown::twoHandedWeaponsRuleOutShields() {
    // Only staves are two-handed in the game's own data, and Rowan cannot hold those.
    const QString blade = QStringLiteral("iron_blade");
    const QString shield = QStringLiteral("iron_shield");
    QJsonObject catalog = readJson(QStringLiteral(":/data/story/catalog.json"));
    QJsonArray items = catalog[QStringLiteral("items")].toArray();
    for (int i = 0; i < items.size(); ++i) {
        QJsonObject item = items[i].toObject();
        if (item[QStringLiteral("id")].toString() != blade) continue;
        item[QStringLiteral("twoHanded")] = true;
        items[i] = item;
    }
    catalog[QStringLiteral("items")] = items;
    const DataOverride data;
    QVERIFY(data.write(QStringLiteral("story/catalog.json"), QJsonDocument(catalog).toJson()));

    GameEngine engine;
    engine.addItem(blade, 1);
    engine.addItem(shield, 1);
    QVERIFY(engine.canEquipItem(engine.party()[0], shield));
    QVERIFY(engine.equipItem(shield));

    // Taking up the weapon puts the shield back in the bag, and it cannot be worn again.
    QVERIFY(engine.equipItem(blade));
    const auto& equipped = engine.party()[0].equipped;
    QCOMPARE(equipped.value(EquipSlot::Weapon), blade);
    QVERIFY(!equipped.contains(EquipSlot::Shield));
    QCOMPARE(engine.inventory().value(shield), 1);
    QVERIFY(!engine.canEquipItem(engine.party()[0], shield));
    QVERIFY(!engine.equipItem(shield));
    QVERIFY(!equipped.contains(EquipSlot::Shield));
    QCOMPARE(engine.inventory().value(shield), 1);

    // With the weapon put away the shield fits again.
    QVERIFY(engine.unequipSlot(EquipSlot::Weapon));
    QVERIFY(engine.equipItem(shield));
    QCOMPARE(equipped.value(EquipSlot::Shield), shield);
}

QTEST_MAIN(TestSnowTown)
#include "tst_snowtown.moc"
