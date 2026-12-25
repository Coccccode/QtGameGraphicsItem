#include "collider.h"
#include "gamegraphicsitem.h"
#include "mathcustom.h"

#include <QTransform>
#include <QtMath>

#include <algorithm>
#include <cmath>

Collider::Collider(QGraphicsItem *owner)
    : m_owner(owner)
{
}

Collider Collider::makeCircle(qreal radius, const QPointF &offset, QGraphicsItem *owner)
{
    Collider c(owner);
    c.setCircle(radius, offset);
    return c;
}

Collider Collider::makeRect(const QRectF &rect, QGraphicsItem *owner)
{
    Collider c(owner);
    c.setRect(rect);
    return c;
}

Collider Collider::makePolygon(const QPolygonF &polygon, QGraphicsItem *owner)
{
    Collider c(owner);
    c.setPolygon(polygon);
    return c;
}

Collider Collider::makeCustom(const QRectF &localBounds, CustomCollisionFn hook, QGraphicsItem *owner)
{
    Collider c(owner);
    c.setCustomCollision(localBounds, std::move(hook));
    return c;
}

void Collider::setOwner(QGraphicsItem *owner)
{
    m_owner = owner;
}

QGraphicsItem *Collider::owner() const
{
    return m_owner;
}

Collider::ShapeType Collider::shapeType() const
{
    return m_type;
}

void Collider::setCircle(qreal radius, const QPointF &offset)
{
    m_type = ShapeType::Circle;
    m_radius = radius > 0.0 ? radius : 0.0;
    m_offset = offset;
    m_customFn = nullptr;
}

qreal Collider::radius() const
{
    return m_radius;
}

QPointF Collider::offset() const
{
    return m_offset;
}

void Collider::setRect(const QRectF &rect)
{
    m_type = ShapeType::Rect;
    m_rect = rect.normalized();
    m_customFn = nullptr;
}

QRectF Collider::rect() const
{
    return m_rect;
}

void Collider::setPolygon(const QPolygonF &polygon)
{
    m_type = ShapeType::Polygon;
    m_polygon = polygon;
    m_customFn = nullptr;
}

QPolygonF Collider::polygon() const
{
    return m_polygon;
}

void Collider::setCustomCollision(const QRectF &localBounds, CustomCollisionFn hook)
{
    m_type = ShapeType::Custom;
    m_rect = localBounds.normalized();
    m_customFn = std::move(hook);
}

bool Collider::hasCustomCollision() const
{
    return static_cast<bool>(m_customFn);
}

void Collider::setLayer(uint32_t layerBits)
{
    m_layer = layerBits;
}

uint32_t Collider::layer() const
{
    return m_layer;
}

void Collider::setMask(uint32_t maskBits)
{
    m_mask = maskBits;
}

uint32_t Collider::mask() const
{
    return m_mask;
}

void Collider::setEnabled(bool enabled)
{
    m_enabled = enabled;
}

bool Collider::isEnabled() const
{
    return m_enabled;
}

void Collider::setTrigger(bool trigger)
{
    m_trigger = trigger;
}

bool Collider::isTrigger() const
{
    return m_trigger;
}

bool Collider::canCollideWith(const Collider &other) const
{
    if (!m_enabled || !other.m_enabled) {
        return false;
    }
    if (m_type == ShapeType::None || other.m_type == ShapeType::None) {
        return false;
    }
    return ((m_layer & other.m_mask) != 0u) && ((other.m_layer & m_mask) != 0u);
}

QPointF Collider::worldCenter() const
{
    switch (m_type) {
    case ShapeType::Circle:
        return m_owner ? m_owner->mapToScene(m_offset) : m_offset;
    case ShapeType::Rect:
    case ShapeType::Custom: {
        const QPointF c = m_rect.center();
        return m_owner ? m_owner->mapToScene(c) : c;
    }
    case ShapeType::Polygon: {
        const QPointF c = m_polygon.boundingRect().center();
        return m_owner ? m_owner->mapToScene(c) : c;
    }
    case ShapeType::None:
        return m_owner ? m_owner->scenePos() : QPointF();
    }
    return QPointF();
}

qreal Collider::worldRadius() const
{
    if (!m_owner) {
        return m_radius;
    }
    const QTransform t = m_owner->sceneTransform();
    const qreal sx = std::hypot(t.m11(), t.m12());
    const qreal sy = std::hypot(t.m21(), t.m22());
    return m_radius * std::max(sx, sy);
}

bool Collider::isAxisAligned() const
{
    if (!m_owner) {
        return true;
    }
    const QTransform t = m_owner->sceneTransform();
    return qFuzzyIsNull(t.m12()) && qFuzzyIsNull(t.m21());
}

QRectF Collider::worldBounds() const
{
    switch (m_type) {
    case ShapeType::Circle: {
        const QPointF c = worldCenter();
        const qreal r = worldRadius();
        return QRectF(c.x() - r, c.y() - r, r * 2.0, r * 2.0);
    }
    case ShapeType::Rect:
    case ShapeType::Custom:
        return m_owner ? m_owner->mapRectToScene(m_rect) : m_rect;
    case ShapeType::Polygon:
        return worldPolygon().boundingRect();
    case ShapeType::None:
        return QRectF();
    }
    return QRectF();
}

QPolygonF Collider::worldPolygon() const
{
    if (m_type == ShapeType::Polygon) {
        return m_owner ? m_owner->mapToScene(m_polygon) : m_polygon;
    }
    if (m_type == ShapeType::Rect || m_type == ShapeType::Custom) {
        const QPolygonF rectPoly(m_rect);
        return m_owner ? m_owner->mapToScene(rectPoly) : rectPoly;
    }
    return QPolygonF(worldBounds());
}

QPainterPath Collider::localShape() const
{
    QPainterPath path;
    switch (m_type) {
    case ShapeType::Circle:
        path.addEllipse(m_offset, m_radius, m_radius);
        break;
    case ShapeType::Rect:
    case ShapeType::Custom:
        path.addRect(m_rect);
        break;
    case ShapeType::Polygon:
        path.addPolygon(m_polygon);
        path.closeSubpath();
        break;
    case ShapeType::None:
        break;
    }
    return path;
}

bool Collider::circleVsCircle(const Collider &a, const Collider &b)
{
    const QPointF ca = a.worldCenter();
    const QPointF cb = b.worldCenter();
    const qreal dx = cb.x() - ca.x();
    const qreal dy = cb.y() - ca.y();
    const qreal rSum = a.worldRadius() + b.worldRadius();
    return (dx * dx + dy * dy) <= (rSum * rSum);
}

bool Collider::circleVsAabb(const Collider &circle, const QRectF &box)
{
    const QPointF c = circle.worldCenter();
    const qreal closestX = MathCustom::clamp(c.x(), box.left(), box.right());
    const qreal closestY = MathCustom::clamp(c.y(), box.top(), box.bottom());
    const qreal dx = c.x() - closestX;
    const qreal dy = c.y() - closestY;
    const qreal r = circle.worldRadius();
    return (dx * dx + dy * dy) <= (r * r);
}

qreal Collider::pointToSegmentSquaredDist(const QPointF &p, const QPointF &a, const QPointF &b)
{
    const qreal vx = b.x() - a.x();
    const qreal vy = b.y() - a.y();
    const qreal lenSq = vx * vx + vy * vy;
    if (qFuzzyIsNull(lenSq)) {
        const qreal dx = p.x() - a.x();
        const qreal dy = p.y() - a.y();
        return dx * dx + dy * dy;
    }
    const qreal t = MathCustom::clamp(((p.x() - a.x()) * vx + (p.y() - a.y()) * vy) / lenSq, 0.0, 1.0);
    const qreal projX = a.x() + t * vx;
    const qreal projY = a.y() + t * vy;
    const qreal dx = p.x() - projX;
    const qreal dy = p.y() - projY;
    return dx * dx + dy * dy;
}

bool Collider::circleVsPolygon(const Collider &circle, const QPolygonF &poly)
{
    if (poly.isEmpty()) {
        return false;
    }
    const QPointF center = circle.worldCenter();
    if (poly.containsPoint(center, Qt::OddEvenFill)) {
        return true;
    }

    const qreal rSq = circle.worldRadius() * circle.worldRadius();
    const int n = poly.size();
    for (int i = 0; i < n; ++i) {
        const QPointF &p1 = poly.at(i);
        const QPointF &p2 = poly.at((i + 1) % n);
        if (pointToSegmentSquaredDist(center, p1, p2) <= rSq) {
            return true;
        }
    }
    return false;
}

bool Collider::intersects(const Collider &other) const
{
    if (!canCollideWith(other)) {
        return false;
    }

    // Custom collision hooks take priority over generic geometry checks.
    if (m_customFn) {
        return m_customFn(*this, other);
    }
    if (other.m_customFn) {
        return other.m_customFn(other, *this);
    }

    // Fast path 1: Circle vs Circle (pure squared distance, zero QPainterPath overhead)
    if (m_type == ShapeType::Circle && other.m_type == ShapeType::Circle) {
        return circleVsCircle(*this, other);
    }

    // Fast path 2: Axis-aligned Rect vs Rect (pure AABB overlap)
    if (m_type == ShapeType::Rect && other.m_type == ShapeType::Rect
        && isAxisAligned() && other.isAxisAligned()) {
        return worldBounds().intersects(other.worldBounds());
    }

    // Fast path 3: Circle vs Rect (AABB fast path when unrotated, polygon edge dist when rotated)
    if (m_type == ShapeType::Circle && other.m_type == ShapeType::Rect) {
        if (other.isAxisAligned()) {
            return circleVsAabb(*this, other.worldBounds());
        }
        return circleVsPolygon(*this, other.worldPolygon());
    }
    if (m_type == ShapeType::Rect && other.m_type == ShapeType::Circle) {
        if (isAxisAligned()) {
            return circleVsAabb(other, worldBounds());
        }
        return circleVsPolygon(other, worldPolygon());
    }

    // Fast path 4: Circle vs Polygon
    if (m_type == ShapeType::Circle && other.m_type == ShapeType::Polygon) {
        return circleVsPolygon(*this, other.worldPolygon());
    }
    if (m_type == ShapeType::Polygon && other.m_type == ShapeType::Circle) {
        return circleVsPolygon(other, worldPolygon());
    }

    // Broad-phase AABB guard before polygon intersection (rotated Rect or Polygon)
    if (!worldBounds().intersects(other.worldBounds())) {
        return false;
    }
    return worldPolygon().intersects(other.worldPolygon());
}

// ============================================================================
// CollisionSystem
// ============================================================================

void CollisionSystem::setOnCollisionEnter(PairCallback cb)
{
    m_onEnter = std::move(cb);
}

void CollisionSystem::setOnCollisionStay(PairCallback cb)
{
    m_onStay = std::move(cb);
}

void CollisionSystem::setOnCollisionExit(PairCallback cb)
{
    m_onExit = std::move(cb);
}

QPair<quintptr, quintptr> CollisionSystem::makePairKey(GameGraphicsItem *a, GameGraphicsItem *b)
{
    const auto pa = reinterpret_cast<quintptr>(a);
    const auto pb = reinterpret_cast<quintptr>(b);
    return pa < pb ? qMakePair(pa, pb) : qMakePair(pb, pa);
}

void CollisionSystem::update(const QVector<GameGraphicsItem *> &items)
{
    struct Entry
    {
        GameGraphicsItem *item;
        const Collider *collider;
        QRectF bounds;
    };

    QVector<Entry> active;
    active.reserve(items.size());
    for (GameGraphicsItem *item : items) {
        if (!item || !item->isVisible() || !item->isEntityActive()) {
            continue;
        }
        const Collider *col = item->collider();
        if (!col || !col->isEnabled() || col->shapeType() == Collider::ShapeType::None) {
            continue;
        }
        active.push_back(Entry{item, col, col->worldBounds()});
    }

    // Sweep-and-Prune broad-phase along X axis
    std::sort(active.begin(), active.end(), [](const Entry &lhs, const Entry &rhs) {
        return lhs.bounds.left() < rhs.bounds.left();
    });

    QSet<QPair<quintptr, quintptr>> currentPairs;
    const int n = active.size();
    for (int i = 0; i < n; ++i) {
        const Entry &a = active.at(i);
        for (int j = i + 1; j < n; ++j) {
            const Entry &b = active.at(j);
            if (b.bounds.left() > a.bounds.right()) {
                break; // All subsequent entries have even larger left X
            }
            if (b.bounds.top() > a.bounds.bottom() || b.bounds.bottom() < a.bounds.top()) {
                continue;
            }
            if (!a.collider->canCollideWith(*b.collider)) {
                continue;
            }
            if (!a.collider->intersects(*b.collider)) {
                continue;
            }

            const auto key = makePairKey(a.item, b.item);
            currentPairs.insert(key);
            if (!m_activePairs.contains(key)) {
                m_activePairs.insert(key, ActivePair{QPointer<GameGraphicsItem>(a.item),
                                                     QPointer<GameGraphicsItem>(b.item)});
                a.item->onCollisionEnter(b.item);
                b.item->onCollisionEnter(a.item);
                if (m_onEnter) {
                    m_onEnter(a.item, b.item);
                }
            } else {
                a.item->onCollisionStay(b.item);
                b.item->onCollisionStay(a.item);
                if (m_onStay) {
                    m_onStay(a.item, b.item);
                }
            }
        }
    }

    // Emit exit notifications for pairs that separated or were deactivated
    for (auto it = m_activePairs.begin(); it != m_activePairs.end();) {
        if (!currentPairs.contains(it.key())) {
            GameGraphicsItem *first = it.value().first.data();
            GameGraphicsItem *second = it.value().second.data();
            it = m_activePairs.erase(it);
            if (first && second) {
                first->onCollisionExit(second);
                second->onCollisionExit(first);
                if (m_onExit) {
                    m_onExit(first, second);
                }
            }
        } else {
            ++it;
        }
    }
}

QVector<GameGraphicsItem *> CollisionSystem::queryCollisions(const Collider &probe,
                                                             const QVector<GameGraphicsItem *> &items)
{
    QVector<GameGraphicsItem *> hits;
    if (!probe.isEnabled() || probe.shapeType() == Collider::ShapeType::None) {
        return hits;
    }

    const QRectF probeBounds = probe.worldBounds();
    for (GameGraphicsItem *item : items) {
        if (!item || !item->isVisible() || !item->isEntityActive()) {
            continue;
        }
        const Collider *col = item->collider();
        if (!col || !probe.canCollideWith(*col)) {
            continue;
        }
        if (probe.shapeType() != Collider::ShapeType::Custom && !probeBounds.intersects(col->worldBounds())) {
            continue;
        }
        if (probe.intersects(*col)) {
            hits.append(item);
        }
    }
    return hits;
}

int CollisionSystem::activeCollisionCount() const
{
    return m_activePairs.size();
}

void CollisionSystem::clear()
{
    m_activePairs.clear();
}
