# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

QtUltimaRPG（《星劍奇譚：妖靈血脈》）是 Ultima VI 風格的 3/4 斜角 RPG，使用 Qt 6 Widgets、C++17 與 CMake。遊戲文字、文件與多數註解為繁體中文。

## 指令

```bash
cmake -B build -G Ninja
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure -j5

# 單一測試套件／單一測試函式
QT_QPA_PLATFORM=offscreen ctest --test-dir build -R tst_gameengine --output-on-failure
QT_QPA_PLATFORM=offscreen ./build/UT/tst_gameengine leversOpenCavernGate

# 執行遊戲（macOS）
open build/QtUltimaRPG.app

# 截圖後自動結束；另有 --screenshot-dialogue 與 --screenshot-equip
QT_QPA_PLATFORM=offscreen ./build/QtUltimaRPG.app/Contents/MacOS/QtUltimaRPG --screenshot out.png

# 覆寫外部資料目錄或指定初始語言（zh-Hant / en）。open 的工作目錄是 /，因此要用絕對路徑
open build/QtUltimaRPG.app --args --data-dir "$PWD/data" --lang en

# 修改 tools/tilegen.cpp 或 tools/tilegen/ 後，重新產生 assets/tileset.png 與 tileset.tsv（兩者都納入版本控制）
cmake --build build --target tileset
```

專案沒有設定 linter。

## 架構

除了 `main.cpp`，所有程式都在靜態庫 `QtUltimaRPGCore`，主程式與 `UT/` 的測試都連結它。

- **`GameEngine`** 持有全部遊戲狀態與規則（移動、戰鬥、對話、謎題、LOS、存讀檔），不依賴任何 widget。劇情分支、招募、謎題與 Boss 擊敗事件由 `data/story/events.json` 宣告驅動。
- **`WorldData`** 從 `data/` 載入外部 JSON 資料（預設嵌入 Qt 資源 `:/data/`，可用 `--data-dir` 覆寫；語系檔與內嵌版本逐鍵合併，其他檔案整份取代，格式錯誤時記錄警告並改用內嵌版本），並支援多語言切換（`applyLocaleToWorld`）。
- **`GameTypes.h` / `StoryData.h`** 定義共用型別與劇情事件結構。
- **`TileType.h`** 是地塊屬性表：每種 `TileType` 一列，記錄資料檔名稱、預設顯示名稱、地圖字元、小地圖顏色與屬性旗標（可行走、遮蔽視線、光源、牆、兩節高等）。新增地塊時在這裡加一列，不要另外寫 `switch`。

### 外部資料目錄（`data/`）

- `data/maps/`：`index.json` 與七張地圖 JSON（六章主線＋ES2《雪亭鎮》延伸區；ASCII `rows`、`tileOverrides`、寶箱、物品、傳送門、NPC、怪物、裝飾物件）。
- `data/story/`：`catalog.json`（法術與物品數值）、`campaign.json`（開局設定、初始隊伍、招募模板、過場圖片、動態怪物）、`events.json`（對話事件分支、Boss 擊敗事件、謎題規則、勝利條件、NPC 狀態 hook 與進場事件）。
- `data/locales/`：`index.json` 與各語系資料夾（目前含 `zh-Hant`、`en`），每個語系各有 `dialogues.json`（NPC 對話、話題標籤、別名、事件回覆與狀態文字）、`story.json`（地圖／道具／法術／任務／怪物／過場／劇情訊息文字）與 `ui.json`（視窗 UI 標籤、按鈕、指令列、系統提示訊息與全部 `TileType` 顯示名稱）。新增語系時只需新增資料夾並登記到 `locales/index.json`。

劇情動作可能新增怪物或隊員。走訪 `monsters` 或持有 `m_party` 參照時不可直接呼叫 `executeStoryActions`；Boss 擊敗事件由 `resolveDefeatEvents` 在攻擊或法術結算後執行。

`partyDefeated` 必須維持 `Qt::QueuedConnection`：它在怪物回合途中發出，而對話框可能讀檔，換掉引擎正在走訪的地圖。

### 地圖繪製

`tools/tilegen`（造型依類別分檔在 `tools/tilegen/`）離線產生圖塊檔 → `TileAtlas` 依編號取圖 → `TileComposer` 把每一格轉成「編號＋階層」清單 → `MapViewportWidget` 依清單繪製。牆、屋頂、地毯如何與鄰格相連，只由 `TileComposer` 決定。頭像、指令圖示與道具圖示不在圖塊檔內，由 `TileAtlas` 執行時繪製。

- `MapZone` 分三層：`groundTiles`（底層地形）、`tiles`（地塊）、`objects`（裝飾物）。`setTile` 放入 overlay 地塊時會保留原本的底層地形。
- 高物由 `TileIds::stackOf` 定義的多節圖塊疊成，產圖工具與 `TileComposer` 共用這份定義。裝飾物的名稱、節數與動畫記錄在 `TileIds::objects`，新增時同時在 `tools/tilegen/objects.cpp` 的 `painters` 加上繪製函式；兩張表順序不符時無法編譯。前後遮擋只看接地的那一格。
- 尚未探索的格子不能透露任何資訊。`compose` 與 `isBasin` 的 `known` 參數就是為此存在，未知鄰格的類型不可影響繪製結果。

### 編號與存檔相容性

- 存檔以整數記錄 `TileType`，圖塊檔也以它為編號：新項目只能加在 `Count` 之前，不可重排。`TileIds.h` 的編號不進存檔，但必須與圖塊檔一致：平時不要更動，新的 object 與 actor 名稱加在清單尾端；確實需要搬動區段時，同一個 commit 要重新產生圖塊檔。`SpellId` 也以整數存檔。
- 寶箱、地上物品與 NPC 的狀態依陣列索引存檔，因此 `WorldData` 中的既有項目不可重排，新項目加在尾端。
- 讀檔時先重建目前版本的地圖，再套用存檔內容；從未探索過的區域保留新地圖。修改地圖後要考慮已探索區域的舊存檔，遊戲中不會改變的地塊在 `TileType.h` 標上 `Fixture`，讀檔時會保留新地圖的版本；測試可參考 `oldSaves*`。

## 文件與版號

- 版號同時記在 `CMakeLists.txt` 與 `CHANGELOG.md`。
- 設計文件是 `doc/design.html`，內含視窗尺寸、按鍵、繪製流程與測試涵蓋表；雪亭鎮延伸區另見 `doc/es2-snow-town.html`，兩者共用 `doc/design.css`。改動這些部分時一併更新。

## Git 分支規則

- 從乾淨的 `master` 分支開始修改程式碼之前，必須先建立並切換到新的工作分支（例如 `feature/<name>` 或 `fix/<name>`），不要直接在 `master` 上修改。
