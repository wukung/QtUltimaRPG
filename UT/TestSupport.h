#ifndef TESTSUPPORT_H
#define TESTSUPPORT_H

// Helpers shared by the test suites.
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include "GameEngine.h"
#include "WorldData.h"

// Points WorldData at a directory of override files for the length of a test.
class DataOverride {
public:
    DataOverride() { WorldData::setDataRoot(m_dir.path()); }
    ~DataOverride() { WorldData::setDataRoot(QString()); }
    bool write(const QString& relativePath, const QByteArray& content) const {
        const QString path = m_dir.filePath(relativePath);
        QFile file(path);
        return QDir().mkpath(QFileInfo(path).path()) && file.open(QIODevice::WriteOnly)
            && file.write(content) == content.size();
    }

private:
    QTemporaryDir m_dir;
};

inline QJsonObject readJson(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

// Moves the party through a portal placed for the purpose.
inline void teleport(GameEngine& engine, const QString& zoneId, int x, int y) {
    auto& z = engine.currentZoneMutable();
    const int px = engine.playerX();
    const int py = engine.playerY() + 1;
    z.setTile(px, py, TileType::StoneFloor);
    z.portals.prepend({ px, py, zoneId, x, y, QString(), QString(), QString() });
    engine.movePlayer(Direction::South);
}

inline const Monster* findMonster(const GameEngine& engine, const QString& id) {
    for (const Monster& m : engine.currentZone().monsters) {
        if (m.id == id) return &m;
    }
    return nullptr;
}

#endif // TESTSUPPORT_H
