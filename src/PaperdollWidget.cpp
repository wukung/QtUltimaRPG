#include "StatusPanelWidget.h"
#include <QPainter>
#include <QPainterPath>
#include <QPixmapCache>
#include <QRadialGradient>
#include <array>
#include <cmath>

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
    QPolygonF leftFist;       // painted in front of two-handed staves, relative to shieldGrip
    FingerFit idleRing;       // relaxed left hand
    FingerFit battleRing;     // left fist
    FingerFit swordHandRing;  // right fist, used while a shield covers the left one
    int idleCell;
    Pose idle;
    std::array<Pose, 3> battle;
    std::array<Pose, 4> battleExt;  // white_silk_robe, moonborn_vestments, crimson_duelist_coat, druid_mantle
};

const QHash<QString, CharacterArt>& characterArt() {
    // Landmarks are in pixels relative to the source cell. Each battle pose is painted
    // as a complete figure so every armor has natural folds, lighting, and arm contours.
    static const QHash<QString, CharacterArt> art{
        {QStringLiteral("rowan"), {{{{-18, -19}, {-15, -23}, {-10, -25}, {-6, -27}, {-1, -29}, {5, -30}, {12, -28}, {18, -27}, {24, -25},
              {25, -21}, {26, -10}, {24, -8}, {21, -8}, {18, -9}, {19, 0}, {18, 8}, {18, 17}, {16, 22},
              {14, 27}, {8, 28}, {0, 29}, {-8, 28}, {-13, 24}, {-30, 17}, {-30, -13}}, {-3, -27}},
            {{29, -28}, {-10, -20}, {-21, -8}, {-20, 8}, {-11, 9}, {-13, 15}, {1, 30}, {20, 27}, {29, 17}},
            {{3, 6.5}, 7, 8}, {{10, 18}, 10, -108}, {{-4, 11.7}, 11.5, 93},
            0, {{311, 57}, 59, {225, 325}, {393, 327}, 597, 565}, {{
            {{265, 62}, 102, {160, 373}, {373, 419}, 996, 981},
            {{248, 62}, 102, {144, 373}, {359, 419}, 996, 981},
            {{245, 62}, 102, {137, 373}, {353, 419}, 996, 981}
        }}, {{
            {{265, 62}, 102, {160, 373}, {375, 418}, 1000, 986},
            {{265, 62}, 102, {161, 373}, {373, 419}, 1001, 987},
            {{265, 62}, 102, {160, 373}, {373, 419}, 999, 986},
            {{265, 63}, 102, {156, 375}, {370, 421}, 999, 986}
        }}}},
        {QStringLiteral("lyra"), {{{{-18, -15}, {-16, -18}, {-12, -20}, {-7, -22}, {-1, -25}, {4, -26}, {12, -25}, {18, -23}, {21, -21},
              {22, -13}, {22, -6}, {20, -2}, {17, -3}, {17, 2}, {16, 11}, {14, 17}, {13, 22}, {10, 26},
              {2, 28}, {-7, 29}, {-13, 25}, {-30, 18}, {-30, -10}}, {-4, -24}},
            {{-30, -28}, {-30, -7}, {-20, 31}, {15, 31}, {14, 21}, {29, 6}, {29, -28}, {17, -22}},
            {{2.6, 5}, 5.5, 10}, {{0.5, 13}, 9, -98}, {{-4, 13}, 11.5, 91},
            1, {{306, 70}, 56, {225, 326}, {390, 329}, 596, 552}, {{
            {{266, 63}, 101, {173, 369}, {352, 404}, 1005, 991},
            {{254, 63}, 101, {161, 367}, {341, 403}, 1005, 991},
            {{245, 63}, 101, {151, 370}, {332, 405}, 1005, 991}
        }}, {{
            {{266, 64}, 101, {173, 370}, {352, 405}, 1006, 992},
            {{266, 64}, 101, {173, 370}, {348, 416}, 1006, 993},
            {{266, 63}, 101, {173, 369}, {354, 415}, 1006, 993},
            {{266, 63}, 101, {173, 369}, {350, 405}, 1006, 994}
        }}}},
        {QStringLiteral("seraphina"), {{{{-17, -18}, {-14, -21}, {-8, -23}, {-1, -24}, {6, -25}, {11, -26}, {18, -25}, {24, -24}, {28, -19},
              {28, -12}, {28, -3}, {25, -1}, {22, -2}, {21, 0}, {21, 8}, {20, 17}, {19, 25}, {17, 29},
              {8, 31}, {-3, 32}, {-12, 30}, {-16, 23}, {-30, 8}, {-30, -13}}, {-2, -24}},
            {{-21, -14}, {-19, 12}, {-7, 25}, {14, 23}, {29, 5}, {29, -28}, {16, -19}, {-11, -20}},
            {{4.8, 3.6}, 5.8, 10}, {{1, 14}, 9, -100}, {{-4, 14}, 12, 93},
            2, {{311, 70}, 59, {226, 336}, {397, 338}, 605, 566}, {{
            {{279, 61}, 104, {158, 374}, {370, 398}, 1009, 995},
            {{252, 61}, 104, {132, 374}, {347, 398}, 1009, 995},
            {{227, 61}, 104, {108, 374}, {321, 398}, 1009, 995}
        }}, {{
            {{279, 63}, 104, {155, 379}, {370, 404}, 1010, 1001},
            {{279, 63}, 104, {156, 378}, {369, 405}, 1010, 1001},
            {{279, 63}, 104, {156, 375}, {367, 400}, 1010, 1001},
            {{279, 63}, 104, {161, 374}, {368, 402}, 1010, 1001}
        }}}},
        {QStringLiteral("pippa"), {{{{-15, -20}, {-12, -23}, {-7, -26}, {2, -27}, {10, -27}, {16, -26}, {18, -22}, {20, -12}, {19, -8},
              {17, -9}, {16, -2}, {16, 8}, {13, 15}, {12, 21}, {9, 24}, {2, 27}, {-7, 28}, {-13, 25},
              {-30, 13}, {-30, -12}}, {-4, -25}},
            {{29, -28}, {23, -28}, {18, -20}, {2, -24}, {-14, -17}, {-18, 1}, {-7, 22}, {12, 26}, {29, 8}},
            {{3.7, 3}, 5.5, 13}, {{7.5, 15}, 8.5, -84}, {{-4, 8.7}, 11.5, 92},
            3, {{309, 68}, 60, {223, 337}, {395, 338}, 606, 566}, {{
            {{269, 57}, 104, {199, 349}, {358, 386}, 1000, 987},
            {{250, 57}, 104, {181, 349}, {342, 386}, 1000, 987},
            {{237, 57}, 104, {169, 349}, {330, 386}, 1000, 987}
        }}, {{
            {{269, 58}, 104, {195, 356}, {356, 396}, 1003, 992},
            {{269, 57}, 104, {198, 352}, {355, 389}, 1004, 992},
            {{269, 59}, 104, {197, 361}, {356, 398}, 1003, 992},
            {{269, 58}, 104, {194, 364}, {356, 400}, 1003, 992}
        }}}}
    };
    return art;
}

int armorPose(const QString& id) {
    if (id == QStringLiteral("leather_brigandine") || id == QStringLiteral("snow_leather_armor")) return 1;
    if (id == QStringLiteral("chainmail_hauberk")) return 2;
    return 0;
}

int extArmorIndex(const QString& id) {
    if (id == QStringLiteral("white_silk_robe")) return 0;
    if (id == QStringLiteral("moonborn_vestments")) return 1;
    if (id == QStringLiteral("crimson_duelist_coat")) return 2;
    if (id == QStringLiteral("druid_mantle")) return 3;
    return -1;
}

struct EquipmentLayer {
    EquipSlot slot;
    QRectF source;
    // Height for weapons/staves/shields, position of the headband for headgear. Unused for rings.
    double fit;
    // Weapons: middle of the handle right below the crossguard. Staves: hilt.x is the shaft centerline.
    QPointF hilt = {};
    bool extSheet = false;
    bool isStaff = false;
};

const QHash<QString, EquipmentLayer>& equipmentLayers() {
    static const QHash<QString, EquipmentLayer> layers{
        // Original equipment.png sprite sheet (preserved untouched for test landmarks)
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
        {QStringLiteral("silver_ring"), {EquipSlot::Accessory, {1161, 815, 212, 90}, 0}},

        // Painted equipment-ext.png sprite sheet (1405x1888)
        {QStringLiteral("slasher_sword"), {EquipSlot::Weapon, {28, 28, 149, 688}, 306, {102, 514}, true, false}},
        {QStringLiteral("silver_sword"), {EquipSlot::Weapon, {217, 28, 114, 689}, 290, {273.5, 509}, true, false}},
        {QStringLiteral("syndicator_dagger"), {EquipSlot::Weapon, {371, 28, 131, 490}, 182, {442.5, 424}, true, false}},
        {QStringLiteral("snow_broadsword"), {EquipSlot::Weapon, {542, 28, 114, 681}, 284, {599, 530}, true, false}},
        {QStringLiteral("vance_rapier"), {EquipSlot::Weapon, {696, 28, 180, 686}, 296, {763.9, 573}, true, false}},
        {QStringLiteral("moonlight_staff"), {EquipSlot::Weapon, {28, 757, 165, 717}, 490, {111.0, 0}, true, true}},
        {QStringLiteral("verdant_staff"), {EquipSlot::Weapon, {233, 757, 183, 724}, 500, {327.7, 0}, true, true}},
        {QStringLiteral("astral_scepter"), {EquipSlot::Weapon, {456, 757, 245, 717}, 510, {578.0, 0}, true, true}},
        {QStringLiteral("snow_buckler"), {EquipSlot::Shield, {741, 757, 241, 298}, 162, {}, true, false}},
        {QStringLiteral("vance_buckler"), {EquipSlot::Shield, {1022, 757, 224, 280}, 152, {}, true, false}},
        {QStringLiteral("snow_fur_hat"), {EquipSlot::Helm, {28, 1521, 247, 212}, 0.89, {}, true, false}},
        {QStringLiteral("brass_helmet"), {EquipSlot::Helm, {315, 1521, 228, 339}, 0.67, {}, true, false}},
        // Upper bezel/front-band crops for finger fitting
        {QStringLiteral("lunar_jade_ring"), {EquipSlot::Accessory, {600, 1524, 198, 86}, 0, {}, true, false}},
        {QStringLiteral("amber_leaf_ring"), {EquipSlot::Accessory, {874, 1524, 202, 84}, 0, {}, true, false}},
        {QStringLiteral("ancient_coin"), {EquipSlot::Accessory, {1164, 1528, 186, 98}, 0, {}, true, false}}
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

// Aligns a tall vertical staff diagonally through both fists (lower left hand -> upper right hand).
QTransform staffTransform(const Pose& pose, const SwordHand& hand) {
    const QPointF rHand = pose.swordGrip + hand.top * 0.45;
    const QPointF lHand = pose.shieldGrip;
    QPointF dir = rHand - lHand;
    const double len = std::hypot(dir.x(), dir.y());
    if (len < 1e-3) dir = QPointF(-0.9, -0.25);
    else dir /= len;
    const double angleDeg = std::atan2(dir.x(), -dir.y()) * 180.0 / 3.14159265358979;
    QTransform transform;
    transform.translate(lHand.x(), lHand.y());
    transform.rotate(angleDeg);
    return transform;
}

QRectF staffLocalRect(const EquipmentLayer& layer, const Pose& pose, const SwordHand& hand, double units) {
    const double height = layer.fit * units;
    const double scale = height / layer.source.height();
    const double width = layer.source.width() * scale;
    const double shaftOffset = (layer.hilt.x() - layer.source.left()) * scale;
    const double handSpan = std::hypot((pose.swordGrip + hand.top * 0.45 - pose.shieldGrip).x(),
                                       (pose.swordGrip + hand.top * 0.45 - pose.shieldGrip).y());
    // Position the lower ferrule comfortably past the left hand so the ornate finial rises prominently above the right hand.
    const double bottomPastLeftHand = height * 0.27;
    const double yBottom = qMax(bottomPastLeftHand, (height - handSpan) * 0.36);
    return QRectF(-shaftOffset, yBottom - height, width, height);
}

void drawPaintedStaff(QPainter& p, const QPixmap& sheet, const EquipmentLayer& layer, const Pose& pose,
                      const SwordHand& hand, const QPolygonF& leftFist, bool closedFist, double units) {
    p.save();
    const auto transform = staffTransform(pose, hand);
    const QRectF localRect = staffLocalRect(layer, pose, hand, units);
    const QRectF bounds = transform.mapRect(localRect).adjusted(-8, -8, 8, 8);
    if (closedFist) {
        QPainterPath hands;
        hands.addPolygon(hand.outline.translated(pose.swordGrip));
        hands.closeSubpath();
        if (!leftFist.isEmpty()) {
            QPainterPath lf;
            lf.addPolygon(leftFist.translated(pose.shieldGrip));
            lf.closeSubpath();
            hands = hands.united(lf);
        }
        QPainterPath visible;
        visible.addRect(bounds.united(hands.boundingRect()));
        p.setClipPath(visible.subtracted(hands), Qt::IntersectClip);
    }
    p.setTransform(transform, true);
    drawArt(p, localRect, sheet, layer.source);
    p.restore();
}

void drawWornLayer(QPainter& p, const QPixmap& sheet, const EquipmentLayer& layer, const Pose& pose,
                   double units) {
    const double aspect = layer.source.width() / layer.source.height();
    QRectF target;
    switch (layer.slot) {
    case EquipSlot::Helm: {
        const bool tallHelm = layer.source.height() > layer.source.width();
        const double width = pose.headWidth + (tallHelm ? (layer.extSheet ? 28 : 13) : (layer.extSheet ? 24 : 3)) * units;
        const double height = tallHelm ? width * (layer.extSheet ? 1.0 / aspect : 1.18) : width / aspect;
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
    const double width = finger.width * (layer.extSheet ? 1.2 : 1.1);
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
    m_equipmentExtArt.load(QStringLiteral(":/assets/portraits/equipment-ext.png"));
    for (auto it = characterArt().cbegin(); it != characterArt().cend(); ++it) {
        m_battleArt.insert(it.key(), QPixmap(QStringLiteral(":/assets/portraits/battle-%1.png").arg(it.key())));
        m_battleExtArt.insert(it.key(), QPixmap(QStringLiteral(":/assets/portraits/battle-ext-%1.png").arg(it.key())));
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
    const auto shield = layers.constFind(equipped.value(EquipSlot::Shield));
    const auto helm = layers.constFind(equipped.value(EquipSlot::Helm));
    const auto ring = layers.constFind(equipped.value(EquipSlot::Accessory));

    const QString armorId = equipped.value(EquipSlot::Armor);
    const int extIdx = extArmorIndex(armorId);
    const auto battleExt = m_battleExtArt.constFind(character.key());
    const bool useExtArmor = (extIdx >= 0) && battleExt != m_battleExtArt.cend() && !battleExt->isNull();

    const int armor = armorPose(armorId);
    const auto battle = m_battleArt.constFind(character.key());
    const bool hasBattle = battle != m_battleArt.cend() && !battle->isNull();
    const bool battlePose = useExtArmor ||
                            ((weapon != layers.cend() || shield != layers.cend() || armor != 0) && hasBattle);

    const Pose& pose = useExtArmor ? character->battleExt[extIdx]
                     : battlePose  ? character->battle[armor]
                                   : character->idle;
    const QPixmap& sheet = useExtArmor ? *battleExt
                         : battlePose  ? *battle
                                       : m_partyArt;
    const int cols = useExtArmor ? 4 : (battlePose ? 3 : 2);
    const int rows = battlePose ? 1 : 2;
    const int col = useExtArmor ? extIdx : (battlePose ? armor : character->idleCell % 2);
    const int row = battlePose ? 0 : character->idleCell / 2;
    const int cellWidth = sheet.width() / cols;
    const int cellHeight = sheet.height() / rows;
    const QRect cell(col * cellWidth, row * cellHeight, cellWidth, cellHeight);

    const double units = pose.figureHeight / 565.0;
    QRectF framing(pose.forehead.x() - 220.5 * units, pose.soles - 597 * units, 441 * units, 630 * units);
    if (weapon != layers.cend()) {
        if (weapon->isStaff) {
            const QRectF sRect = staffTransform(pose, character->swordHand)
                                     .mapRect(staffLocalRect(*weapon, pose, character->swordHand, units));
            const double margin = 10 * units;
            framing |= sRect.adjusted(-margin, -margin, margin, margin);
        } else {
            const QRectF blade = weaponTransform(pose, character->swordHand).mapRect(weaponRect(*weapon, units));
            const double margin = 10 * units;
            framing |= blade.adjusted(-margin, -margin, margin, margin);
        }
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

    auto sheetFor = [&](const EquipmentLayer& layer) -> const QPixmap& {
        return layer.extSheet && !m_equipmentExtArt.isNull() ? m_equipmentExtArt : m_equipmentArt;
    };

    if (weapon != layers.cend()) {
        if (weapon->isStaff) {
            drawPaintedStaff(p, sheetFor(*weapon), *weapon, pose, character->swordHand, character->leftFist, battlePose, units);
        } else {
            drawWeapon(p, sheetFor(*weapon), *weapon, pose, character->swordHand, battlePose, units);
        }
    }
    if (helm != layers.cend()) drawWornLayer(p, sheetFor(*helm), *helm, pose, units);
    if (shield != layers.cend()) drawWornLayer(p, sheetFor(*shield), *shield, pose, units);
    if (ring != layers.cend()) {
        const bool swordHand = battlePose && shield != layers.cend();
        const FingerFit& finger = !battlePose ? character->idleRing
                                : swordHand   ? character->swordHandRing
                                              : character->battleRing;
        drawRing(p, sheetFor(*ring), *ring, swordHand ? pose.swordGrip : pose.shieldGrip, finger);
    }
}
