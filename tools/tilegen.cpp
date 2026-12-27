// 離線產圖工具：以簡單的 3D 形體描述每個物件，用同一個斜投影算出像素圖，
// 輸出 assets/tileset.png（單一圖塊檔）與 assets/tileset.tsv（編號索引）。
// 用法：tilegen <輸出資料夾>
//
// 各類圖塊的造型在 tools/tilegen/ 內，投影與著色在 tools/tilegen/model.cpp。
#include "tilegen/model.h"
#include <QFile>
#include <QGuiApplication>
#include <QPainter>
#include <QTextStream>

using namespace tilegen;

int main(int argc, char** argv) {
    if (argc != 2) { qCritical("用法：tilegen <輸出資料夾>"); return 2; }
    makeGround(); makeWalls(); makeScenery(); makeObjects(); makeActors();

    // 依高度排序後逐列排入同一張圖
    QVector<int> order(g_out.size());
    for (int i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [](int a, int b) { return g_out[a].img.height() > g_out[b].img.height(); });
    constexpr int W = 4096;
    QVector<QPoint> pos(g_out.size());
    int x = 0, y = 0, rowH = 0;
    for (int i : order) {
        const QImage& im = g_out[i].img;
        if (x + im.width() > W) { x = 0; y += rowH + 1; rowH = 0; }
        pos[i] = {x, y}; x += im.width() + 1; rowH = qMax(rowH, im.height());
    }
    QImage sheet(W, y + rowH, QImage::Format_ARGB32);
    sheet.fill(0);
    QFile tsv(QString::fromLocal8Bit(argv[1]) + "/tileset.tsv");
    if (!tsv.open(QIODevice::WriteOnly | QIODevice::Truncate)) { qCritical("無法寫入索引檔"); return 1; }
    QTextStream ts(&tsv);
    ts << "#id\tframe\tx\ty\tw\th\tox\toy\tname\tpixels_per_unit\n";
    QPainter p(&sheet);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    for (int i = 0; i < g_out.size(); ++i) {
        const Entry& e = g_out[i];
        p.drawImage(pos[i], e.img);
        ts << e.id << '\t' << e.frame << '\t' << pos[i].x() << '\t' << pos[i].y() << '\t' << e.img.width() << '\t'
           << e.img.height() << '\t' << e.ox << '\t' << e.oy << '\t' << e.name << '\t' << e.density << '\n';
    }
    p.end();
    if (!sheet.save(QString::fromLocal8Bit(argv[1]) + "/tileset.png")) { qCritical("無法寫入圖塊檔"); return 1; }
    qInfo("%d 張圖，%dx%d", int(g_out.size()), sheet.width(), sheet.height());
    return 0;
}
