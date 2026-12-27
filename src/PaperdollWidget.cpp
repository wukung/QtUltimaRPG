#include "StatusPanelWidget.h"
#include <QPainter>
#include <QPainterPath>
#include <QPixmapCache>
#include <array>
#include <cmath>
#include <QRadialGradient>

static void initPartyArt() { Q_INIT_RESOURCE(party_art); }

namespace {

struct Pose {
    QPointF forehead;
    double headWidth;
    QPointF swordGrip;
    QPointF shieldGrip;
    double soles;
    double figureHeight;
};

// Where a ring sits: the middle of the ring finger, relative to the grip of that hand.
struct FingerFit {
    QPointF offset;
    double width;   // thickness of the finger
    double angle;   // direction across the finger, in degrees
};

// The right fist and wrist, relative to the sword grip. It is the same in every battle pose.
struct SwordHand {
    QPolygonF outline;   // painted in front of the hilt
    QPointF top;         // between thumb and index finger, where the crossguard rests
};

struct CharacterArt {
    SwordHand swordHand;
    FingerFit idleRing;       // relaxed left hand
    FingerFit battleRing;     // left fist
    FingerFit swordHandRing;  // right fist, used while a shield covers the left one
    int idleCell;
    Pose idle;
    std::array<Pose, 3> battle;
};

const QHash<QString, CharacterArt>& characterArt() {
    // Landmarks are in pixels relative to the source cell. Each battle pose is painted
    // as a complete figure: tunic, brigandine and mail all have their own arm contours.
    static const QHash<QString, CharacterArt> art{
        {QStringLiteral("rowan"), {{{{-18, -19}, {-15, -23}, {-10, -25}, {-6, -27}, {-1, -29}, {5, -30}, {12, -28}, {18, -27}, {24, -25},
              {25, -21}, {26, -10}, {24, -8}, {21, -8}, {18, -9}, {19, 0}, {18, 8}, {18, 17}, {16, 22},
              {14, 27}, {8, 28}, {0, 29}, {-8, 28}, {-13, 24}, {-30, 17}, {-30, -13}}, {-3, -27}},
            {{3, 6.5}, 7, 8}, {{10, 18}, 10, -108}, {{-4, 11.7}, 11.5, 93},
            0, {{311, 57}, 59, {225, 325}, {393, 327}, 597, 565}, {{
            {{265, 62}, 102, {160, 373}, {373, 419}, 996, 981},
            {{248, 62}, 102, {144, 373}, {359, 419}, 996, 981},
            {{245, 62}, 102, {137, 373}, {353, 419}, 996, 981}
        }}}},
        {QStringLiteral("lyra"), {{{{-18, -15}, {-16, -18}, {-12, -20}, {-7, -22}, {-1, -25}, {4, -26}, {12, -25}, {18, -23}, {21, -21},
              {22, -13}, {22, -6}, {20, -2}, {17, -3}, {17, 2}, {16, 11}, {14, 17}, {13, 22}, {10, 26},
              {2, 28}, {-7, 29}, {-13, 25}, {-30, 18}, {-30, -10}}, {-4, -24}},
            {{2.6, 5}, 5.5, 10}, {{0.5, 13}, 9, -98}, {{-4, 13}, 11.5, 91},
            1, {{306, 70}, 56, {225, 326}, {390, 329}, 596, 552}, {{
            {{266, 63}, 101, {173, 369}, {352, 404}, 1005, 991},
            {{254, 63}, 101, {161, 367}, {341, 403}, 1005, 991},
            {{245, 63}, 101, {151, 370}, {332, 405}, 1005, 991}
        }}}},
        {QStringLiteral("seraphina"), {{{{-17, -18}, {-14, -21}, {-8, -23}, {-1, -24}, {6, -25}, {11, -26}, {18, -25}, {24, -24}, {28, -19},
              {28, -12}, {28, -3}, {25, -1}, {22, -2}, {21, 0}, {21, 8}, {20, 17}, {19, 25}, {17, 29},
              {8, 31}, {-3, 32}, {-12, 30}, {-16, 23}, {-30, 8}, {-30, -13}}, {-2, -24}},
            {{4.8, 3.6}, 5.8, 10}, {{1, 14}, 9, -100}, {{-4, 14}, 12, 93},
            2, {{311, 70}, 59, {226, 336}, {397, 338}, 605, 566}, {{
            {{279, 61}, 104, {158, 374}, {370, 398}, 1009, 995},
            {{252, 61}, 104, {132, 374}, {347, 398}, 1009, 995},
            {{227, 61}, 104, {108, 374}, {321, 398}, 1009, 995}
        }}}},
        {QStringLiteral("pippa"), {{{{-15, -20}, {-12, -23}, {-7, -26}, {2, -27}, {10, -27}, {16, -26}, {18, -22}, {20, -12}, {19, -8},
              {17, -9}, {16, -2}, {16, 8}, {13, 15}, {12, 21}, {9, 24}, {2, 27}, {-7, 28}, {-13, 25},
              {-30, 13}, {-30, -12}}, {-4, -25}},
            {{3.7, 3}, 5.5, 13}, {{7.5, 15}, 8.5, -84}, {{-4, 8.7}, 11.5, 92},
            3, {{309, 68}, 60, {223, 337}, {395, 338}, 606, 566}, {{
            {{269, 57}, 104, {199, 349}, {358, 386}, 1000, 987},
            {{250, 57}, 104, {181, 349}, {342, 386}, 1000, 987},
            {{237, 57}, 104, {169, 349}, {330, 386}, 1000, 987}
        }}}}
    };
    return art;
}

int armorPose(const QString& id) {
    if (id == QStringLiteral("leather_brigandine")) return 1;
    if (id == QStringLiteral("chainmail_hauberk")) return 2;
    return 0;
}

struct EquipmentLayer {
    EquipSlot slot;
    QRectF source;
    // Height for weapons and shields, position of the headband for headgear. Unused for rings.
    double fit;
    // Weapons only: middle of the handle, right below the crossguard.
    QPointF hilt = {};
};

const QHash<QString, EquipmentLayer>& equipmentLayers() {
    static const QHash<QString, EquipmentLayer> layers{
        {QStringLiteral("wooden_sword"), {EquipSlot::Weapon, {134, 29, 98, 343}, 200, {183, 294}}},
        {QStringLiteral("iron_blade"), {EquipSlot::Weapon, {481, 18, 124, 357}, 231, {543, 294}}},
        {QStringLiteral("knight_longsword"), {EquipSlot::Weapon, {851, 7, 110, 369}, 267, {906, 303}}},
        {QStringLiteral("astral_greatsword"), {EquipSlot::Weapon, {1201, 7, 132, 370}, 316, {1267, 304}}},
        {QStringLiteral("iron_shield"), {EquipSlot::Shield, {47, 419, 264, 281}, 130}},
        {QStringLiteral("kite_shield"), {EquipSlot::Shield, {445, 401, 196, 315}, 176}},
        {QStringLiteral("steel_helm"), {EquipSlot::Helm, {73, 747, 218, 309}, 0.43}},
        {QStringLiteral("moon_circlet"), {EquipSlot::Helm, {386, 846, 314, 79}, 0.55}},
        {QStringLiteral("seraphic_circlet"), {EquipSlot::Helm, {744, 821, 323, 121}, 0.72}},
        // Only the front of the band: the finger hides the rest.
        {QStringLiteral("silver_ring"), {EquipSlot::Accessory, {1161, 815, 212, 90}, 0}}
    };
    return layers;
}

// Shrinks artwork with proper filtering before drawing it. Scaling it down in drawPixmap()
// samples only a few source pixels, which turns chainmail and blade edges into noise.
void drawArt(QPainter& p, const QRectF& target, const QPixmap& sheet, const QRectF& source) {
    const double scale = std::sqrt(std::abs(p.deviceTransform().determinant()));
    const QSize size(qMax(1, qRound(target.width() * scale)), qMax(1, qRound(target.height() * scale)));
    const QRect cell = source.toRect();
    if (size.width() >= cell.width() || size.height() >= cell.height()) {
        p.drawPixmap(target, sheet, source);
        return;
    }
    const QString key = QStringLiteral("paperdoll/%1/%2,%3/%4x%5")
        .arg(sheet.cacheKey()).arg(cell.x()).arg(cell.y()).arg(size.width()).arg(size.height());
    QPixmap scaled;
    if (!QPixmapCache::find(key, &scaled)) {
        scaled = sheet.copy(cell).scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        QPixmapCache::insert(key, scaled);
    }
    p.drawPixmap(target, scaled, QRectF(scaled.rect()));
}

// The weapon in its own coordinates, with the origin right below the crossguard.
QRectF weaponRect(const EquipmentLayer& layer, double units) {
    const double scale = layer.fit * units / layer.source.height();
    return QRectF((layer.source.topLeft() - layer.hilt) * scale, layer.source.size() * scale);
}

QTransform weaponTransform(const Pose& pose, const SwordHand& hand) {
    QTransform transform;
    transform.translate(pose.swordGrip.x() + hand.top.x(), pose.swordGrip.y() + hand.top.y());
    transform.rotate(-5);
    return transform;
}

void drawWeapon(QPainter& p, const QPixmap& sheet, const EquipmentLayer& layer, const Pose& pose,
                const SwordHand& hand, bool closedFist, double units) {
    p.save();
    const auto transform = weaponTransform(pose, hand);
    const QRectF blade = weaponRect(layer, units);
    // The hilt is in front of the arm, but behind the painted fingers closing around it.
    if (closedFist) {
        QPainterPath fist;
        fist.addPolygon(hand.outline.translated(pose.swordGrip));
        fist.closeSubpath();
        QPainterPath visible;
        visible.addRect(transform.mapRect(blade).united(fist.boundingRect()).adjusted(-2, -2, 2, 2));
        p.setClipPath(visible.subtracted(fist), Qt::IntersectClip);
    }
    p.setTransform(transform, true);
    drawArt(p, blade, sheet, layer.source);
    p.restore();
}

void drawWornLayer(QPainter& p, const QPixmap& sheet, const EquipmentLayer& layer, const Pose& pose,
                   double units) {
    const double aspect = layer.source.width() / layer.source.height();
    QRectF target;
    switch (layer.slot) {
    case EquipSlot::Helm: {
        const bool helmet = layer.source.height() > layer.source.width();
        const double width = pose.headWidth + (helmet ? 13 : 3) * units;
        const double height = helmet ? width * 1.18 : width / aspect;
        target = QRectF(pose.forehead.x() - width / 2, pose.forehead.y() - height * layer.fit, width, height);
        break;
    }
    case EquipSlot::Shield: {
        const double height = layer.fit * units;
        const double width = height * aspect;
        target = QRectF(pose.shieldGrip + QPointF(8 * units - width * .48, -height * .53), QSizeF(width, height));
        break;
    }
    default:
        return;
    }
    drawArt(p, target, sheet, layer.source);
}

void drawRing(QPainter& p, const QPixmap& sheet, const EquipmentLayer& layer, const QPointF& grip,
              const FingerFit& finger) {
    const double width = finger.width * 1.1;
    const double height = width * layer.source.height() / layer.source.width();
    p.save();
    p.translate(grip + finger.offset);
    p.rotate(finger.angle);
    drawArt(p, QRectF(-width / 2, -height / 2, width, height), sheet, layer.source);
    p.restore();
}

} // namespace

PaperdollWidget::PaperdollWidget(GameEngine* engine, TileAtlas* atlas, QWidget* parent)
    : QWidget(parent), m_engine(engine), m_atlas(atlas) {
    setObjectName(QStringLiteral("equipmentPortrait"));
    setAccessibleName(m_engine ? m_engine->uiText(QStringLiteral("paperdoll_accessible")) : QString());
    setMinimumSize(145, 204);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    initPartyArt();
    m_partyArt.load(QStringLiteral(":/assets/portraits/party.png"));
    m_equipmentArt.load(QStringLiteral(":/assets/portraits/equipment.png"));
    for (auto it = characterArt().cbegin(); it != characterArt().cend(); ++it) {
        const QString path = QStringLiteral(":/assets/portraits/battle-%1.png").arg(it.key());
        m_battleArt.insert(it.key(), QPixmap(path));
    }
}

void PaperdollWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    QRadialGradient backdrop(QPointF(width() * .52, height() * .35), height() * .71);
    backdrop.setColorAt(0, QColor(94, 75, 56));
    backdrop.setColorAt(0.55, QColor(61, 47, 36));
    backdrop.setColorAt(1, QColor(29, 24, 23));
    p.setBrush(backdrop);
    p.setPen(QPen(QColor(170, 126, 66), 1.5));
    p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 6, 6);

    if (!m_engine || m_engine->party().isEmpty()) return;
    const Character& member = m_engine->party()[m_engine->activePartyIndex()];
    if (m_partyArt.isNull()) {
        const QPixmap face = m_atlas->portraitPixmap(member.portraitId);
        const QSize fit = face.size().scaled(size() * .72, Qt::KeepAspectRatio);
        p.drawPixmap(QRect(QPoint((width() - fit.width()) / 2, (height() - fit.height()) / 2), fit), face);
        return;
    }

    const auto& art = characterArt();
    auto character = art.constFind(member.id);
    if (character == art.cend()) character = art.constFind(QStringLiteral("rowan"));

    const auto& layers = equipmentLayers();
    const auto& equipped = member.equipped;
    const auto weapon = layers.constFind(equipped.value(EquipSlot::Weapon));
    const bool hasShield = equipped.contains(EquipSlot::Shield);
    const int armor = armorPose(equipped.value(EquipSlot::Armor));
    const auto battle = m_battleArt.constFind(character.key());
    const bool battlePose = (weapon != layers.cend() || hasShield || armor != 0) &&
                           battle != m_battleArt.cend() && !battle->isNull();
    const Pose& pose = battlePose ? character->battle[armor] : character->idle;
    const QPixmap& sheet = battlePose ? *battle : m_partyArt;
    const int col = battlePose ? armor : character->idleCell % 2;
    const int row = battlePose ? 0 : character->idleCell / 2;
    const int cellWidth = sheet.width() / (battlePose ? 3 : 2);
    const int cellHeight = sheet.height() / (battlePose ? 1 : 2);
    const QRect cell(col * cellWidth, row * cellHeight, cellWidth, cellHeight);

    const double units = pose.figureHeight / 565.0;
    QRectF framing(pose.forehead.x() - 220.5 * units, pose.soles - 597 * units, 441 * units, 630 * units);
    if (weapon != layers.cend()) {
        // A long blade can extend above the figure. Fit it before applying the viewport clip.
        const QRectF blade = weaponTransform(pose, character->swordHand).mapRect(weaponRect(*weapon, units));
        const double margin = 10 * units;
        framing |= blade.adjusted(-margin, -margin, margin, margin);
    }
    const double scale = qMin((width() - 10) / framing.width(), (height() - 4) / framing.height());
    p.setClipRect(rect().adjusted(3, 3, -3, -3));
    p.translate(width() * .5, height() * .5);
    p.scale(scale, scale);
    p.translate(-framing.center());

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(30, 20, 16, 125));
    p.drawEllipse(QPointF(pose.forehead.x(), pose.soles - 4 * units), 98 * units, 14 * units);

    drawArt(p, QRectF(0, 0, cellWidth, cellHeight), sheet, cell);
    if (weapon != layers.cend()) drawWeapon(p, m_equipmentArt, *weapon, pose, character->swordHand, battlePose, units);
    for (EquipSlot slot : {EquipSlot::Helm, EquipSlot::Shield}) {
        const auto layer = layers.constFind(equipped.value(slot));
        if (layer != layers.cend()) drawWornLayer(p, m_equipmentArt, *layer, pose, units);
    }
    const auto ring = layers.constFind(equipped.value(EquipSlot::Accessory));
    if (ring != layers.cend()) {
        const bool swordHand = battlePose && hasShield;
        const FingerFit& finger = !battlePose ? character->idleRing
                                : swordHand   ? character->swordHandRing
                                              : character->battleRing;
        drawRing(p, m_equipmentArt, *ring, swordHand ? pose.swordGrip : pose.shieldGrip, finger);
    }
}
