# 《星劍奇譚：妖靈血脈》 (Chronicles of the Astral Blade)

一款以 **C++17** 與 **Qt 6 Widgets** 開發的經典角色扮演遊戲（RPG）。視覺與系統向 **Ultima VI: The False Prophet (1990)** 致敬，劇情則改編自 **《仙劍奇俠傳》** 的西方奇幻史詩。

## 特色
- **3/4 斜角視角**：由斜上方俯視，物件同時看得到頂面、南面與東面，人物有四個方向與步行動畫。所有圖塊存放於單一檔案 `assets/tileset.png`，地圖依「編號＋階層」取圖拼接。高物由多節圖塊堆疊，分節規則在 `TileIds::stackOf`。圖塊為原創，由 `tools/tilegen.cpp` 產生；修改後執行 `cmake --build build --target tileset` 重新輸出。另含 64×64 角色頭像與 32×32 指令圖示。
- **日夜循環與視線陰影（LOS）**：頂部日月雙星日晷即時反映晝夜，洞窟與夜色中具備火把半徑光照與牆體射線陰影。
- **十動詞指令列與關鍵字對話**：支援 Ultima VI 經典羊皮紙對話紀錄、點擊關鍵字或自行輸入關鍵字（中英文皆可）。
- **六大章節西幻仙劍戰役**：望港村 → 霧紗聖島 → 鐵冠城 → 低語之森與月井洞窟 → 鎮魔高塔 → 蝕月古神殿。
- **即時地圖內回合制戰鬥與紙娃娃裝備**：無縫切換探索與戰鬥模式，包含四人隊伍、法術書、道具背包與 JSON 存讀檔。

## 建置與執行
需要 CMake >= 3.16、C++17 編譯器與 Qt 6（`Core`, `Gui`, `Widgets`, `Test`）。

```bash
cmake -B build
cmake --build build
```

執行遊戲：
- **macOS**：`open build/QtUltimaRPG.app`
- **Linux / Windows**：`./build/QtUltimaRPG`

執行單元測試：
```bash
ctest --test-dir build --output-on-failure
```

## 操作說明
- **移動 /  bump 互動**：`W A S D` 或方向鍵（滑鼠左鍵點擊地圖亦可行走或互動，右鍵直接觀察）
- **十動詞指令**：`1`/`K` 攻擊、`2`/`C` 施法、`3`/`T` 交談、`4`/`L` 觀察、`5`/`G` 拾取、`6`/`U`/`E` 互動、`7`/`I` 裝備、`8`/`R` 紮營、`9`/`F5` 存檔、`0`/`J` 任務日誌
- **戰鬥模式切換**：`F`
- **切換目前隊員**：`Tab`
- **取消指令 / 離開輸入框**：`Esc`

## 設計文件
完整世界觀改編、視覺線框圖、系統規格與架構圖請參閱 [`doc/design.html`](doc/design.html)。
