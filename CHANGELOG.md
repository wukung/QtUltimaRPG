# Changelog

本文件記錄《星劍奇譚：妖靈血脈》（QtUltimaRPG）的所有重要變更。

格式參考 [Keep a Changelog](https://keepachangelog.com/zh-Hant/1.1.0/)，版本號遵循 [語意化版本（Semantic Versioning）](https://semver.org/lang/zh-TW/)。

## [Unreleased]

### 新增（Added）
- 透明多層物件疊加：地形底層（`groundTiles`）、物件地塊與可堆疊的裝飾物（`MapObject`）分開繪製，桌面、吧台與地毯上可擺放燭台、餐具、卷軸、火盆等物件，並可觀察其描述。

### 變更（Changed）
- 地圖改為 Ultima VI 式 3/4 斜角：牆體露出俯視頂面與南向立面，側牆以牆頂相連，屋頂出簷壓在牆上方，樹木高過人物，桌椅、木桶、寶箱與小道具依體積大小區分，並由北向南遮擋。
- 望港村廣場恢復石砌噴泉：池緣有頂面與南向立面，池心為水面。
- 光源只會照亮玩家視線可及的地塊，不再隔牆揭露關著門的房間。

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
