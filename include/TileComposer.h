#ifndef TILECOMPOSER_H
#define TILECOMPOSER_H

#include "GameTypes.h"
#include "TileIds.h"
#include <QRect>
#include <functional>

// 把地圖的一格轉成「圖塊編號 + 階層」清單。繪製端只依清單取圖疊放，
// 不需要知道牆、屋頂或地毯如何相連。
enum class TileLayer {
    Ground,   // 地面，牆格會依兩側分成四個象限
    Edge,     // 草緣、水岸
    Flat,     // 地毯、棧道、祭壇等貼地物
    Standing, // 有高度的地形與家具
    Object    // MapObject，依 zOrder 疊放
};

struct TilePlacement {
    int id = 0;
    TileLayer layer = TileLayer::Ground;
    int frame = -1;  // -1 表示跟著動畫時鐘
    int lift = 0;    // 離地高度：堆疊的上層，或放在桌面上的物件
    double lean = 0; // 每單位高度向西的偏移，與該圖塊的投影一致
    bool front = false;  // 比站在同一格的人物更靠近鏡頭
    bool onTable = false; // 影子落在桌面上，不投到地面
    QRect clip;      // 只畫地塊內的這個範圍（以 48px 計），空的代表不裁切
    QPoint source;   // clip 有值時，這塊地面取自哪一格；明暗跟著那一格

    // 相對於地塊左上角的螢幕位移
    QPointF offset() const { return QPointF(-qRound(lean * lift), -lift); }
    QPointF shadowOffset() const { return QPointF(TileIds::ShadowX * lift, TileIds::ShadowY * lift); }
};

namespace TileComposer {

constexpr int TABLE_HEIGHT = 20;

using KnownFn = std::function<bool(int, int)>;

bool isWallLike(TileType t);   // 會與牆相連的地塊，包含門、閘門與屋頂
int liftAt(const MapZone& zone, int x, int y);

// known 用來判斷鄰格是否已被玩家看過；牆的另一側尚未探索時不會洩漏地面。
QVector<TilePlacement> compose(const MapZone& zone, int x, int y, const KnownFn& known = {});

} // namespace TileComposer

#endif // TILECOMPOSER_H
