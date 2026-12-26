#include "StatusPanelWidget.h"
#include <QPainter>
#include <QRadialGradient>

static void initPartyArt() { Q_INIT_RESOURCE(party_art); }

namespace {

struct Pose {
    int cell;
    QPointF forehead;
    double headWidth;
    QRectF torso;
    QPointF weaponHand;
    QPointF shieldHand;
};

Pose poseFor(const QString& id) {
    // Landmarks are measured in the native pixels of each cell in party.png.
    if (id == QStringLiteral("lyra")) {
        return {1, {306, 70}, 64, {240, 124, 133, 146}, {225, 326}, {390, 329}};
    }
    if (id == QStringLiteral("seraphina")) {
        return {2, {311, 70}, 65, {240, 122, 144, 147}, {226, 336}, {397, 338}};
    }
    if (id == QStringLiteral("pippa")) {
        return {3, {309, 68}, 69, {238, 123, 145, 148}, {223, 337}, {395, 338}};
    }
    return {0, {311, 57}, 68, {233, 109, 156, 157}, {225, 325}, {393, 327}};
}

struct EquipmentLayer {
    EquipSlot slot;
    QRectF source;
    // Height for weapons and shields, width for the ring, armor scale or headband position.
    double fit;
};

const QHash<QString, EquipmentLayer>& equipmentLayers() {
    static const QHash<QString, EquipmentLayer> layers{
        {QStringLiteral("wooden_sword"), {EquipSlot::Weapon, {134, 29, 98, 343}, 185}},
        {QStringLiteral("iron_blade"), {EquipSlot::Weapon, {481, 18, 124, 357}, 231}},
        {QStringLiteral("knight_longsword"), {EquipSlot::Weapon, {851, 7, 110, 369}, 267}},
        {QStringLiteral("astral_greatsword"), {EquipSlot::Weapon, {1201, 7, 132, 370}, 316}},
        {QStringLiteral("iron_shield"), {EquipSlot::Shield, {47, 419, 264, 281}, 130}},
        {QStringLiteral("kite_shield"), {EquipSlot::Shield, {445, 401, 196, 315}, 176}},
        {QStringLiteral("leather_brigandine"), {EquipSlot::Armor, {786, 420, 239, 293}, 1.0}},
        {QStringLiteral("chainmail_hauberk"), {EquipSlot::Armor, {1129, 417, 276, 298}, 1.06}},
        {QStringLiteral("steel_helm"), {EquipSlot::Helm, {73, 747, 218, 309}, 0.43}},
        {QStringLiteral("moon_circlet"), {EquipSlot::Helm, {386, 846, 314, 79}, 0.55}},
        {QStringLiteral("seraphic_circlet"), {EquipSlot::Helm, {744, 821, 323, 121}, 0.72}},
        {QStringLiteral("silver_ring"), {EquipSlot::Accessory, {1161, 815, 212, 177}, 17}}
    };
    return layers;
}

void drawWeapon(QPainter& p, const QPixmap& sheet, const EquipmentLayer& layer, const Pose& pose) {
    const double width = layer.fit * layer.source.width() / layer.source.height();
    p.save();
    p.translate(pose.weaponHand);
    p.rotate(-17);
    // The base portrait is painted over the grip, so the fingers sit in front of it.
    p.drawPixmap(QRectF(-width * .5, -layer.fit * .87, width, layer.fit), sheet, layer.source);
    p.restore();
}

void drawWornLayer(QPainter& p, const QPixmap& sheet, const EquipmentLayer& layer, const Pose& pose, bool hasShield) {
    const double aspect = layer.source.width() / layer.source.height();
    QRectF target;
    switch (layer.slot) {
    case EquipSlot::Armor: {
        const double shoulderExtra = (layer.fit - 1) * pose.torso.width() / 2;
        target = pose.torso.adjusted(-shoulderExtra, 0, shoulderExtra, 0);
        break;
    }
    case EquipSlot::Helm: {
        const bool helmet = layer.source.height() > layer.source.width();
        const double width = pose.headWidth + (helmet ? 13 : 3);
        const double height = helmet ? width * 1.18 : width / aspect;
        target = QRectF(pose.forehead.x() - width / 2, pose.forehead.y() - height * layer.fit, width, height);
        break;
    }
    case EquipSlot::Shield: {
        const double width = layer.fit * aspect;
        target = QRectF(pose.shieldHand + QPointF(12 - width * .48, -layer.fit * .55), QSizeF(width, layer.fit));
        break;
    }
    case EquipSlot::Accessory: {
        const QPointF finger = hasShield ? pose.weaponHand + QPointF(2, 11)
                                         : pose.shieldHand + QPointF(-3, 11);
        const QSizeF size(layer.fit, layer.fit / aspect);
        target = QRectF(finger - QPointF(size.width() / 2, size.height() / 2), size);
        break;
    }
    default:
        return;
    }
    p.drawPixmap(target, sheet, layer.source);
}

} // namespace

PaperdollWidget::PaperdollWidget(GameEngine* engine, TileAtlas* atlas, QWidget* parent)
    : QWidget(parent), m_engine(engine), m_atlas(atlas) {
    setObjectName(QStringLiteral("equipmentPortrait"));
    setAccessibleName(QStringLiteral("隊員立繪與已穿戴裝備"));
    setMinimumSize(145, 204);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    initPartyArt();
    m_partyArt.load(QStringLiteral(":/assets/portraits/party.png"));
    m_equipmentArt.load(QStringLiteral(":/assets/portraits/equipment.png"));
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

    const Pose pose = poseFor(member.id);
    const int cellWidth = m_partyArt.width() / 2;
    const int cellHeight = m_partyArt.height() / 2;
    const QRect cell(pose.cell % 2 * cellWidth, pose.cell / 2 * cellHeight, cellWidth, cellHeight);
    const double scale = qMin((width() - 10) / (cellHeight * .70), (height() - 4.0) / cellHeight);
    p.setClipRect(rect().adjusted(3, 3, -3, -3));
    p.translate((width() - cellWidth * scale) / 2, (height() - cellHeight * scale) / 2);
    p.scale(scale, scale);

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(30, 20, 16, 125));
    p.drawEllipse(QPointF(cellWidth / 2.0, 594), 98, 14);

    const auto& layers = equipmentLayers();
    const auto& equipped = member.equipped;
    const auto weapon = layers.constFind(equipped.value(EquipSlot::Weapon));
    if (weapon != layers.cend()) drawWeapon(p, m_equipmentArt, *weapon, pose);
    p.drawPixmap(QRectF(0, 0, cellWidth, cellHeight), m_partyArt, cell);
    for (EquipSlot slot : {EquipSlot::Armor, EquipSlot::Helm, EquipSlot::Shield, EquipSlot::Accessory}) {
        const auto layer = layers.constFind(equipped.value(slot));
        if (layer != layers.cend()) {
            drawWornLayer(p, m_equipmentArt, *layer, pose, equipped.contains(EquipSlot::Shield));
        }
    }
}
