# Changelog

本文件記錄《星劍奇譚：妖靈血脈》（QtUltimaRPG）的所有重要變更。

格式參考 [Keep a Changelog](https://keepachangelog.com/zh-Hant/1.1.0/)，版本號遵循 [語意化版本（Semantic Versioning）](https://semver.org/lang/zh-TW/)。

## [Unreleased]

## [v1.0.6] - 2026-12-27 ([`875ecc2`](https://github.com/wukung/QtUltimaRPG/commit/875ecc2))

本版包含 [PR #11](https://github.com/wukung/QtUltimaRPG/pull/11)（地塊屬性表、產圖工具拆分、立繪流程整併與帽子位置修正）。

### 變更（Changed）
- 地塊屬性集中為一張表（`include/TileType.h`），取代分散在五個檔案的對照清單；新增地塊只需加一列，缺列或順序不符時無法編譯。
- `tools/tilegen.cpp` 依類別拆成多個檔案，裝飾物改為表驅動；產生的圖塊檔與先前逐位元組相同。
- 隊員立繪的姿勢、圖檔與武器位置改由單一流程決定，畫面不變。
- `tst_gameengine` 拆出 `tst_savegame` 與 `tst_snowtown`；設計文件的雪亭鎮章節移至 `doc/es2-snow-town.html`。

### 修正（Fixed）
- 火把底下的牆面依相鄰牆壁決定，不再一律使用石牆或地城石壁。現有地圖外觀不變。
- 皮帽不再浮在額頭前：立繪不畫帽口內側與後緣，前緣貼著額頭，寬度與高度配合頭部。
- 北軍銅盔的面罩開口對準臉部，尖頂與紅纓不再被立繪上緣裁掉。

### 新增（Added）
- 測試：法杖必須穿過雙拳且兩端露出，頭部裝備對準臉部且完整顯示，以及火把底下的牆面材質。

## [v1.0.5] - 2026-12-27 ([`2399e77`](https://github.com/wukung/QtUltimaRPG/commit/2399e77))

本版包含 [PR #10](https://github.com/wukung/QtUltimaRPG/pull/10)（《雪亭鎮》延伸區域、施法者裝備規則與各區域美術差異化）。

### 變更（Changed）
- **全面重製延伸裝備與護甲立繪為寫實厚塗 PNG 圖集**：
  - 移除 `PaperdollWidget.cpp` 中原本以 `QPainter` 平面向量覆蓋繪製之護甲、武器、法杖、盾牌、頭盔與戒指函式。
  - 新增 `assets/portraits/equipment-ext.png`（1405×1888 透明 RGBA）：收錄 5 把武器、3 把雙手法杖、2 面圓盾、毛皮帽、北軍銅盔（透明面罩開孔）與 3 枚戒指，與既有 `equipment.png` 保持一致寫實厚塗奇幻質感。
  - 新增 `assets/portraits/battle-ext-{rowan,lyra,seraphina,pippa}.png`（各 2048×1024 四格）：全部 4 名隊員皆收錄原生繪製之白綢羽衫、月裔聖袍、赤金劍爵裝與林野翠羽袍完整全身戰鬥立繪（羅溫、萊拉由 Nano Banana 生成，瑟拉菲娜、皮帕由 headless Codex 生成），並修正雙手法杖斜持時同時穿過左右雙拳的遮擋層次。

### 新增（Added）
- 故事延伸區 **《雪亭鎮》（`snow_town`，32×24）**：取材自 `revivalworld.org/mud/downloads` 所列之 MIT 授權經典繁中 Mudlib **ES2 Mudlib v1.3b（《東方故事 2》，取自 `taedlar/es2_mudlib` 映像）**。
- 於「鐵冠城」北門大道開啟古中陽棧道通路（`x=13..14, y=0`）與告示牌，雙向連接「雪亭鎮」。
- 新增專屬地圖圖塊：`BanyanTree`（百年老榕樹）、`RoofDark`（青瓦飛簷屋頂）、`BambooFence`（竹籬笆），以及 8 種 3D 疊加物件（紅紙燈籠、大水缸、酒缸、香爐、百子藥櫃、紅燒雞拼盤、青石長凳、運貨木車）。
- 新增 11 組四向 3D 角色與怪物精靈（陳維俠、王懷芝、阿寶、瞎眼老太婆、白衣女子、雪亭官兵、黑衣老人、老松寨土匪、老松寨匪首、山野豬、老松斑斕虎）與 6 張專屬 64×64 頭像。
- 新增 13 張專屬道具圖示與 14 項物品／裝備（補齊五欄位：「繞指柔劍」、「雪亭鐵圓盾」、「北軍銅盔」、「硬皮甲冑」、「白綢羽衫」、「雪亭古錢」等），並全部整合至 `PaperdollWidget` 裝備立繪層。
- 新增 3 家商店、2 個寶箱、3 條支線任務與完整繁中／英文（`zh-Hant` / `en`）對話與劇情翻譯。
- **七大區域生態與美術全面差異化**：
  - 新增 10 種 `TileType`：`MoonGrass`、`MossFloor`、`ObsidianFloor`、`SunkenFloor`、`FlagstonePath`、`CoastalPalm`、`MoonWillow`、`CypressTree`、`BambooClump`、`MarbleWall`（連同雪亭鎮的 4 種共 14 種，皆加在清單尾端，相容舊存檔）。
  - 新增 12 種區域專屬 3D 物件：`salt_lamp`、`anchor_post`、`fish_rack`、`moon_lotus`、`knight_statue`、`joust_dummy`、`forge_hearth`、`glow_mushroom`、`stalagmite`、`astral_orrery`、`coral_cluster`、`abyssal_obelisk`。
  - 新增 6 組區域專屬四向怪物：`mist_wisp`（月霧幽螢）、`forest_spider`（幽林巨蛛）、`cave_slime`（月井黏怪）、`astral_sentinel`（星紋傀儡守衛）、`abyssal_crab`（深淵巨螯蟹）、`eclipse_knight`（蝕月護教騎士）。
  - 修正「白綢羽衫」（`white_silk_robe`）與「毛皮帽」（`snow_fur_hat`）的 `PaperdollWidget` 專屬手繪立繪造型，不再與鎖子甲或騎士鋼盔外觀相同。
  - 新增雪亭鎮專屬東方式建築牆面 `EasternWall`（白牆朱柱、青磚基座與暖光木格花窗）、升級 `RoofDark`（朱紅簷板與翹角脊飾），並新增酒旗招幌（`inn_banner`）、黑底金字店匾（`shop_plaque`）與守門石獅子（`stone_lion`）。
  - 全面重繪延伸武器裝備之奇幻專屬立繪（含 S 型流光「繞指柔劍」、銀光符文「洗銀劍」、赤刃「尺娘」、重背「雪亭闊劍」、紅纓「北軍銅盔」、日紋銅盾、范斯赤金刺劍與紋章圓盾），不再與既有裝備外型雷同。
  - 新增施法者職業規則與 3 把雙手法杖（`moonlight_staff` 月輝星杖、`verdant_staff` 翠藤花杖、`astral_scepter` 星穹神杖）：施法者（萊拉、皮帕）雙手持杖、可配戴戒指、不可裝備盾牌。
  - 為全部後期加入隊員（萊拉、瑟拉菲娜、皮帕）配發專屬起始武器、護甲與盾牌／戒指，並新增 10 張道具圖示。

### 修正（Fixed）
- 舊存檔相容：探索過鐵冠城的存檔也能從北門前往雪亭鎮；施法者身上不能再使用的劍與盾會放回背包，並補發專屬法杖。
- 裝備欄會列出目前隊員無法使用的裝備並標示「無法裝備」，買給其他隊員的裝備不再像是消失。
- 歸還髮簪後，白衣女子不再重複索討；樹木與灌木底下改為所在區域的苔地或月光草；移正嵌在牆面、樹木或火把上的裝飾物。
- 側向門與火把的圖塊編號移到獨立區段，`TileType` 可用的編號由 64 個增為 128 個。

## [v1.0.4] - 2026-12-27 ([`0d402b3`](https://github.com/wukung/QtUltimaRPG/commit/0d402b3))

本版包含 [PR #9](https://github.com/wukung/QtUltimaRPG/pull/9)（地圖與劇情資料外部化，並支援英文介面）。

### 新增（Added）
- 外部化資料架構：地圖（`data/maps/`）、法術與物品目錄／戰役設定／劇情與進場事件（`data/story/`）以及對話、介面標籤、地塊名稱與系統訊息（`data/locales/<lang>/{dialogues,story,ui}.json`）全數獨立為 JSON 檔案。
- 完整多語言支援：新增英文語系（`en`），頂部工具列提供即時語言切換選單（`繁體中文` / `English`），切換時同步更新視窗標題、按鈕、分頁、指令列、裝備欄、法術清單、對話框、系統提示、劇情事件與過場 CG。
- 新增啟動參數 `--data-dir <path>` 與 `--lang <locale>`，方便直接修改外部資料檔測試與擴充。語系檔可只覆寫部分文字；資料檔有誤時會記錄警告，格式錯誤的檔案改用內嵌版本。

## [v1.0.3] - 2026-12-27 ([`1a75668`](https://github.com/wukung/QtUltimaRPG/commit/1a75668))

本版包含 [PR #8](https://github.com/wukung/QtUltimaRPG/pull/8)（隊伍裝備立繪與瑪塔臥床狀態）。

### 新增（Added）
- 隊員全身立繪：穿上武器、盾牌、頭部裝備、護甲與戒指時，立繪同步改變。持武器、持盾或穿護甲時改用戰鬥姿勢。
- 瑪塔姨媽治癒前臥床休息，治癒後站在床邊；讀檔時還原對應狀態。

### 變更（Changed）
- 隊伍與裝備合併為同一分頁，以下拉選單更換裝備。隊員按鈕顯示 HP/MP 條，滑鼠停留時顯示數值。

## [v1.0.2] - 2026-12-26 ([`e060676`](https://github.com/wukung/QtUltimaRPG/commit/e060676))

本版包含 [PR #6](https://github.com/wukung/QtUltimaRPG/pull/6)（多層地圖物件）與 [PR #7](https://github.com/wukung/QtUltimaRPG/pull/7)（3/4 斜角視角與圖塊拼接）。

### 新增（Added）
- 加入望港村開場與雙月重輝結局 CG，並附繁體中文旁白。
- 透明多層物件疊加：地形底層（`groundTiles`）、物件地塊與可堆疊的裝飾物（`MapObject`）分開繪製，桌面、吧台與地毯上可擺放燭台、餐具、卷軸、火盆等物件，並可觀察其描述。

### 變更（Changed）
- 角色、建築與道具共用 3/4 斜上俯視投影。立體素材以雙倍像素密度繪製，新增木骨斜撐、屋瓦、石縫、書架與服裝細節。
- 所有圖塊集中於單一檔案 `assets/tileset.png`，以固定編號（`TileIds.h`）索引。`TileComposer` 把地圖每一格轉成「編號＋階層」清單，由 `MapViewportWidget` 取圖拼接。
- 人物與怪物有四個方向與步行動畫。隊員面向行進方向，怪物面向玩家，NPC 交談時會轉身。
- 牆、屋頂、柵欄、吧台與地毯依鄰格自動相連；物件投射地面陰影。
- 高物由數節圖塊往上堆疊：牆與門為兩節，屋頂架在牆上，樹分為樹幹與樹冠，七星封印柱由柱座、兩節相同柱身與柱頂組成。前後遮擋一律以接地的那一格判斷，遮住人物或道具的上層會單獨淡化。
- 調整比例：牆與門高過人物；南北向的門，靠鏡頭的門柱會擋在門口人物之前；桌上物件對齊斜投影後的桌面。
- 望港村廣場恢復石砌水池，四面池緣封閉，不能再走進水裡。
- 光源只會照亮玩家視線可及的地塊，不再隔牆揭露關著門的房間。

### 修正（Fixed）
- 點擊或指向封印柱、門等高物的上半部，會選到該機關，不再選到後方的地板。
- 讀取舊存檔時套用望港村封閉的池緣，並把站在池內的玩家移到最近的空地。
- 牆面接縫、牆腳地面與水池不再透露未探索鄰格的類型。
- 設計文件與 README 依目前程式更新：繪製流程、視窗尺寸、法術、操作說明與測試涵蓋範圍。

## [v1.0.1] - 2026-12-25 ([`b1c0532`](https://github.com/wukung/QtUltimaRPG/commit/b1c0532))

### 變更（Changed）
- 畫面全面改版：48×48 地塊與精靈、64×64 頭像、15×13 地圖視窗、地形邊緣過渡、雕石外框、多色光源與紙娃娃人形剪影（[PR #5](https://github.com/wukung/QtUltimaRPG/pull/5)）。

### 修正（Fixed）
- 未探索的地塊完全遮蔽，柔化邊緣改畫在可見的一側，不再透出牆後的地形。
- 相鄰光源改取最大亮度，不再疊加到過曝。
- 草地小花不再隨動畫影格閃爍。
- 加高頂部列，日晷不再壓到下方邊框。

## [v1.0.0] - 2026-12-25

### 新增（Added）
- 建立 Qt 6（C++17 + CMake）專案架構與 `QtUltimaRPGCore` 靜態核心庫，含完整設計文件 [`doc/design.html`](doc/design.html) 與 [`README.md`](README.md)。
- 實作程式化 pixel-art 圖集 `TileAtlas`：16×16 地形與 3/4 斜角建築地塊（水、火、熔岩、傳送陣、月石雕像與七星封印柱支援 4 幀動畫）、角色與怪物精靈、32×32 頭像、24×24 十動詞圖示與 16×16 道具圖示。
- 建置六章節西幻仙劍改編戰役地圖（`WorldData`）：望港村、霧紗聖島、鐵冠城、低語之森與月井洞窟、鎮魔高塔、蝕月古神殿，並支援中英文關鍵字對話與商家交易。
- 實作 `GameEngine` 核心系統：Bresenham LOS 視線遮蔽、晝夜循環與火把半徑光照、無縫地圖內回合制戰鬥、法術施放、隊友入隊（羅溫、萊拉、瑟拉菲娜、皮帕）、紙娃娃裝備與 JSON 存讀檔。
- 建置 Ultima VI 風格 Qt 6 Widgets 介面：頂部日月雙星日晷列、13×11 地圖視窗、隊伍／裝備／法術／任務與小地圖分頁、2×5 十動詞指令列及羊皮紙卷軸對話框。
- 新增 Qt Test 單元測試套件：`tst_tileatlas`、`tst_worlddata`、`tst_gameengine` 與 `tst_mainwindow`。

### 修正（Fixed）
- **戰敗與存檔安全**（[PR #1](https://github.com/wukung/QtUltimaRPG/pull/1)）：
  - `partyDefeated` 改用 `Qt::QueuedConnection`，避免於怪物回合迭代中讀檔造成 use-after-free 當機。
  - 讀檔時透過共用模板重建劇情動態生成的怪物（瑟拉菲娜比武、霧紗聖島埋伏者）。
  - `saveToFile()` 改用 `QSaveFile` 進行原子寫入，寫入失敗時保留原存檔並回報錯誤。
  - 戰敗時若拒絕復活且無可用存檔，改於旅店甦醒避免卡死；戰敗狀態下禁止紮營與存檔。
- **洞窟拉桿、商店商品與寶箱**（[PR #2](https://github.com/wukung/QtUltimaRPG/pull/2)）：
  - 修正月井洞窟走廊迴圈覆蓋兩支拉桿的問題，並調整牆面配置使鐵閘成為前往蛇妖守衛與出口的唯一通道。
  - 商店介面改以 `QGridLayout`（每列 3 項）列出全部商品並顯示完整名稱與價格。
  - 修正望港村、霧紗聖島與鐵冠城三個隱形寶箱，改為顯示 `ChestClosed` 地塊，並對舊存檔相容還原寶箱與未造訪區域的新地圖。
- **法術選取、對話框、決鬥位置與隊員成長**（[PR #3](https://github.com/wukung/QtUltimaRPG/pull/3)）：
  - 單擊法術即選定並進入施法模式，刷新面板時保留反白並避免中斷雙擊施法。
  - `newGame()` 與 `loadFromFile()`（於 JSON 驗證成功後）會先結束當前對話，避免殘留對話框。
  - 瑟拉菲娜決鬥改自她原本站立的位置生成，不再與玩家重疊。
  - 晚加入隊員（萊拉、瑟拉菲娜、皮帕）透過正常升級規則補足對應等級的能力值。
- **高塔結界、穿牆互動與紮營限制**（[PR #4](https://github.com/wukung/QtUltimaRPG/pull/4)）：
  - 將鎮魔高塔的 `MistBarrier` 延伸至整個大廳寬度（`x = 8..19`），必須啟動三座七星封印柱才能進入大執事房間。
  - 新增 `isPathClear()` 與 `canPlayerReach()`，阻擋穿過牆壁、關門、結界、關閉鐵閘及對角牆角的交談、拾取、互動、攻擊與施法（櫃檯與柵欄維持可互動）。
  - 敵人在警戒範圍內時禁止紮營（含睡床）回血並提示附近敵人。
