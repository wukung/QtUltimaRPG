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

// The painted figure for an armor: a cell of battle-<member>.png, or of battle-ext-<member>.png.
struct ArmorPose {
    int cell = 0;
    bool extSheet = false;
};

// Armor without an entry looks like everyday clothes.
ArmorPose armorPose(const QString& id) {
    static const QHash<QString, ArmorPose> poses{
        {QStringLiteral("leather_brigandine"), {1}},
        {QStringLiteral("snow_leather_armor"), {1}},
        {QStringLiteral("chainmail_hauberk"), {2}},
        {QStringLiteral("white_silk_robe"), {0, true}},
        {QStringLiteral("moonborn_vestments"), {1, true}},
        {QStringLiteral("crimson_duelist_coat"), {2, true}},
        {QStringLiteral("druid_mantle"), {3, true}}
    };
    return poses.value(id);
}

struct EquipmentLayer {
    EquipSlot slot;
    QRectF source;
    // Height for weapons/staves/shields, position of the headband for headgear. Unused for rings.
    double fit;
    // Weapons: middle of the handle right below the crossguard. Staves: hilt.x is the shaft centerline.
    // Headgear: hilt.x is the middle of the face if a plume makes the picture lopsided.
    QPointF hilt = {};
    bool extSheet = false;
    // Headgear painted from below: the lining and far rim, which the head hides when it is worn.
    QPolygonF opening = {};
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
        {QStringLiteral("slasher_sword"), {EquipSlot::Weapon, {28, 28, 149, 688}, 306, {102, 514}, true}},
        {QStringLiteral("silver_sword"), {EquipSlot::Weapon, {217, 28, 114, 689}, 290, {273.5, 509}, true}},
        {QStringLiteral("syndicator_dagger"), {EquipSlot::Weapon, {371, 28, 131, 490}, 182, {442.5, 424}, true}},
        {QStringLiteral("snow_broadsword"), {EquipSlot::Weapon, {542, 28, 114, 681}, 284, {599, 530}, true}},
        {QStringLiteral("vance_rapier"), {EquipSlot::Weapon, {696, 28, 180, 686}, 296, {763.9, 573}, true}},
        {QStringLiteral("moonlight_staff"), {EquipSlot::Weapon, {28, 757, 165, 717}, 490, {111.0, 0}, true}},
        {QStringLiteral("verdant_staff"), {EquipSlot::Weapon, {233, 757, 183, 724}, 500, {327.7, 0}, true}},
        {QStringLiteral("astral_scepter"), {EquipSlot::Weapon, {456, 757, 245, 717}, 510, {578.0, 0}, true}},
        {QStringLiteral("snow_buckler"), {EquipSlot::Shield, {741, 757, 241, 298}, 162, {}, true}},
        {QStringLiteral("vance_buckler"), {EquipSlot::Shield, {1022, 757, 224, 280}, 152, {}, true}},
        {QStringLiteral("snow_fur_hat"), {EquipSlot::Helm, {28, 1521, 247, 212}, 0.72, {}, true,
            {{28, 1712}, {46, 1709}, {63, 1701}, {82, 1690}, {107, 1683}, {127, 1680}, {152, 1677}, {177, 1681}, {202, 1687},
             {219, 1692}, {242, 1700}, {258, 1708}, {275, 1711}, {275, 1734}, {28, 1734}}}},
        {QStringLiteral("brass_helmet"), {EquipSlot::Helm, {315, 1521, 228, 339}, 0.67, {418, 0}, true}},
        // Upper bezel/front-band crops for finger fitting
        {QStringLiteral("lunar_jade_ring"), {EquipSlot::Accessory, {600, 1524, 198, 86}, 0, {}, true}},
        {QStringLiteral("amber_leaf_ring"), {EquipSlot::Accessory, {874, 1524, 202, 84}, 0, {}, true}},
        {QStringLiteral("ancient_coin"), {EquipSlot::Accessory, {1164, 1528, 186, 98}, 0, {}, true}}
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

// Where a weapon lies in the figure's cell. Framing, painting and the tests all use it.
struct WeaponPlacement {
    QTransform transform;   // from the weapon's own coordinates, where its handle is vertical
    QRectF rect;
    QPainterPath hands;     // painted fingers in front of the handle
};

QPainterPath closedPath(const QPolygonF& outline) {
    QPainterPath path;
    path.addPolygon(outline);
    path.closeSubpath();
    return path;
}

// The origin is right below the crossguard, which rests on the right fist.
WeaponPlacement placeSword(const EquipmentLayer& layer, const Pose& pose, const CharacterArt& art, double units) {
    WeaponPlacement placement;
    const double scale = layer.fit * units / layer.source.height();
    placement.rect = QRectF((layer.source.topLeft() - layer.hilt) * scale, layer.source.size() * scale);
    placement.transform.translate(pose.swordGrip.x() + art.swordHand.top.x(), pose.swordGrip.y() + art.swordHand.top.y());
    placement.transform.rotate(-5);
    placement.hands = closedPath(art.swordHand.outline.translated(pose.swordGrip));
    return placement;
}

// The shaft runs through both fists. The origin is in the left one, the lower of the two.
WeaponPlacement placeStaff(const EquipmentLayer& layer, const Pose& pose, const CharacterArt& art, double units) {
    WeaponPlacement placement;
    const QPointF upper = pose.swordGrip + art.swordHand.top * 0.45;
    const QPointF lower = pose.shieldGrip;
    const QPointF span = upper - lower;
    placement.transform.translate(lower.x(), lower.y());
    placement.transform.rotate(std::atan2(span.x(), -span.y()) * 180.0 / 3.14159265358979);

    const double height = layer.fit * units;
    const double scale = height / layer.source.height();
    const double shaft = (layer.hilt.x() - layer.source.left()) * scale;
    // Position the lower ferrule comfortably past the left hand so the ornate finial rises prominently above the right hand.
    const double bottom = qMax(height * 0.27, (height - std::hypot(span.x(), span.y())) * 0.36);
    placement.rect = QRectF(-shaft, bottom - height, layer.source.width() * scale, height);
    placement.hands = closedPath(art.swordHand.outline.translated(pose.swordGrip))
                          .united(closedPath(art.leftFist.translated(pose.shieldGrip)));
    return placement;
}

void drawWeapon(QPainter& p, const QPixmap& sheet, const EquipmentLayer& layer, const WeaponPlacement& weapon,
                bool closedFists) {
    p.save();
    // The handle is in front of the arm, but behind the painted fingers closing around it.
    if (closedFists) {
        QPainterPath visible;
        visible.addRect(weapon.transform.mapRect(weapon.rect).united(weapon.hands.boundingRect()).adjusted(-2, -2, 2, 2));
        p.setClipPath(visible.subtracted(weapon.hands), Qt::IntersectClip);
    }
    p.setTransform(weapon.transform, true);
    drawArt(p, weapon.rect, sheet, layer.source);
    p.restore();
}

// Where headgear or a shield lies in the figure's cell.
QRectF wornRect(const EquipmentLayer& layer, const Pose& pose, double units) {
    const double aspect = layer.source.width() / layer.source.height();
    switch (layer.slot) {
    case EquipSlot::Helm: {
        const bool tallHelm = layer.source.height() > layer.source.width();
        const double width = pose.headWidth + (tallHelm ? (layer.extSheet ? 28 : 13) : (layer.extSheet ? 18 : 3)) * units;
        const double height = tallHelm ? width * (layer.extSheet ? 1.0 / aspect : 1.18) : width / aspect;
        const double middle = layer.hilt.isNull() ? 0.5 : (layer.hilt.x() - layer.source.x()) / layer.source.width();
        return QRectF(pose.forehead.x() - width * middle, pose.forehead.y() - height * layer.fit, width, height);
    }
    case EquipSlot::Shield: {
        const double height = layer.fit * units;
        const double width = height * aspect;
        return QRectF(pose.shieldGrip + QPointF(8 * units - width * .48, -height * .53), QSizeF(width, height));
    }
    default:
        return {};
    }
}

void drawWornLayer(QPainter& p, const QPixmap& sheet, const EquipmentLayer& layer, const Pose& pose,
                   double units) {
    const QRectF target = wornRect(layer, pose, units);
    p.save();
    if (!layer.opening.isEmpty()) {
        const double scale = target.width() / layer.source.width();
        const QTransform toTarget(scale, 0, 0, target.height() / layer.source.height(),
                                  target.x() - layer.source.x() * scale,
                                  target.y() - layer.source.y() * target.height() / layer.source.height());
        QPainterPath visible;
        visible.addRect(target.adjusted(-2, -2, 2, 2));
        p.setClipPath(visible.subtracted(closedPath(toTarget.map(layer.opening))), Qt::IntersectClip);
    }
    drawArt(p, target, sheet, layer.source);
    p.restore();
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

// Everything about the active member that depends on the equipment, decided in one place.
struct PaperdollWidget::Figure {
    const CharacterArt& art;
    const Pose& pose;
    const QPixmap& sheet;
    QRect cell;
    bool battle;      // fists closed around weapon and shield, instead of hanging down
    double units;     // figure height relative to the one the equipment was measured on
    const EquipmentLayer* weaponLayer = nullptr;
    WeaponPlacement weapon;
    QTransform toWidget;
};

PaperdollWidget::Figure PaperdollWidget::resolveFigure(const Character& member) const {
    const auto& arts = characterArt();
    auto art = arts.constFind(member.id);
    if (art == arts.cend()) art = arts.constFind(QStringLiteral("rowan"));

    const auto& layers = equipmentLayers();
    const QString weaponId = member.equipped.value(EquipSlot::Weapon);
    const auto weapon = layers.constFind(weaponId);
    const bool armed = weapon != layers.cend() || layers.contains(member.equipped.value(EquipSlot::Shield));

    ArmorPose armor = armorPose(member.equipped.value(EquipSlot::Armor));
    const auto battle = m_battleArt.constFind(art.key());
    const auto battleExt = m_battleExtArt.constFind(art.key());
    if (armor.extSheet && (battleExt == m_battleExtArt.cend() || battleExt->isNull())) armor = {};
    const bool hasBattle = battle != m_battleArt.cend() && !battle->isNull();

    auto figure = [&](const Pose& pose, const QPixmap& sheet, int columns, int rows, int index, bool fists) {
        const QSize size(sheet.width() / columns, sheet.height() / rows);
        const QPoint corner(index % columns * size.width(), index / columns * size.height());
        return Figure{*art, pose, sheet, QRect(corner, size), fists, pose.figureHeight / 565.0};
    };
    Figure f = armor.extSheet ? figure(art->battleExt[armor.cell], *battleExt, int(art->battleExt.size()), 1, armor.cell, true)
             : hasBattle && (armed || armor.cell != 0)
                 ? figure(art->battle[armor.cell], *battle, int(art->battle.size()), 1, armor.cell, true)
                 : figure(art->idle, m_partyArt, 2, 2, art->idleCell, false);

    QRectF framing(f.pose.forehead.x() - 220.5 * f.units, f.pose.soles - 597 * f.units, 441 * f.units, 630 * f.units);
    if (weapon != layers.cend()) {
        const bool staff = m_engine->itemDb().value(weaponId).isStaff;
        f.weaponLayer = &*weapon;
        f.weapon = (staff ? placeStaff : placeSword)(*weapon, f.pose, f.art, f.units);
        const double margin = 10 * f.units;
        framing |= f.weapon.transform.mapRect(f.weapon.rect).adjusted(-margin, -margin, margin, margin);
    }
    const auto helm = layers.constFind(member.equipped.value(EquipSlot::Helm));
    if (helm != layers.cend()) framing |= wornRect(*helm, f.pose, f.units);
    const double scale = qMin((width() - 10) / framing.width(), (height() - 4) / framing.height());
    f.toWidget.translate(width() * .5, height() * .5);
    f.toWidget.scale(scale, scale);
    f.toWidget.translate(-framing.center().x(), -framing.center().y());
    return f;
}

PaperdollWidget::Grip PaperdollWidget::weaponGrip() const {
    if (!m_engine || m_engine->party().isEmpty() || m_partyArt.isNull()) return {};
    const Figure f = resolveFigure(m_engine->party()[m_engine->activePartyIndex()]);
    if (!f.weaponLayer) return {};
    // The handle is the vertical line through the origin of the weapon's own coordinates.
    const QTransform weapon = f.weapon.transform * f.toWidget;
    return {{weapon.map(QPointF(0, f.weapon.rect.bottom())), weapon.map(QPointF(0, f.weapon.rect.top()))},
            f.toWidget.map(f.pose.swordGrip), f.toWidget.map(f.pose.shieldGrip)};
}

PaperdollWidget::Headgear PaperdollWidget::headgear() const {
    if (!m_engine || m_engine->party().isEmpty() || m_partyArt.isNull()) return {};
    const Character& member = m_engine->party()[m_engine->activePartyIndex()];
    const auto& layers = equipmentLayers();
    const auto helm = layers.constFind(member.equipped.value(EquipSlot::Helm));
    if (helm == layers.cend()) return {};
    const Figure f = resolveFigure(member);
    return {f.toWidget.mapRect(wornRect(*helm, f.pose, f.units)), f.toWidget.map(f.pose.forehead)};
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

    const Figure figure = resolveFigure(member);
    const Pose& pose = figure.pose;
    const double units = figure.units;
    p.setClipRect(rect().adjusted(3, 3, -3, -3));
    p.setTransform(figure.toWidget, true);

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(30, 20, 16, 125));
    p.drawEllipse(QPointF(pose.forehead.x(), pose.soles - 4 * units), 98 * units, 14 * units);

    drawArt(p, QRectF(QPointF(), figure.cell.size()), figure.sheet, figure.cell);

    auto sheetFor = [&](const EquipmentLayer& layer) -> const QPixmap& {
        return layer.extSheet && !m_equipmentExtArt.isNull() ? m_equipmentExtArt : m_equipmentArt;
    };
    const auto& layers = equipmentLayers();
    const auto helm = layers.constFind(member.equipped.value(EquipSlot::Helm));
    const auto shield = layers.constFind(member.equipped.value(EquipSlot::Shield));
    const auto ring = layers.constFind(member.equipped.value(EquipSlot::Accessory));

    if (figure.weaponLayer) {
        drawWeapon(p, sheetFor(*figure.weaponLayer), *figure.weaponLayer, figure.weapon, figure.battle);
    }
    if (helm != layers.cend()) drawWornLayer(p, sheetFor(*helm), *helm, pose, units);
    if (shield != layers.cend()) drawWornLayer(p, sheetFor(*shield), *shield, pose, units);
    if (ring != layers.cend()) {
        const bool swordHand = figure.battle && shield != layers.cend();
        const FingerFit& finger = !figure.battle ? figure.art.idleRing
                                : swordHand      ? figure.art.swordHandRing
                                                 : figure.art.battleRing;
        drawRing(p, sheetFor(*ring), *ring, swordHand ? pose.swordGrip : pose.shieldGrip, finger);
    }
}
