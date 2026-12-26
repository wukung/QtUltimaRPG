#include "WorldData.h"

namespace {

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
    case 'T': return TileType::Tree;
    case 'P': return TileType::PineTree;
    case 'f': return TileType::Bush;
    case '^': return TileType::Mountain;
    case 'F': return TileType::Fence;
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

MapZone buildZone(const QString& id, const QString& name, const QString& subtitle,
                  bool isDungeon, int lightRadius, const QStringList& rows) {
    MapZone z;
    z.id = id;
    z.name = name;
    z.subtitle = subtitle;
    z.isDungeon = isDungeon;
    z.baseLightRadius = lightRadius;
    z.height = rows.size();
    z.width = rows.isEmpty() ? 0 : rows[0].size();
    z.tiles.resize(z.width * z.height);
    z.groundTiles.resize(z.width * z.height);
    z.explored.fill(false, z.width * z.height);
    for (int y = 0; y < z.height; ++y) {
        for (int x = 0; x < z.width; ++x) {
            QChar ch = (x < rows[y].size()) ? rows[y][x] : QChar('.');
            const TileType t = charToTile(ch);
            z.tiles[y * z.width + x] = t;
            z.groundTiles[y * z.width + x] = t;
        }
    }
    return z;
}

void inferGroundTiles(MapZone& z) {
    const TileType fallback = z.isDungeon ? TileType::DarkFloor : TileType::Grass;
    const QPoint ortho[4] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
    const QPoint diag[4] = { {1,1}, {1,-1}, {-1,1}, {-1,-1} };

    auto isCarpetLike = [](TileType t) {
        return t == TileType::CarpetRed || t == TileType::CarpetBlue || t == TileType::Altar;
    };

    auto pickNeighborFloor = [&](int x, int y) {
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
            // Furniture surrounded by carpet stands on the same floor as the carpet.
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

    if (z.groundTiles.size() != z.width * z.height) z.groundTiles = z.tiles;

    // Each connected carpet lies on one floor: the most common one along its border.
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
        // Wall-to-wall carpets have no bare floor next to them.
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
            } else if (t == TileType::Tree || t == TileType::PineTree || t == TileType::Bush) {
                z.setGround(x, y, TileType::Grass);
            } else {
                z.setGround(x, y, pickNeighborFloor(x, y));
            }
        }
    }
}

void addCommonAliases(NPC& npc) {
    npc.aliases[QStringLiteral("name")] = QStringLiteral("姓名");
    npc.aliases[QStringLiteral("job")] = QStringLiteral("職業");
    npc.aliases[QStringLiteral("rumor")] = QStringLiteral("傳聞");
    npc.aliases[QStringLiteral("rumors")] = QStringLiteral("傳聞");
    npc.aliases[QStringLiteral("bye")] = QStringLiteral("告辭");
    npc.aliases[QStringLiteral("farewell")] = QStringLiteral("告辭");
}

MapZone createHarborwatch() {
    // 28 x 22
    const QStringList rows = {
        "TTTTTTTTTTTT^^^^TTTTTTTTTTTT",
        "T..RRRRRR..::::::..UUUUUU..T",
        "T..HwwwwH..:cccc:..HwwwwH..T",
        "T..HwtBwH..:cccc:..Hw==CH..T",
        "T..HwwwwH..:cccc:..HwwwwH..T",
        "T..Hww==H..:c**c:..HwwwwH..T",
        "T..H+HHHH..:cccc:..HHH+HH..T",
        "T..::::::..::::::..::::::..T",
        "T..::::::cccccccc::::::!::.T",
        "T..::::::cc####cc:::::::::::",
        "T..::::::cc#ss#cc::::::::::O",
        "T..::::::cc#ss#cc:::::::::::",
        "T..:F::F:cccccccc::::::f::.T",
        "T..::::::..::::::..TTTTT...T",
        "T..:a:a::..::p:::..T...T...T",
        "Taa:aaa:aaa::p::aaaa...aaaaT",
        "~~~::::~~~~::p::~~~~~~~~~~~~",
        "~~~~~~~~~~~::p::~~~~~~~~~~~~",
        "WWWWWWWWWWW::V::WWWWWWWWWWWW",
        "WWWWWWWWWWW~~O~~WWWWWWWWWWWW",
        "WWWWWWWWWWWWWWWWWWWWWWWWWWWW",
        "WWWWWWWWWWWWWWWWWWWWWWWWWWWW"
    };
    MapZone z = buildZone(
        QStringLiteral("harborwatch"),
        QStringLiteral("望港村"),
        QStringLiteral("Harborwatch — 海風與鹽燈之港"),
        false, 9, rows);

    // Fountain basin: stone rim around a walkable stone floor, so the plaza reads as a raised volume.
    for (int x = 11; x <= 14; ++x) z.setTile(x, 9, TileType::LowStoneWall);
    z.setTile(11, 10, TileType::LowStoneWall); z.setTile(14, 10, TileType::LowStoneWall);
    z.setTile(11, 11, TileType::LowStoneWall); z.setTile(14, 11, TileType::LowStoneWall);
    z.setTile(12, 10, TileType::StoneFloor); z.setTile(13, 10, TileType::StoneFloor);
    // 南側池緣，讓水池四面封閉、不會被走進去
    z.setTile(12, 11, TileType::LowStoneWall); z.setTile(13, 11, TileType::LowStoneWall);
    for (int y = 9; y <= 11; ++y) {
        for (int x = 11; x <= 14; ++x) {
            if (z.tileAt(x, y) == TileType::LowStoneWall) z.setGround(x, y, TileType::Cobble);
        }
    }
    // Inn cellar & ale corner
    z.setTile(4, 2, TileType::WoodFloor);
    z.setTile(5, 2, TileType::WoodFloor);
    z.setTile(7, 5, TileType::WoodFloor);
    z.setTile(8, 2, TileType::WoodWall);
    z.setTile(4, 6, TileType::DoorClosed);
    // Pier steps leading to boat
    z.setTile(12, 14, TileType::Pier); z.setTile(13, 14, TileType::Pier); z.setTile(14, 14, TileType::Pier);
    z.setTile(12, 15, TileType::Pier); z.setTile(13, 15, TileType::Pier); z.setTile(14, 15, TileType::Pier);
    z.setTile(12, 16, TileType::Pier); z.setTile(13, 16, TileType::Pier); z.setTile(14, 16, TileType::Pier);
    z.setTile(12, 17, TileType::Pier); z.setTile(13, 17, TileType::Pier); z.setTile(14, 17, TileType::Pier);
    z.setTile(13, 18, TileType::Boat);
    z.setTile(13, 19, TileType::Portal);

    // East gate to Ironcrest
    z.setTile(26, 10, TileType::Path);
    z.setTile(27, 10, TileType::Portal);

    // Ground items: Dragonfire Ale inside the Inn cellar corner
    z.items.append({ QStringLiteral("hw_ale"), QStringLiteral("dragonfire_ale"), 4, 2, 1, false });
    z.items.append({ QStringLiteral("hw_torch"), QStringLiteral("torch"), 6, 4, 2, false });

    // Chest inside blacksmith
    z.chests.append({ 23, 3, { QStringLiteral("healing_potion"), QStringLiteral("iron_shield") }, 45, false,
                      QStringLiteral("鐵匠留給羅溫防身的舊木箱。") });

    // Signpost
    z.signs.append({ 23, 8, QStringLiteral("東行往「鐵冠城」；南下碼頭可乘渡輪前往「霧紗聖島」。") });

    // NPC: Aunt Marta (Innkeeper)
    NPC marta;
    marta.id = QStringLiteral("marta");
    marta.name = QStringLiteral("瑪塔姨媽");
    marta.role = QStringLiteral("鹽燈旅店老闆娘");
    marta.spriteId = QStringLiteral("marta_in_bed");
    marta.portraitId = QStringLiteral("marta");
    marta.x = 6; marta.y = 3;
    marta.facing = Direction::South;
    marta.greeting = QStringLiteral("「咳咳……羅溫，別為我擔心。旅店來了幾個黑袍怪客，我這身寒熱恐怕不是尋常風寒……」");
    marta.keywords[QStringLiteral("姓名")] = QStringLiteral("「傻孩子，我是撫養你長大的瑪塔姨媽啊。」");
    marta.keywords[QStringLiteral("職業")] = QStringLiteral("「經營這間『鹽燈旅店』二十年，就靠它把你拉拔長大。」");
    marta.keywords[QStringLiteral("靈藥")] = QStringLiteral("「傳說南邊霧紗聖島的大祭司擁有『晨星靈藥』，能驅散邪寒。找碼頭的老班擺渡吧。」");
    marta.keywords[QStringLiteral("傳聞")] = QStringLiteral("「最近有蝕月教團的人在港口徘徊，還問起霧紗聖島的古老結界。你要多加小心。」");
    marta.keywords[QStringLiteral("麥酒")] = QStringLiteral("「我把最後一瓶『龍焰麥酒』放在北牆酒櫃旁，可別偷喝光了！」");
    marta.keywords[QStringLiteral("告辭")] = QStringLiteral("「路上平安，羅溫。」");
    marta.aliases[QStringLiteral("elixir")] = QStringLiteral("靈藥");
    marta.aliases[QStringLiteral("ale")] = QStringLiteral("麥酒");
    addCommonAliases(marta);
    marta.suggestedKeywords = { QStringLiteral("姓名"), QStringLiteral("靈藥"), QStringLiteral("麥酒"), QStringLiteral("傳聞"), QStringLiteral("告辭") };
    marta.specialTrigger = QStringLiteral("marta");
    marta.lookDescription = QStringLiteral("瑪塔面色蒼白地躺在床上，裹著被子仍冷得發抖。");
    z.npcs.append(marta);

    // NPC: Suspicious Eclipse Cultist in Inn
    NPC cultist;
    cultist.id = QStringLiteral("hw_cultist");
    cultist.name = QStringLiteral("黑袍旅人");
    cultist.role = QStringLiteral("可疑的客人");
    cultist.spriteId = QStringLiteral("cultist");
    cultist.portraitId = QStringLiteral("cultist");
    cultist.x = 7; cultist.y = 4;
    cultist.facing = Direction::West;
    cultist.greeting = QStringLiteral("「小子，少多管閒事。雙月的時代就快結束了……」");
    cultist.keywords[QStringLiteral("姓名")] = QStringLiteral("「名字？在偉大的蝕月教團裡，名字毫無意義。」");
    cultist.keywords[QStringLiteral("職業")] = QStringLiteral("「我只是替大審判官馬拉科爾尋覓迷失的妖靈血脈。」");
    cultist.keywords[QStringLiteral("傳聞")] = QStringLiteral("「霧紗聖島的迷霧結界撐不了多久了，嘿嘿……」");
    cultist.keywords[QStringLiteral("告辭")] = QStringLiteral("「滾開。」");
    addCommonAliases(cultist);
    cultist.suggestedKeywords = { QStringLiteral("姓名"), QStringLiteral("職業"), QStringLiteral("傳聞"), QStringLiteral("告辭") };
    cultist.lookDescription = QStringLiteral("披著暗紫兜帽的陌生旅人，袖口繡著半月蝕紋章。");
    z.npcs.append(cultist);

    // NPC: Drunken Sword-Saint Aldous
    NPC aldous;
    aldous.id = QStringLiteral("aldous");
    aldous.name = QStringLiteral("醉劍聖·奧爾多斯");
    aldous.role = QStringLiteral("雲遊苦修劍士");
    aldous.spriteId = QStringLiteral("sword_saint");
    aldous.portraitId = QStringLiteral("aldous");
    aldous.x = 15; aldous.y = 8;
    aldous.facing = Direction::West;
    aldous.greeting = QStringLiteral("「嗝……小夥子，這村子海風腥得要命，有沒有好酒啊？來壺『龍焰麥酒』我就教你一招！」");
    aldous.keywords[QStringLiteral("姓名")] = QStringLiteral("「貧道……咳，老夫奧爾多斯，曾經是星劍修會的護教劍聖，如今只是愛喝酒的糟老頭。」");
    aldous.keywords[QStringLiteral("職業")] = QStringLiteral("「以劍問天、以酒忘憂。天下邪祟，一劍星落便能斬碎！」");
    aldous.keywords[QStringLiteral("麥酒")] = QStringLiteral("「龍焰麥酒？旅店地窖旁就有一壺！拿來給我，我教你『星落斬』！」");
    aldous.keywords[QStringLiteral("傳聞")] = QStringLiteral("「霧紗聖島的月石雕像若全數點亮，迷霧結界便會散開。別忘了用【互動 U】！」");
    aldous.keywords[QStringLiteral("告辭")] = QStringLiteral("「快去快回，老夫喉嚨快冒煙了。」");
    aldous.aliases[QStringLiteral("ale")] = QStringLiteral("麥酒");
    aldous.aliases[QStringLiteral("sword")] = QStringLiteral("職業");
    addCommonAliases(aldous);
    aldous.suggestedKeywords = { QStringLiteral("姓名"), QStringLiteral("麥酒"), QStringLiteral("傳聞"), QStringLiteral("職業"), QStringLiteral("告辭") };
    aldous.specialTrigger = QStringLiteral("aldous");
    aldous.lookDescription = QStringLiteral("衣衫襤褸卻腰懸寒光古劍的老修士，渾身散發酒氣與隱約劍意。");
    z.npcs.append(aldous);

    // NPC: Blacksmith / Apothecary Merchant
    NPC smith;
    smith.id = QStringLiteral("hw_merchant");
    smith.name = QStringLiteral("格倫鐵匠");
    smith.role = QStringLiteral("軍械與藥劑商");
    smith.spriteId = QStringLiteral("merchant");
    smith.portraitId = QStringLiteral("merchant");
    smith.x = 21; smith.y = 4;
    smith.greeting = QStringLiteral("「歡迎光臨望港鐵舖！要出發冒險了嗎？買把好劍與幾瓶藥水保命吧。」");
    smith.keywords[QStringLiteral("姓名")] = QStringLiteral("「大家都叫我格倫。」");
    smith.keywords[QStringLiteral("職業")] = QStringLiteral("「打鐵鑄劍、兼賣旅行藥草與火把，歡迎隨時交易。」");
    smith.keywords[QStringLiteral("傳聞")] = QStringLiteral("「鐵冠城比武場最近熱鬧得很，范斯女爵正在招親比試呢！」");
    smith.keywords[QStringLiteral("告辭")] = QStringLiteral("「歡迎再來！」");
    addCommonAliases(smith);
    smith.suggestedKeywords = { QStringLiteral("姓名"), QStringLiteral("職業"), QStringLiteral("傳聞"), QStringLiteral("告辭") };
    smith.shopItemIds = {
        QStringLiteral("healing_potion"),
        QStringLiteral("mana_potion"),
        QStringLiteral("torch"),
        QStringLiteral("iron_blade"),
        QStringLiteral("leather_brigandine"),
        QStringLiteral("iron_shield")
    };
    smith.lookDescription = QStringLiteral("雙臂結實的矮壯鐵匠，圍裙上滿是煤灰與火星。");
    z.npcs.append(smith);

    // NPC: Ferryman Old Ben
    NPC ben;
    ben.id = QStringLiteral("ferryman");
    ben.name = QStringLiteral("老班");
    ben.role = QStringLiteral("霧紗渡輪船夫");
    ben.spriteId = QStringLiteral("ferryman");
    ben.portraitId = QStringLiteral("ferryman");
    ben.x = 12; ben.y = 17;
    ben.greeting = QStringLiteral("「想去霧紗聖島？直接踏上我這艘小舟就能出發，祝你順風！」");
    ben.keywords[QStringLiteral("姓名")] = QStringLiteral("「老班，在望港碼頭擺渡三十年。」");
    ben.keywords[QStringLiteral("職業")] = QStringLiteral("「駕船渡海。雖然海上有霧，但我的星象羅盤從未迷路。」");
    ben.keywords[QStringLiteral("傳聞")] = QStringLiteral("「聖島上有四座月石雕像，唯有全部點亮才能見到艾芙琳大祭司。」");
    ben.keywords[QStringLiteral("告辭")] = QStringLiteral("「上船時站穩啊！」");
    addCommonAliases(ben);
    ben.suggestedKeywords = { QStringLiteral("姓名"), QStringLiteral("職業"), QStringLiteral("傳聞"), QStringLiteral("告辭") };
    ben.lookDescription = QStringLiteral("皮膚黝黑的老漁夫，戴著破舊船帽，目光沉穩。");
    z.npcs.append(ben);

    // Portals
    z.portals.append({ 13, 19, QStringLiteral("mistveil"), 12, 17, QString(), QString(),
                       QStringLiteral("乘渡輪前往「霧紗聖島」。") });
    z.portals.append({ 27, 10, QStringLiteral("ironcrest"), 2, 10,
                       QStringLiteral("marta_cured"),
                       QStringLiteral("瑪塔姨媽仍病重在床，先乘渡輪去「霧紗聖島」取回晨星靈藥再東行吧！"),
                       QStringLiteral("沿東路前往「鐵冠城」。") });

    // Stacked Ultima VI objects (transparently composited over floors and furniture)
    z.objects.append({ QStringLiteral("hw_feast"), QStringLiteral("table_feast"), 5, 3, 2, -7, false, false, QColor(),
                       QStringLiteral("木桌上擺著剛出爐的麵包與麥酒杯。") });
    z.objects.append({ QStringLiteral("hw_candle"), QStringLiteral("candelabra"), 6, 5, 2, -6, false, true, QColor(255, 198, 96),
                       QStringLiteral("吧台上的三叉黃銅燭台，映出溫暖燭光。") });
    z.objects.append({ QStringLiteral("hw_barrel1"), QStringLiteral("barrel"), 4, 4, 1, 0, false, false, QColor(),
                       QStringLiteral("裝滿望港海鹽與麥芽的橡木桶。") });
    z.objects.append({ QStringLiteral("hw_sack1"), QStringLiteral("sack"), 4, 5, 1, 0, false, false, QColor(),
                       QStringLiteral("鼓鼓的亞麻麵粉袋。") });
    z.objects.append({ QStringLiteral("hw_anvil"), QStringLiteral("anvil"), 20, 2, 1, 0, false, false, QColor(),
                       QStringLiteral("格倫鐵匠日夜錘煉的鑄鐵鐵砧。") });
    z.objects.append({ QStringLiteral("hw_wrack"), QStringLiteral("weapon_rack"), 22, 2, 1, 0, false, false, QColor(),
                       QStringLiteral("整齊陳列著長劍與槍戟的武器架。") });
    z.objects.append({ QStringLiteral("hw_scrolls"), QStringLiteral("table_scrolls"), 21, 3, 2, -6, false, false, QColor(),
                       QStringLiteral("鐵舖櫃台上的帳冊與羽毛筆。") });
    z.objects.append({ QStringLiteral("hw_crate1"), QStringLiteral("crate"), 12, 15, 1, 0, false, false, QColor(),
                       QStringLiteral("準備運往霧紗聖島的補給木箱。") });
    z.objects.append({ QStringLiteral("hw_barrel2"), QStringLiteral("barrel"), 14, 15, 1, 0, false, false, QColor(),
                       QStringLiteral("綁著鐵箍的碼頭淡水桶。") });
    z.objects.append({ QStringLiteral("hw_banner_l"), QStringLiteral("banner_blue"), 11, 7, 1, 0, false, false, QColor(),
                       QStringLiteral("望港村的海藍紋章旗幟。") });
    z.objects.append({ QStringLiteral("hw_banner_r"), QStringLiteral("banner_blue"), 14, 7, 1, 0, false, false, QColor(),
                       QStringLiteral("望港村的海藍紋章旗幟。") });
    z.objects.append({ QStringLiteral("hw_flower1"), QStringLiteral("flower_bed"), 9, 13, 0, 0, false, false, QColor(),
                       QStringLiteral("盛開的野花叢。") });
    z.objects.append({ QStringLiteral("hw_flower2"), QStringLiteral("flower_bed"), 17, 13, 0, 0, false, false, QColor(),
                       QStringLiteral("盛開的野花叢。") });
    z.objects.append({ QStringLiteral("hw_plant1"), QStringLiteral("potted_plant"), 19, 13, 1, 0, false, false, QColor(),
                       QStringLiteral("村莊庭園的蕨類陶盆。") });

    inferGroundTiles(z);
    return z;
}

MapZone createMistveil() {
    // 26 x 20
    const QStringList rows = {
        "WWWWWWWWWWWWWWWWWWWWWWWWWW",
        "WWWWWWWW~~UUUUUU~~WWWWWWWW",
        "WWWWWW~~..HCuuuH..~~WWWWWW",
        "WWWW~~..T.HuuuuH.T..~~WWWW",
        "WWW~~.M...HuuuuH...M.~~WWW",
        "WW~~..,...HHH+HH..,...~~WW",
        "WW~.T.....::XX::.....T.~WW",
        "WW~....f..::XX::..f....~WW",
        "WW~.T.:::::ssss:::::.T.~WW",
        "WW~...:::::ssss:::::...~WW",
        "WW~..M.::..:**:..::.M..~WW",
        "WW~....::..::::..::....~WW",
        "WW~.T..::,......,::..T.~WW",
        "WW~....,::::::::::,....~WW",
        "WWW~......::::::......~WWW",
        "WWW~~..aa.::pp::.aa..~~WWW",
        "WWWW~~~...::pp::...~~~WWWW",
        "WWWWWWWW~~::VV::~~WWWWWWWW",
        "WWWWWWWWWW~~OO~~WWWWWWWWWW",
        "WWWWWWWWWWWWWWWWWWWWWWWWWW"
    };
    MapZone z = buildZone(
        QStringLiteral("mistveil"),
        QStringLiteral("霧紗聖島"),
        QStringLiteral("Mistveil Isle — 迷霧與月石之聖域"),
        false, 8, rows);

    z.setTile(12, 17, TileType::Pier); z.setTile(13, 17, TileType::Boat);
    z.setTile(12, 18, TileType::Portal); z.setTile(13, 18, TileType::Portal);
    z.setTile(12, 6, TileType::MistBarrier); z.setTile(13, 6, TileType::MistBarrier);
    z.setTile(12, 7, TileType::MistBarrier); z.setTile(13, 7, TileType::MistBarrier);
    z.setTile(13, 5, TileType::DoorClosed);
    // Four Moonstone statues
    z.setTile(6, 4, TileType::MoonStatueOff);
    z.setTile(19, 4, TileType::MoonStatueOff);
    z.setTile(5, 10, TileType::MoonStatueOff);
    z.setTile(20, 10, TileType::MoonStatueOff);

    z.chests.append({ 11, 2, { QStringLiteral("moon_circlet"), QStringLiteral("mana_potion") }, 60, false,
                      QStringLiteral("蓮華聖殿的供奉銀箱。") });

    // Mild monsters guarding the paths
    z.monsters.append({ QStringLiteral("mv_sprite1"), QStringLiteral("荊棘妖精"), QStringLiteral("bramble_sprite"),
                        7, 12, 32, 32, 9, 2, 28, 18, 4, 0, true, true, QString(), QStringLiteral("healing_potion"),
                        QStringLiteral("由霧氣與尖刺凝成的島嶼小精怪。") });
    z.monsters.append({ QStringLiteral("mv_sprite2"), QStringLiteral("荊棘妖精"), QStringLiteral("bramble_sprite"),
                        18, 12, 32, 32, 9, 2, 28, 18, 4, 0, true, true, QString(), QString(),
                        QStringLiteral("守衛月石雕像的狂躁花精。") });

    // NPC: High Priestess Evelyn
    NPC evelyn;
    evelyn.id = QStringLiteral("evelyn");
    evelyn.name = QStringLiteral("艾芙琳大祭司");
    evelyn.role = QStringLiteral("蓮華聖殿守護者");
    evelyn.spriteId = QStringLiteral("priestess");
    evelyn.portraitId = QStringLiteral("evelyn");
    evelyn.x = 12; evelyn.y = 3;
    evelyn.greeting = QStringLiteral("「能點亮四座月石雕像來到這裡……你就是望港村的羅溫吧？萊拉已等候你多時。」");
    evelyn.keywords[QStringLiteral("姓名")] = QStringLiteral("「我是艾芙琳，世代守護月裔血脈的祭司。」");
    evelyn.keywords[QStringLiteral("職業")] = QStringLiteral("「守望蓮華聖殿，庇護萊拉不受蝕月教團染指。」");
    evelyn.keywords[QStringLiteral("靈藥")] = QStringLiteral("「這瓶『晨星靈藥』拿去救治瑪塔吧。蝕月教團很快會來襲，請帶萊拉一起離開！」");
    evelyn.keywords[QStringLiteral("傳聞")] = QStringLiteral("「教團的大審判官馬拉科爾正試圖喚醒深淵海獸，唯有星劍與月裔之力能阻止他。」");
    evelyn.keywords[QStringLiteral("告辭")] = QStringLiteral("「願雙月庇佑你們，孩子。」");
    evelyn.aliases[QStringLiteral("elixir")] = QStringLiteral("靈藥");
    addCommonAliases(evelyn);
    evelyn.suggestedKeywords = { QStringLiteral("姓名"), QStringLiteral("靈藥"), QStringLiteral("傳聞"), QStringLiteral("職業"), QStringLiteral("告辭") };
    evelyn.specialTrigger = QStringLiteral("evelyn");
    evelyn.lookDescription = QStringLiteral("銀髮高髻的慈祥長老，手持散發柔和月暈的法杖。");
    z.npcs.append(evelyn);

    // NPC: Lyra Sylvanis (recruited here)
    NPC lyra;
    lyra.id = QStringLiteral("lyra");
    lyra.name = QStringLiteral("萊拉·希爾瓦尼斯");
    lyra.role = QStringLiteral("月裔聖女");
    lyra.spriteId = QStringLiteral("lyra");
    lyra.portraitId = QStringLiteral("lyra");
    lyra.x = 14; lyra.y = 3;
    lyra.greeting = QStringLiteral("「你終於來了……我感覺到體內的妖靈血脈在呼喚。請帶我一起同行，去拯救瑪塔姨媽吧！」");
    lyra.keywords[QStringLiteral("姓名")] = QStringLiteral("「我叫萊拉·希爾瓦尼斯，自幼在霧紗聖島長大。」");
    lyra.keywords[QStringLiteral("職業")] = QStringLiteral("「我能施展『晨曦聖療』與『霜華新星』，希望能替你療傷解厄。」");
    lyra.keywords[QStringLiteral("同行")] = QStringLiteral("「我願意隨你前往艾瑟蘭各地！請先與大祭司索取『晨星靈藥』，我們就出發吧！」");
    lyra.keywords[QStringLiteral("傳聞")] = QStringLiteral("「我常夢見一座沉沒於黑海中的古神殿……以及雙月被血色吞噬的景象。」");
    lyra.keywords[QStringLiteral("告辭")] = QStringLiteral("「羅溫，我就在你身旁。」");
    lyra.aliases[QStringLiteral("join")] = QStringLiteral("同行");
    addCommonAliases(lyra);
    lyra.suggestedKeywords = { QStringLiteral("姓名"), QStringLiteral("同行"), QStringLiteral("職業"), QStringLiteral("傳聞"), QStringLiteral("告辭") };
    lyra.specialTrigger = QStringLiteral("lyra");
    lyra.lookDescription = QStringLiteral("藍髮空靈的少女，眉心戴著微光月石冠飾，眼眸宛如星湖。");
    z.npcs.append(lyra);

    // Portal back to Harborwatch
    z.portals.append({ 12, 18, QStringLiteral("harborwatch"), 13, 17, QString(), QString(),
                       QStringLiteral("搭渡輪返回「望港村」。") });
    z.portals.append({ 13, 18, QStringLiteral("harborwatch"), 13, 17, QString(), QString(),
                       QStringLiteral("搭渡輪返回「望港村」。") });

    // Stacked Ultima VI objects
    z.objects.append({ QStringLiteral("mv_shelf"), QStringLiteral("bookshelf"), 14, 2, 1, 0, false, false, QColor(),
                       QStringLiteral("擺滿古月裔典籍的橡木書架。") });
    z.objects.append({ QStringLiteral("mv_plant1"), QStringLiteral("potted_plant"), 11, 4, 1, 0, false, false, QColor(),
                       QStringLiteral("聖殿內的月光蕨盆栽。") });
    z.objects.append({ QStringLiteral("mv_plant2"), QStringLiteral("potted_plant"), 14, 4, 1, 0, false, false, QColor(),
                       QStringLiteral("聖殿內的月光蕨盆栽。") });
    z.objects.append({ QStringLiteral("mv_banner_l"), QStringLiteral("banner_blue"), 11, 5, 1, 0, false, false, QColor(),
                       QStringLiteral("蓮華聖殿的雙月旌旗。") });
    z.objects.append({ QStringLiteral("mv_banner_r"), QStringLiteral("banner_blue"), 14, 5, 1, 0, false, false, QColor(),
                       QStringLiteral("蓮華聖殿的雙月旌旗。") });
    z.objects.append({ QStringLiteral("mv_flower1"), QStringLiteral("flower_bed"), 9, 9, 0, 0, false, false, QColor(),
                       QStringLiteral("聖島霧氣滋養的繁花。") });
    z.objects.append({ QStringLiteral("mv_flower2"), QStringLiteral("flower_bed"), 16, 9, 0, 0, false, false, QColor(),
                       QStringLiteral("聖島霧氣滋養的繁花。") });

    inferGroundTiles(z);
    return z;
}

MapZone createIroncrest() {
    // 28 x 22
    const QStringList rows = {
        "############################",
        "#..RRRRRR..cccccc..RRRRRR..#",
        "#..HwwwwH..cccccc..HwwwCH..#",
        "#..Hw==wH..cccccc..HwBBwH..#",
        "#..H+HHHH..cccccc..HHH+HH..#",
        "#..::::::..cccccc..::::::..#",
        "#..cccccc##cccccc##cccccc..#",
        "#..cccccc#srrrrrrs#cccccc..#",
        "#..cccccc#srrrrrrs#cccccc..#",
        ":::::::::+srrrrrrs+:::::::::",
        "O::::::::csrrrrrrsc::::::::O",
        ":::::::::+srrrrrrs+:::::::::",
        "#..cccccc#srrrrrrs#cccccc..#",
        "#..cccccc#ssssssss#cccccc..#",
        "#..cccccc####++####cccccc..#",
        "#..::::::..:c**c:..::::::..#",
        "#..T.::::..cccccc..::::.T..#",
        "#....::::..::::::..::::....#",
        "#..f.::::..:!::::..::::.f..#",
        "#..........................#",
        "#..TT..................TT..#",
        "############################"
    };
    MapZone z = buildZone(
        QStringLiteral("ironcrest"),
        QStringLiteral("鐵冠城"),
        QStringLiteral("Ironcrest City — 騎士比武與鍛造之都"),
        false, 9, rows);

    z.setTile(0, 10, TileType::Portal);
    z.setTile(27, 10, TileType::Portal);
    z.setTile(1, 10, TileType::Path);
    z.setTile(26, 10, TileType::Path);
    z.setTile(9, 9, TileType::DoorOpen);
    z.setTile(18, 9, TileType::DoorOpen);
    z.setTile(9, 11, TileType::DoorOpen);
    z.setTile(18, 11, TileType::DoorOpen);

    z.chests.append({ 23, 2, { QStringLiteral("mana_potion"), QStringLiteral("healing_potion") }, 80, false,
                      QStringLiteral("旅店客房遺落的旅人錢箱。") });

    z.signs.append({ 12, 18, QStringLiteral("中央為范斯家族比武擂台；西往望港村，東入「低語之森」。") });

    // Merchant
    NPC merchant;
    merchant.id = QStringLiteral("ic_merchant");
    merchant.name = QStringLiteral("阿爾伯特軍需官");
    merchant.role = QStringLiteral("鐵冠市集商人");
    merchant.spriteId = QStringLiteral("merchant");
    merchant.portraitId = QStringLiteral("merchant");
    merchant.x = 5; merchant.y = 3;
    merchant.greeting = QStringLiteral("「鐵冠城最精良的鋼鐵裝備都在這！準備深入低語之森了嗎？」");
    merchant.keywords[QStringLiteral("姓名")] = QStringLiteral("「阿爾伯特，范斯家族的御用軍需官。」");
    merchant.keywords[QStringLiteral("職業")] = QStringLiteral("「販售高階武器、鎖子甲與各式靈藥。」");
    merchant.keywords[QStringLiteral("傳聞")] = QStringLiteral("「低語之森深處的月井洞窟近期出現邪惡蛇妖，城主懸賞重金卻無人敢闖。」");
    merchant.keywords[QStringLiteral("告辭")] = QStringLiteral("「願榮光與你同在。」");
    addCommonAliases(merchant);
    merchant.suggestedKeywords = { QStringLiteral("姓名"), QStringLiteral("職業"), QStringLiteral("傳聞"), QStringLiteral("告辭") };
    merchant.shopItemIds = {
        QStringLiteral("healing_potion"),
        QStringLiteral("mana_potion"),
        QStringLiteral("torch"),
        QStringLiteral("knight_longsword"),
        QStringLiteral("chainmail_hauberk"),
        QStringLiteral("kite_shield"),
        QStringLiteral("steel_helm")
    };
    merchant.lookDescription = QStringLiteral("精明幹練的軍火商人，櫃台上擺滿鋥亮的長劍與盾牌。");
    z.npcs.append(merchant);

    // Arena Herald / Lady Seraphina Vance (before duel)
    NPC sera;
    sera.id = QStringLiteral("seraphina_npc");
    sera.name = QStringLiteral("瑟拉菲娜·范斯女爵");
    sera.role = QStringLiteral("鐵冠城劍爵千金");
    sera.spriteId = QStringLiteral("seraphina");
    sera.portraitId = QStringLiteral("seraphina");
    sera.x = 13; sera.y = 9;
    sera.greeting = QStringLiteral("「哼，又一個想挑戰本小姐擂台的冒險者？要我與你們同行，先用劍證明你的實力吧！」");
    sera.keywords[QStringLiteral("姓名")] = QStringLiteral("「記清楚了，我是鐵冠城范斯家族的瑟拉菲娜！」");
    sera.keywords[QStringLiteral("職業")] = QStringLiteral("「騎士劍爵與銀鞭決鬥家。無人能在擂台上勝過我三回合。」");
    sera.keywords[QStringLiteral("比武")] = QStringLiteral("「好膽識！這場只是點到為止的切磋——接招吧！」");
    sera.keywords[QStringLiteral("傳聞")] = QStringLiteral("「蝕月教團抓走了我的舊友，我也正想去低語之森查個水落石出。」");
    sera.keywords[QStringLiteral("告辭")] = QStringLiteral("「膽小鬼，想好再回來挑戰！」");
    sera.aliases[QStringLiteral("duel")] = QStringLiteral("比武");
    sera.aliases[QStringLiteral("fight")] = QStringLiteral("比武");
    addCommonAliases(sera);
    sera.suggestedKeywords = { QStringLiteral("姓名"), QStringLiteral("比武"), QStringLiteral("傳聞"), QStringLiteral("職業"), QStringLiteral("告辭") };
    sera.specialTrigger = QStringLiteral("seraphina_duel");
    sera.lookDescription = QStringLiteral("紅髮飛揚、英氣逼人的貴族少女，腰佩鑲金長劍與銀光長鞭。");
    z.npcs.append(sera);

    // Guard
    NPC guard;
    guard.id = QStringLiteral("ic_guard");
    guard.name = QStringLiteral("鐵冠城衛兵");
    guard.role = QStringLiteral("城門守衛");
    guard.spriteId = QStringLiteral("guard");
    guard.portraitId = QStringLiteral("guard");
    guard.x = 24; guard.y = 9;
    guard.greeting = QStringLiteral("「東門外就是『低語之森』，夜裡狼群與蝕月教徒出沒，務必帶足火把。」");
    guard.keywords[QStringLiteral("姓名")] = QStringLiteral("「馬庫斯衛士。」");
    guard.keywords[QStringLiteral("職業")] = QStringLiteral("「守衛東門，防範魔物與異端教徒。」");
    guard.keywords[QStringLiteral("傳聞")] = QStringLiteral("「聽說月井洞窟裡有兩支鐵閘拉桿，要全部扳開才能見到蛇妖守衛。」");
    guard.keywords[QStringLiteral("告辭")] = QStringLiteral("「小心行事。」");
    addCommonAliases(guard);
    guard.suggestedKeywords = { QStringLiteral("姓名"), QStringLiteral("傳聞"), QStringLiteral("告辭") };
    guard.lookDescription = QStringLiteral("披著鐵冠徽記鎖甲的守衛，神情戒備。");
    z.npcs.append(guard);

    // Portals
    z.portals.append({ 0, 10, QStringLiteral("harborwatch"), 25, 10, QString(), QString(),
                       QStringLiteral("返回「望港村」。") });
    z.portals.append({ 27, 10, QStringLiteral("whispering_woods"), 2, 10, QString(), QString(),
                       QStringLiteral("東行進入「低語之森與月井洞窟」。") });

    // Stacked Ultima VI objects
    z.objects.append({ QStringLiteral("ic_banner_l"), QStringLiteral("banner_red"), 10, 7, 1, 0, false, false, QColor(),
                       QStringLiteral("鐵冠范斯家族的赤金戰旗。") });
    z.objects.append({ QStringLiteral("ic_banner_r"), QStringLiteral("banner_red"), 17, 7, 1, 0, false, false, QColor(),
                       QStringLiteral("鐵冠范斯家族的赤金戰旗。") });
    z.objects.append({ QStringLiteral("ic_rack"), QStringLiteral("weapon_rack"), 4, 2, 1, 0, false, false, QColor(),
                       QStringLiteral("軍需官陳列的鐵冠制式武器架。") });
    z.objects.append({ QStringLiteral("ic_anvil"), QStringLiteral("anvil"), 6, 2, 1, 0, false, false, QColor(),
                       QStringLiteral("用於修補盔甲的重型鐵砧。") });
    z.objects.append({ QStringLiteral("ic_scrolls"), QStringLiteral("table_scrolls"), 6, 3, 2, -6, false, false, QColor(),
                       QStringLiteral("記載軍備與比武名冊的卷軸。") });
    z.objects.append({ QStringLiteral("ic_candle"), QStringLiteral("candelabra"), 21, 2, 2, 0, false, true, QColor(255, 198, 96),
                       QStringLiteral("旅店客房內的黃銅燭台。") });

    inferGroundTiles(z);
    return z;
}

MapZone createWhisperingWoods() {
    // 30 x 22
    const QStringList rows = {
        "PPPPPPPPPPPPPPPPPPPPPPPPPPPPPP",
        "PT..T..P,,..T..PDDDDDDDDDDDDDP",
        "P...f..:::::...PDDiDDDDDDiDDDP",
        "P..P...::,::..TPDdddddddddddDP",
        "P..T...::C::...PDdlDddddddldDP",
        "P......:::::...PDDDDdDDDDdDDDP",
        "P.,....:::::..PPDDddddddddddDP",
        "P....T..:::...PPDDdddDDDDdddDP",
        "P..f....:::...PPDddddDddDdddDP",
        ":::::::.:::....+DddddDGGDdddDP",
        "O::::::::::..PPPDddddDddDdddDP",
        ":::::::.:::..PPPDddddDddDdddDP",
        "P..T....:::...PPDdddddddddddDP",
        "P...,...::::..PPDDdDDddddDDdDP",
        "P..f.:::::::..PPDDidDddddDidDP",
        "P....:::::::.>PPDDddDddddDddDP",
        "P..P..:::::..PPPDDddDddddDddDP",
        "P..T..f::::..PPPDDddDddddDddDP",
        "P..C...::::..PPPDDddddO>ddddDP",
        "P..P...::::..PPPDDDDDDDDDDDDDP",
        "PPPPPPPPPPPPPPPPPPPPPPPPPPPPPP",
        "PPPPPPPPPPPPPPPPPPPPPPPPPPPPPP"
    };
    MapZone z = buildZone(
        QStringLiteral("whispering_woods"),
        QStringLiteral("低語之森與月井洞窟"),
        QStringLiteral("Whispering Woods & Moonwell Cavern"),
        true, 5, rows);

    z.setTile(0, 10, TileType::Portal);
    z.setTile(1, 10, TileType::Path);
    z.setTile(15, 9, TileType::DoorClosed);
    // Cavern entrance & stairs connection visually clear
    z.setTile(13, 15, TileType::Path);
    // Portcullis blocking boss room
    z.setTile(22, 9, TileType::PortcullisClosed);
    z.setTile(23, 9, TileType::PortcullisClosed);
    // The gate passage is the only way into the boss room: open it to the hall above,
    // and wall off the side corridors on both sides of the room.
    z.setTile(22, 7, TileType::DarkFloor);
    z.setTile(23, 7, TileType::DarkFloor);
    for (int y : { 12, 18 }) {
        z.setTile(20, y, TileType::DungeonWall);
        z.setTile(25, y, TileType::DungeonWall);
    }
    // Ensure path from door into cavern
    for (int x = 16; x <= 26; ++x) z.setTile(x, 3, TileType::DarkFloor);
    for (int y = 5; y <= 14; ++y) z.setTile(18, y, TileType::DarkFloor);
    for (int y = 5; y <= 14; ++y) z.setTile(26, y, TileType::DarkFloor);
    // Levers, at the top of both corridors
    z.setTile(18, 4, TileType::LeverOff);
    z.setTile(26, 4, TileType::LeverOff);
    // Outer corridor connects to door
    z.setTile(11, 9, TileType::Path); z.setTile(12, 9, TileType::Path);
    z.setTile(13, 9, TileType::Path); z.setTile(14, 9, TileType::Path);
    z.setTile(16, 9, TileType::DarkFloor); z.setTile(17, 9, TileType::DarkFloor);
    // Exit portal inside cavern lower chamber
    z.setTile(22, 18, TileType::Portal);
    z.setTile(23, 18, TileType::StairsDown);

    // Chests
    z.chests.append({ 9, 4, { QStringLiteral("healing_potion"), QStringLiteral("torch") }, 55, false,
                      QStringLiteral("獵人遺留於林間的補給箱。") });
    z.chests.append({ 3, 18, { QStringLiteral("silver_ring") }, 90, false,
                      QStringLiteral("林中隱密石龕裡的古銀戒。") });

    // Monsters
    z.monsters.append({ QStringLiteral("ww_wolf1"), QStringLiteral("荒原惡狼"), QStringLiteral("dire_wolf"),
                        7, 7, 44, 44, 13, 4, 38, 22, 5, 0, true, true, QString(), QString(),
                        QStringLiteral("雙眼赤紅的巨型森林灰狼。") });
    z.monsters.append({ QStringLiteral("ww_cult1"), QStringLiteral("蝕月斥候"), QStringLiteral("cult_acolyte"),
                        12, 12, 52, 52, 15, 5, 45, 30, 5, 0, true, true, QString(), QStringLiteral("mana_potion"),
                        QStringLiteral("在林間佈設伏兵的蝕月教徒。") });
    z.monsters.append({ QStringLiteral("ww_warden"), QStringLiteral("蛇妖守衛"), QStringLiteral("serpent_warden"),
                        22, 12, 108, 108, 20, 7, 110, 90, 5, 0, true, true, QStringLiteral("serpent_warden"),
                        QStringLiteral("seal_key"),
                        QStringLiteral("盤踞月井洞窟的半人巨蛇守衛，身上攜帶著「鎮魔塔鑰」。") });

    // Portals
    z.portals.append({ 0, 10, QStringLiteral("ironcrest"), 25, 10, QString(), QString(),
                       QStringLiteral("返回「鐵冠城」。") });
    z.portals.append({ 22, 18, QStringLiteral("spire_of_seals"), 14, 18,
                       QStringLiteral("serpent_defeated"),
                       QStringLiteral("前方散發強大封印之力，必須先擊敗「蛇妖守衛」取得鎮魔塔鑰！"),
                       QStringLiteral("步下石階前往「鎮魔高塔」。") });
    z.portals.append({ 23, 18, QStringLiteral("spire_of_seals"), 14, 18,
                       QStringLiteral("serpent_defeated"),
                       QStringLiteral("前方散發強大封印之力，必須先擊敗「蛇妖守衛」取得鎮魔塔鑰！"),
                       QStringLiteral("步下石階前往「鎮魔高塔」。") });

    // Stacked Ultima VI objects
    z.objects.append({ QStringLiteral("ww_bones1"), QStringLiteral("bones"), 19, 6, 0, 0, false, false, QColor(),
                       QStringLiteral("散落於洞窟石地上的陳舊白骨。") });
    z.objects.append({ QStringLiteral("ww_bones2"), QStringLiteral("bones"), 24, 12, 0, 0, false, false, QColor(),
                       QStringLiteral("前任冒險者遺留的遺骸。") });
    z.objects.append({ QStringLiteral("ww_brazier"), QStringLiteral("brazier"), 21, 14, 1, 0, false, true, QColor(255, 178, 72),
                       QStringLiteral("洞窟深處仍燃燒著的鐵製火盆。") });

    inferGroundTiles(z);
    return z;
}

MapZone createSpireOfSeals() {
    // 28 x 22
    const QStringList rows = {
        "DDDDDDDDDDDDDDDDDDDDDDDDDDDD",
        "DDiDDDDDDDDDDODDDDDDDDDDDiDD",
        "DDdddddddddddOddddddddddddDD",
        "DDddDDDDdddddOddddddDDDDddDD",
        "DDddDddDdddXXOXXddddDddDddDD",
        "DDddDddDdddXXXXXddddDddDddDD",
        "DDddDddDdddsssssddddDddDddDD",
        "DDddDddDddds***sddddDddDddDD",
        "DDiDDDDDdddsssssddddDDDDDiDD",
        "DDddddddddddddddddddddddddDD",
        "DDdd7dddddddd7dddddddd7dddDD",
        "DDddddddddddddddddddddddddDD",
        "DDddDDDDDdddddddddddDDDDddDD",
        "DDddDdddDdddddddddddDddDddDD",
        "DDiDDDDDDdddddddddddDDDDDiDD",
        "DDddddddddddd*ddddddddddddDD",
        "DDddddddddddddddddddddddddDD",
        "DDddCddddddddddddddddddCddDD",
        "DDdddddddddd<O<dddddddddddDD",
        "DDiDDDDDDDDDDODDDDDDDDDDDiDD",
        "DDDDDDDDDDDDDDDDDDDDDDDDDDDD",
        "DDDDDDDDDDDDDDDDDDDDDDDDDDDD"
    };
    MapZone z = buildZone(
        QStringLiteral("spire_of_seals"),
        QStringLiteral("鎮魔高塔"),
        QStringLiteral("Spire of Seals — 七星封印之塔"),
        true, 5, rows);

    // Three Seven-Star Pillars
    z.setTile(4, 10, TileType::SevenStarPillarOff);
    z.setTile(13, 10, TileType::SevenStarPillarOff);
    z.setTile(22, 10, TileType::SevenStarPillarOff);
    // Mist/seal barrier blocking upper Archon chamber, across the whole width of the hall
    for (int x = 8; x <= 19; ++x) {
        z.setTile(x, 4, TileType::MistBarrier);
        z.setTile(x, 5, TileType::DarkFloor);
    }
    z.setTile(13, 1, TileType::Portal);
    z.setTile(13, 2, TileType::DarkFloor);
    z.setTile(13, 3, TileType::DarkFloor);
    z.setTile(13, 4, TileType::MistBarrier);
    z.setTile(13, 18, TileType::Portal);
    z.setTile(14, 18, TileType::StairsUp);
    z.setTile(12, 18, TileType::DarkFloor);

    // Chests with high-tier gear
    z.chests.append({ 4, 17, { QStringLiteral("astral_greatsword") }, 120, false,
                      QStringLiteral("古代星劍修會封存的聖劍匣。") });
    z.chests.append({ 23, 17, { QStringLiteral("seraphic_circlet"), QStringLiteral("healing_potion") }, 100, false,
                      QStringLiteral("月裔大祭司留下的聖輝匣。") });

    // NPC: Trapped Sage Spirit
    NPC soul;
    soul.id = QStringLiteral("spire_soul");
    soul.name = QStringLiteral("被困的星穹賢靈");
    soul.role = QStringLiteral("上古守塔靈魂");
    soul.spriteId = QStringLiteral("soul");
    soul.portraitId = QStringLiteral("soul");
    soul.x = 12; soul.y = 14;
    soul.greeting = QStringLiteral("「旅人……馬拉科爾篡改了這座高塔的七星陣。啟動三座『七星封印柱』，即可解除北方的封鎖。」");
    soul.keywords[QStringLiteral("姓名")] = QStringLiteral("「我曾是築塔星術師西爾凡，死後魂魄仍守護著此地。」");
    soul.keywords[QStringLiteral("職業")] = QStringLiteral("「看守七星封印，等待攜帶星劍與妖靈血脈的繼承者。」");
    soul.keywords[QStringLiteral("封印")] = QStringLiteral("「東西中三座『七星封印柱』位於中層大殿，以【互動 U】全部共鳴即可。」");
    soul.keywords[QStringLiteral("傳聞")] = QStringLiteral("「北門後駐守著蝕月大執事；擊敗他便可直抵終點——蝕月古神殿。」");
    soul.keywords[QStringLiteral("告辭")] = QStringLiteral("「去吧，別讓雙月墜落！」");
    soul.aliases[QStringLiteral("seal")] = QStringLiteral("封印");
    addCommonAliases(soul);
    soul.suggestedKeywords = { QStringLiteral("姓名"), QStringLiteral("封印"), QStringLiteral("傳聞"), QStringLiteral("告辭") };
    soul.lookDescription = QStringLiteral("漂浮在幽暗空氣中的青色靈體，眼神充滿哀愁與希冀。");
    z.npcs.append(soul);

    // Monsters
    z.monsters.append({ QStringLiteral("sp_wraith1"), QStringLiteral("地宮怨靈"), QStringLiteral("crypt_wraith"),
                        8, 12, 62, 62, 16, 5, 58, 40, 5, 0, true, true, QString(), QStringLiteral("mana_potion"),
                        QStringLiteral("飄蕩在封印高塔中的寒霜怨靈。") });
    z.monsters.append({ QStringLiteral("sp_gargoyle1"), QStringLiteral("石像魔"), QStringLiteral("gargoyle"),
                        19, 12, 74, 74, 18, 8, 66, 48, 5, 0, true, true, QString(), QStringLiteral("healing_potion"),
                        QStringLiteral("覆滿黑曜石紋路的魔塔守衛。") });
    z.monsters.append({ QStringLiteral("sp_archon"), QStringLiteral("蝕月大執事"), QStringLiteral("inquisitor_archon"),
                        13, 3, 145, 145, 24, 9, 160, 140, 5, 0, true, true, QStringLiteral("inquisitor_archon"),
                        QStringLiteral("eclipse_crest"),
                        QStringLiteral("馬拉科爾麾下的首席審判官，身披染血聖袍。") });

    // Portals
    z.portals.append({ 13, 18, QStringLiteral("whispering_woods"), 22, 17, QString(), QString(),
                       QStringLiteral("返回「月井洞窟」。") });
    z.portals.append({ 13, 1, QStringLiteral("sunken_temple"), 13, 18,
                       QStringLiteral("archon_defeated"),
                       QStringLiteral("傳送陣仍在蝕月大執事的控制中，先擊敗他吧！"),
                       QStringLiteral("踏入傳送光陣前往終章「蝕月古神殿」。") });

    // Stacked Ultima VI objects
    z.objects.append({ QStringLiteral("sp_rune1"), QStringLiteral("cracked_rune"), 4, 11, 0, 0, false, false, QColor(),
                       QStringLiteral("刻於七星封印柱前的古老星陣。") });
    z.objects.append({ QStringLiteral("sp_rune2"), QStringLiteral("cracked_rune"), 13, 11, 0, 0, false, false, QColor(),
                       QStringLiteral("刻於七星封印柱前的古老星陣。") });
    z.objects.append({ QStringLiteral("sp_rune3"), QStringLiteral("cracked_rune"), 22, 11, 0, 0, false, false, QColor(),
                       QStringLiteral("刻於七星封印柱前的古老星陣。") });
    z.objects.append({ QStringLiteral("sp_brazier_l"), QStringLiteral("brazier"), 11, 7, 1, 0, false, true, QColor(255, 178, 72),
                       QStringLiteral("鎮魔大殿內的青銅火盆。") });
    z.objects.append({ QStringLiteral("sp_brazier_r"), QStringLiteral("brazier"), 15, 7, 1, 0, false, true, QColor(255, 178, 72),
                       QStringLiteral("鎮魔大殿內的青銅火盆。") });
    z.objects.append({ QStringLiteral("sp_bones"), QStringLiteral("bones"), 9, 13, 0, 0, false, false, QColor(),
                       QStringLiteral("高塔守衛留下的枯骨。") });

    inferGroundTiles(z);
    return z;
}

MapZone createSunkenTemple() {
    // 28 x 22
    const QStringList rows = {
        "WWWWWWWWWWWWWWWWWWWWWWWWWWWW",
        "WWWLDDDDDDDDDDDDDDDDDDDDLWWW",
        "WWWDddddddddAAAAddddddddDWWW",
        "WWWDddddddddAAAAddddddddDWWW",
        "WWWDddidddddrrrrdddddiDDDWwW",
        "WWWDddddddddrrrrddddddddDWWW",
        "WWWDddddddddrrrrddddddddDWWW",
        "WWLWWWWW~~~~bbbb~~~~WWWWWLWW",
        "WWWWWWWW~~~~bbbb~~~~WWWWWWWW",
        "WWWWWWWW~~~~bbbb~~~~WWWWWWWW",
        "WWWDddddddddrrrrddddddddDWWW",
        "WWWDddidddddrrrrdddddiDDDWwW",
        "WWWDddddddddrrrrddddddddDWWW",
        "WWWDddddddddddddddddddddDWWW",
        "WWWDddCddddd*ss*dddddCddDWWW",
        "WWWDddddddddssssddddddddDWWW",
        "WWWDddddddddssssddddddddDWWW",
        "WWWDddddddddssssddddddddDWWW",
        "WWWDddddddddsOOsddddddddDWWW",
        "WWWDDDDDDDDDDDDDDDDDDDDDDWWW",
        "WWWWWWWWWWWWWWWWWWWWWWWWWWWW",
        "WWWWWWWWWWWWWWWWWWWWWWWWWWWW"
    };
    MapZone z = buildZone(
        QStringLiteral("sunken_temple"),
        QStringLiteral("蝕月古神殿"),
        QStringLiteral("Sunken Temple of the Eclipse — 終局祭壇"),
        true, 7, rows);

    // Fix typo tiles cleanly
    z.setTile(25, 4, TileType::DeepWater);
    z.setTile(25, 11, TileType::DeepWater);
    z.setTile(13, 18, TileType::Portal);
    z.setTile(14, 18, TileType::Portal);
    z.setTile(13, 2, TileType::Altar);
    z.setTile(14, 2, TileType::Altar);

    // Supply chests
    z.chests.append({ 6, 14, { QStringLiteral("healing_potion"), QStringLiteral("healing_potion") }, 100, false,
                      QStringLiteral("德魯伊留存的聖療補給箱。") });
    z.chests.append({ 21, 14, { QStringLiteral("mana_potion"), QStringLiteral("mana_potion") }, 100, false,
                      QStringLiteral("泛著星光的魔力補給箱。") });

    // NPC: Pippa Briar (4th party member)
    NPC pippa;
    pippa.id = QStringLiteral("pippa");
    pippa.name = QStringLiteral("皮帕·布萊爾");
    pippa.role = QStringLiteral("林野德魯伊");
    pippa.spriteId = QStringLiteral("pippa");
    pippa.portraitId = QStringLiteral("pippa");
    pippa.x = 12; pippa.y = 16;
    pippa.greeting = QStringLiteral("「哇！你們終於闖進來了！我叫皮帕，森林告訴我你們是來阻止海獸的——讓我加入並替大家回復體力吧！」");
    pippa.keywords[QStringLiteral("姓名")] = QStringLiteral("「皮帕·布萊爾，聽從低語之森的召喚而來！」");
    pippa.keywords[QStringLiteral("職業")] = QStringLiteral("「德魯伊巫女，擅長『翠藤治癒』與『荊棘纏繞』。」");
    pippa.keywords[QStringLiteral("同行")] = QStringLiteral("「太好啦！我會用森林之力幫你們全隊恢復元氣，一起擊敗馬拉科爾！」");
    pippa.keywords[QStringLiteral("傳聞")] = QStringLiteral("「北橋彼端的祭壇上就是大審判官馬拉科爾和深淵海獸。把兩者都擊敗就能重現雙月光輝！」");
    pippa.keywords[QStringLiteral("告辭")] = QStringLiteral("「快跟我一起走吧！」");
    pippa.aliases[QStringLiteral("join")] = QStringLiteral("同行");
    addCommonAliases(pippa);
    pippa.suggestedKeywords = { QStringLiteral("姓名"), QStringLiteral("同行"), QStringLiteral("職業"), QStringLiteral("傳聞"), QStringLiteral("告辭") };
    pippa.specialTrigger = QStringLiteral("pippa");
    pippa.lookDescription = QStringLiteral("眼神明亮的半精靈德魯伊少女，法杖頂端開著翠綠光花。");
    z.npcs.append(pippa);

    // Monsters & Final Bosses
    z.monsters.append({ QStringLiteral("st_elite1"), QStringLiteral("蝕月護教騎士"), QStringLiteral("cult_acolyte"),
                        12, 11, 78, 78, 19, 7, 72, 55, 5, 0, true, true, QString(), QStringLiteral("healing_potion"),
                        QStringLiteral("誓死守衛古神殿長橋的狂熱騎士。") });
    z.monsters.append({ QStringLiteral("st_malakor"), QStringLiteral("大審判官·馬拉科爾"), QStringLiteral("malakor"),
                        11, 3, 180, 180, 26, 10, 250, 250, 6, 0, true, true, QStringLiteral("malakor"), QString(),
                        QStringLiteral("企圖顛覆雙月秩序、擁抱虛無真理的蝕月教主。") });
    z.monsters.append({ QStringLiteral("st_leviathan"), QStringLiteral("深淵海獸"), QStringLiteral("leviathan"),
                        16, 3, 210, 210, 28, 11, 300, 300, 6, 0, true, true, QStringLiteral("leviathan"), QString(),
                        QStringLiteral("沉睡千年的上古水系災厄巨獸，伴隨巨浪怒吼。") });

    // Portal back to Spire
    z.portals.append({ 13, 18, QStringLiteral("spire_of_seals"), 13, 3, QString(), QString(),
                       QStringLiteral("返回「鎮魔高塔」。") });
    z.portals.append({ 14, 18, QStringLiteral("spire_of_seals"), 13, 3, QString(), QString(),
                       QStringLiteral("返回「鎮魔高塔」。") });

    // Stacked Ultima VI objects
    z.objects.append({ QStringLiteral("st_brazier1"), QStringLiteral("brazier"), 10, 3, 1, 0, false, true, QColor(255, 168, 72),
                       QStringLiteral("古神殿祭壇旁的儀式火盆。") });
    z.objects.append({ QStringLiteral("st_brazier2"), QStringLiteral("brazier"), 17, 3, 1, 0, false, true, QColor(255, 168, 72),
                       QStringLiteral("古神殿祭壇旁的儀式火盆。") });
    z.objects.append({ QStringLiteral("st_brazier3"), QStringLiteral("brazier"), 11, 10, 1, 0, false, true, QColor(255, 168, 72),
                       QStringLiteral("指引長橋方向的守殿火盆。") });
    z.objects.append({ QStringLiteral("st_brazier4"), QStringLiteral("brazier"), 16, 10, 1, 0, false, true, QColor(255, 168, 72),
                       QStringLiteral("指引長橋方向的守殿火盆。") });
    z.objects.append({ QStringLiteral("st_rune1"), QStringLiteral("cracked_rune"), 13, 5, 0, 0, false, false, QColor(),
                       QStringLiteral("散發微光的蝕月符陣。") });
    z.objects.append({ QStringLiteral("st_rune2"), QStringLiteral("cracked_rune"), 14, 5, 0, 0, false, false, QColor(),
                       QStringLiteral("散發微光的蝕月符陣。") });

    inferGroundTiles(z);
    return z;
}

} // namespace

namespace WorldData {

QMap<SpellId, Spell> createSpells() {
    QMap<SpellId, Spell> db;
    db[SpellId::AstralSlash] = { SpellId::AstralSlash, QStringLiteral("星落斬"), 7, 0, 34, 4,
                                 SpellTargetType::SingleEnemy, false, QColor(126, 224, 255),
                                 QStringLiteral("醉劍聖親授絕技，凝星芒斬擊單體敵人。") };
    db[SpellId::GaleStep] = { SpellId::GaleStep, QStringLiteral("疾風刃"), 5, 0, 24, 4,
                              SpellTargetType::SingleEnemy, false, QColor(186, 246, 212),
                              QStringLiteral("揮出銳利風刃，消耗極低魔力。") };
    db[SpellId::TempestOfBlades] = { SpellId::TempestOfBlades, QStringLiteral("劍氣風暴"), 14, 0, 30, 5,
                                     SpellTargetType::AllEnemies, false, QColor(246, 218, 108),
                                     QStringLiteral("召喚漫天星劍，重創視野內所有敵人。") };
    db[SpellId::AegisHeal] = { SpellId::AegisHeal, QStringLiteral("晨曦聖療"), 8, 0, 46, 5,
                               SpellTargetType::AllyOrParty, false, QColor(118, 246, 178),
                               QStringLiteral("以月裔聖光為全隊恢復生命值。") };
    db[SpellId::FrostNova] = { SpellId::FrostNova, QStringLiteral("霜華新星"), 12, 0, 28, 5,
                               SpellTargetType::AllEnemies, true, QColor(138, 226, 255),
                               QStringLiteral("釋放寒霜波濤，傷害並短暫凍結所有敵人。") };
    db[SpellId::SilverLash] = { SpellId::SilverLash, QStringLiteral("銀光長鞭"), 7, 0, 32, 4,
                                SpellTargetType::SingleEnemy, true, QColor(248, 232, 168),
                                QStringLiteral("抽擊敵人並使其陷入震懾無法行動。") };
    db[SpellId::GildedBarrage] = { SpellId::GildedBarrage, QStringLiteral("金羽劍雨"), 12, 10, 38, 5,
                                   SpellTargetType::AllEnemies, false, QColor(255, 206, 86),
                                   QStringLiteral("投擲范斯金幣與劍氣，橫掃敵陣（耗 10G）。") };
    db[SpellId::VerdantMend] = { SpellId::VerdantMend, QStringLiteral("翠藤治癒"), 9, 0, 58, 5,
                                 SpellTargetType::AllyOrParty, false, QColor(96, 238, 128),
                                 QStringLiteral("以森林生機大幅治療全體隊友。") };
    db[SpellId::ThornSnare] = { SpellId::ThornSnare, QStringLiteral("荊棘纏繞"), 8, 0, 30, 5,
                                SpellTargetType::SingleEnemy, true, QColor(92, 198, 96),
                                QStringLiteral("召喚藤蔓束縛敵人並造成傷害。") };
    db[SpellId::SeraphicWrath] = { SpellId::SeraphicWrath, QStringLiteral("聖輝審判"), 16, 0, 54, 5,
                                   SpellTargetType::SingleEnemy, false, QColor(255, 240, 152),
                                   QStringLiteral("引動雙月神罰重創強敵。") };
    db[SpellId::CrimsonTempest] = { SpellId::CrimsonTempest, QStringLiteral("赤月風暴"), 15, 0, 42, 5,
                                    SpellTargetType::AllEnemies, false, QColor(248, 96, 122),
                                    QStringLiteral("以熾熱血月雷霆席捲全場。") };
    return db;
}

QMap<QString, Item> createItems() {
    QMap<QString, Item> db;
    auto add = [&](const Item& item) { db[item.id] = item; };

    add({ QStringLiteral("healing_potion"), QStringLiteral("紅寶石治療藥水"), QStringLiteral("potion_red"),
          ItemType::Consumable, EquipSlot::Accessory, 25, 0, 0, 0, 55, 0, false,
          QStringLiteral("回復當前隊員 55 點 HP。") });
    add({ QStringLiteral("mana_potion"), QStringLiteral("星露魔力藥水"), QStringLiteral("potion_blue"),
          ItemType::Consumable, EquipSlot::Accessory, 30, 0, 0, 0, 0, 35, false,
          QStringLiteral("回復當前隊員 35 點 MP。") });
    add({ QStringLiteral("torch"), QStringLiteral("松脂火把"), QStringLiteral("torch"),
          ItemType::Torch, EquipSlot::Accessory, 12, 0, 0, 0, 0, 0, false,
          QStringLiteral("點燃後提供 +40 回合明亮火光，照亮洞窟與長夜。") });
    add({ QStringLiteral("dragonfire_ale"), QStringLiteral("龍焰麥酒"), QStringLiteral("ale"),
          ItemType::KeyItem, EquipSlot::Accessory, 0, 0, 0, 0, 0, 0, false,
          QStringLiteral("望港鹽燈旅店珍藏的烈酒，醉劍聖的最愛。") });
    add({ QStringLiteral("dawnstar_elixir"), QStringLiteral("晨星靈藥"), QStringLiteral("elixir"),
          ItemType::KeyItem, EquipSlot::Accessory, 0, 0, 0, 0, 120, 60, true,
          QStringLiteral("霧紗聖島秘製神藥，能驅散瑪塔姨媽的寒疾。") });
    add({ QStringLiteral("seal_key"), QStringLiteral("鎮魔塔鑰"), QStringLiteral("key"),
          ItemType::KeyItem, EquipSlot::Accessory, 0, 0, 0, 0, 0, 0, false,
          QStringLiteral("蛇妖守衛身上的古老銅鑰，通往鎮魔高塔。") });
    add({ QStringLiteral("eclipse_crest"), QStringLiteral("蝕月徽章"), QStringLiteral("ring"),
          ItemType::KeyItem, EquipSlot::Accessory, 0, 0, 0, 0, 0, 0, false,
          QStringLiteral("蝕月大執事的信物，可開啟蝕月古神殿傳送陣。") });

    // Weapons
    add({ QStringLiteral("wooden_sword"), QStringLiteral("練習短劍"), QStringLiteral("sword"),
          ItemType::Weapon, EquipSlot::Weapon, 18, 4, 0, 0, 0, 0, false,
          QStringLiteral("羅溫平日練手用的鐵頭短劍。ATK +4") });
    add({ QStringLiteral("iron_blade"), QStringLiteral("望港鐵劍"), QStringLiteral("sword"),
          ItemType::Weapon, EquipSlot::Weapon, 65, 9, 0, 0, 0, 0, false,
          QStringLiteral("格倫鍛造的厚實長劍。ATK +9") });
    add({ QStringLiteral("knight_longsword"), QStringLiteral("鐵冠騎士長劍"), QStringLiteral("sword"),
          ItemType::Weapon, EquipSlot::Weapon, 130, 15, 1, 0, 0, 0, false,
          QStringLiteral("騎士團制式鋼劍，平衡極佳。ATK +15, DEF +1") });
    add({ QStringLiteral("astral_greatsword"), QStringLiteral("星穹大劍"), QStringLiteral("sword"),
          ItemType::Weapon, EquipSlot::Weapon, 300, 26, 2, 4, 0, 0, false,
          QStringLiteral("古代星劍修會遺留的傳說神兵。ATK +26, DEF +2, INT +4") });

    // Shields / Helms / Armor / Accessories
    add({ QStringLiteral("iron_shield"), QStringLiteral("圓形鐵盾"), QStringLiteral("shield"),
          ItemType::Shield, EquipSlot::Shield, 55, 0, 5, 0, 0, 0, false,
          QStringLiteral("可靠的圓形防禦鐵盾。DEF +5") });
    add({ QStringLiteral("kite_shield"), QStringLiteral("鐵冠鳶盾"), QStringLiteral("shield"),
          ItemType::Shield, EquipSlot::Shield, 110, 0, 9, 0, 0, 0, false,
          QStringLiteral("刻有鐵冠紋章的重盾。DEF +9") });
    add({ QStringLiteral("leather_brigandine"), QStringLiteral("硬皮鎖甲"), QStringLiteral("armor"),
          ItemType::Armor, EquipSlot::Armor, 70, 0, 6, 0, 0, 0, false,
          QStringLiteral("適合長途冒險的輕便護甲。DEF +6") });
    add({ QStringLiteral("chainmail_hauberk"), QStringLiteral("精鋼鎖子甲"), QStringLiteral("armor"),
          ItemType::Armor, EquipSlot::Armor, 145, 0, 12, 0, 0, 0, false,
          QStringLiteral("緊密編織的鐵冠軍用鎖甲。DEF +12") });
    add({ QStringLiteral("steel_helm"), QStringLiteral("騎士鋼盔"), QStringLiteral("helm"),
          ItemType::Helm, EquipSlot::Helm, 85, 0, 5, 0, 0, 0, false,
          QStringLiteral("護住頭部要害的鋼盔。DEF +5") });
    add({ QStringLiteral("moon_circlet"), QStringLiteral("月石頭環"), QStringLiteral("ring"),
          ItemType::Helm, EquipSlot::Helm, 120, 0, 3, 6, 0, 0, false,
          QStringLiteral("散發寧靜月輝的聖環。DEF +3, INT +6") });
    add({ QStringLiteral("seraphic_circlet"), QStringLiteral("聖輝冠冕"), QStringLiteral("ring"),
          ItemType::Helm, EquipSlot::Helm, 260, 2, 6, 12, 0, 0, false,
          QStringLiteral("上古大祭司佩戴的至寶。ATK +2, DEF +6, INT +12") });
    add({ QStringLiteral("silver_ring"), QStringLiteral("月裔古銀戒"), QStringLiteral("ring"),
          ItemType::Accessory, EquipSlot::Accessory, 110, 2, 2, 5, 0, 0, false,
          QStringLiteral("增強魔力流動的古銀戒指。ATK +2, DEF +2, INT +5") });

    return db;
}

QVector<Character> createInitialParty() {
    Character rowan;
    rowan.id = QStringLiteral("rowan");
    rowan.name = QStringLiteral("羅溫·維恩");
    rowan.title = QStringLiteral("旅店侍者 / 星劍學徒");
    rowan.spriteId = QStringLiteral("rowan");
    rowan.portraitId = QStringLiteral("rowan");
    rowan.level = 1;
    rowan.xp = 0;
    rowan.nextLevelXp = 100;
    rowan.hp = 115; rowan.maxHp = 115;
    rowan.mp = 45; rowan.maxMp = 45;
    rowan.baseAtk = 15; rowan.baseDef = 8; rowan.baseInt = 11;
    rowan.spells = { SpellId::GaleStep, SpellId::TempestOfBlades };
    rowan.equipped[EquipSlot::Weapon] = QStringLiteral("wooden_sword");
    return { rowan };
}

QVector<QuestEntry> createInitialQuests() {
    return {
        { QStringLiteral("q_ale"), QStringLiteral("醉劍聖的條件"),
          QStringLiteral("在鹽燈旅店北牆旁拾取「龍焰麥酒」，並交給望港廣場的醉劍聖奧爾多斯。"), false },
        { QStringLiteral("q_marta"), QStringLiteral("瑪塔姨媽的寒疾"),
          QStringLiteral("從望港南碼頭搭渡輪前往「霧紗聖島」，點亮四座月石雕像，向大祭司取得「晨星靈藥」並返回治癒瑪塔。"), false },
        { QStringLiteral("q_ironcrest"), QStringLiteral("鐵冠城比武"),
          QStringLiteral("瑪塔康復後東行至「鐵冠城」，在擂台向瑟拉菲娜·范斯女爵挑戰並邀請她同行。"), false },
        { QStringLiteral("q_woods"), QStringLiteral("月井洞窟的蛇妖"),
          QStringLiteral("進入「低語之森」與月井洞窟，拉下兩支機關拉桿開啟鐵閘，擊敗蛇妖守衛取得鎮魔塔鑰。"), false },
        { QStringLiteral("q_spire"), QStringLiteral("七星封印之塔"),
          QStringLiteral("點亮「鎮魔高塔」內的三座七星封印柱，擊敗蝕月大執事開啟古神殿傳送陣。"), false },
        { QStringLiteral("q_eclipse"), QStringLiteral("終戰：雙月重輝"),
          QStringLiteral("在「蝕月古神殿」與皮帕會合，擊敗大審判官馬拉科爾與深淵海獸！"), false }
    };
}

QMap<QString, MapZone> createWorldMaps() {
    QMap<QString, MapZone> maps;
    maps[QStringLiteral("harborwatch")] = createHarborwatch();
    maps[QStringLiteral("mistveil")] = createMistveil();
    maps[QStringLiteral("ironcrest")] = createIroncrest();
    maps[QStringLiteral("whispering_woods")] = createWhisperingWoods();
    maps[QStringLiteral("spire_of_seals")] = createSpireOfSeals();
    maps[QStringLiteral("sunken_temple")] = createSunkenTemple();
    return maps;
}

} // namespace WorldData
