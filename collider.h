#ifndef COLLIDER_H
#define COLLIDER_H

#include "gamegraphicsitem_global.h"

#include <QGraphicsItem>
#include <QHash>
#include <QPair>
#include <QPainterPath>
#include <QPointF>
#include <QPointer>
#include <QPolygonF>
#include <QRectF>
#include <QSet>
#include <QVector>

#include <array>
#include <cstdint>
#include <functional>

class GameGraphicsItem;

class GAMEGRAPHICSITEMSHARED_EXPORT Collider
{
public:
    enum class ShapeType
    {
        None,
        Circle,
        Rect,
        Polygon,
        Custom
    };

    using CustomCollisionFn = std::function<bool(const Collider &, const Collider &)>;

    Collider() = default;
    explicit Collider(QGraphicsItem *owner);

    static Collider makeCircle(qreal radius, const QPointF &offset = QPointF(0.0, 0.0), QGraphicsItem *owner = nullptr);
    static Collider makeRect(const QRectF &rect, QGraphicsItem *owner = nullptr);
    static Collider makePolygon(const QPolygonF &polygon, QGraphicsItem *owner = nullptr);
    static Collider makeCustom(const QRectF &localBounds, CustomCollisionFn hook, QGraphicsItem *owner = nullptr);

    void setOwner(QGraphicsItem *owner);
    QGraphicsItem *owner() const;

    ShapeType shapeType() const;

    void setCircle(qreal radius, const QPointF &offset = QPointF(0.0, 0.0));
    qreal radius() const;
    QPointF offset() const;

    void setRect(const QRectF &rect);
    QRectF rect() const;

    void setPolygon(const QPolygonF &polygon);
    QPolygonF polygon() const;

    void setCustomCollision(const QRectF &localBounds, CustomCollisionFn hook);
    bool hasCustomCollision() const;

    void setLayer(uint32_t layerBits);
    uint32_t layer() const;

    void setMask(uint32_t maskBits);
    uint32_t mask() const;

    void setEnabled(bool enabled);
    bool isEnabled() const;

    void setTrigger(bool trigger);
    bool isTrigger() const;

    bool canCollideWith(const Collider &other) const;
    bool intersects(const Collider &other) const;

    QPointF worldCenter() const;
    qreal worldRadius() const;
    bool isAxisAligned() const;
    QRectF localBounds() const;
    QRectF worldBounds() const;
    QPolygonF worldPolygon() const;
    QPainterPath localShape() const;

private:
    static bool circleVsCircle(const Collider &a, const Collider &b);
    static bool circleVsAabb(const Collider &circle, const QRectF &box);
    static bool circleVsObb(const Collider &circle, const Collider &rect);
    static bool circleVsPolygon(const Collider &circle, const QPolygonF &poly);
    static bool obbVsObb(const Collider &a, const Collider &b);
    static void extractWorldRectCorners(const Collider &rectCollider, std::array<QPointF, 4> &corners);
    static bool aabbIntersectsInclusive(const QRectF &a, const QRectF &b);
    static bool isConvexPolygon(const QPolygonF &poly);
    static bool convexPolygonsIntersectSAT(const QPolygonF &a, const QPolygonF &b);
    static qreal pointToSegmentSquaredDist(const QPointF &p, const QPointF &a, const QPointF &b);

    QGraphicsItem *m_owner = nullptr;
    ShapeType m_type = ShapeType::None;
    qreal m_radius = 0.0;
    QPointF m_offset;
    QRectF m_rect;
    QPolygonF m_polygon;
    CustomCollisionFn m_customFn;

    uint32_t m_layer = 0x1u;
    uint32_t m_mask = 0xFFFFFFFFu;
    bool m_enabled = true;
    bool m_trigger = false;
};

class GAMEGRAPHICSITEMSHARED_EXPORT CollisionSystem
{
public:
    using PairCallback = std::function<void(GameGraphicsItem *, GameGraphicsItem *)>;

    CollisionSystem() = default;

    void setOnCollisionEnter(PairCallback cb);
    void setOnCollisionStay(PairCallback cb);
    void setOnCollisionExit(PairCallback cb);

    // Evaluates all colliding pairs among items using Sweep-and-Prune broad-phase
    // followed by fast shape-specialized narrow-phase intersection.
    // All Enter/Stay/Exit callbacks are dispatched safely AFTER state tables are updated.
    void update(const QVector<GameGraphicsItem *> &items);

    // Notifies the collision system that an entity is being removed/destroyed,
    // immediately clearing active pairs involving it and firing Exit on surviving partners.
    void removeItem(GameGraphicsItem *item);

    // Safe removal path for QObject::destroyed when the entity object is already partially destroyed:
    // removes pairs by entityId and notifies surviving partners with nullptr (never dereferences item).
    void removeItemById(uint64_t entityId);

    // One-off spatial query against a list of items using an arbitrary probe collider.
    static QVector<GameGraphicsItem *> queryCollisions(const Collider &probe,
                                                       const QVector<GameGraphicsItem *> &items);

    int activeCollisionCount() const;
    void clear();

private:
    struct ActivePair
    {
        QPointer<GameGraphicsItem> first;
        QPointer<GameGraphicsItem> second;
    };

    struct BroadPhaseEntry
    {
        QPointer<GameGraphicsItem> item;
        QRectF bounds;
    };

    using PairKey = QPair<uint64_t, uint64_t>;
    static PairKey makePairKey(const GameGraphicsItem *a, const GameGraphicsItem *b);

    QHash<PairKey, ActivePair> m_activePairs;
    QVector<BroadPhaseEntry> m_activeBuffer;
    QSet<PairKey> m_currentPairsBuffer;
    QVector<ActivePair> m_enterQueue;
    QVector<ActivePair> m_stayQueue;
    QVector<ActivePair> m_exitQueue;

    PairCallback m_onEnter;
    PairCallback m_onStay;
    PairCallback m_onExit;
};

#endif // COLLIDER_H
