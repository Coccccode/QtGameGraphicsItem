#ifndef COLLIDER_H
#define COLLIDER_H

#include "gamegraphicsitem_global.h"

#include <QGraphicsItem>
#include <QPainterPath>
#include <QPointF>
#include <QPointer>
#include <QPolygonF>
#include <QRectF>
#include <QSet>
#include <QVector>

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
    QRectF worldBounds() const;
    QPolygonF worldPolygon() const;
    QPainterPath localShape() const;

private:
    static bool circleVsCircle(const Collider &a, const Collider &b);
    static bool circleVsAabb(const Collider &circle, const QRectF &box);
    static bool circleVsPolygon(const Collider &circle, const QPolygonF &poly);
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
    void update(const QVector<GameGraphicsItem *> &items);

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

    static QPair<quintptr, quintptr> makePairKey(GameGraphicsItem *a, GameGraphicsItem *b);

    QHash<QPair<quintptr, quintptr>, ActivePair> m_activePairs;
    PairCallback m_onEnter;
    PairCallback m_onStay;
    PairCallback m_onExit;
};

#endif // COLLIDER_H
