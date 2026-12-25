#include "collider.h"
#include "gamegraphicsitem.h"
#include "mathcustom.h"

#include <QTransform>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <limits>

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
    const bool zeroOr180 = qFuzzyIsNull(t.m12()) && qFuzzyIsNull(t.m21());
    const bool ninetyOr270 = qFuzzyIsNull(t.m11()) && qFuzzyIsNull(t.m22());
    return zeroOr180 || ninetyOr270;
}

QRectF Collider::localBounds() const
{
    switch (m_type) {
    case ShapeType::Circle:
        return QRectF(m_offset.x() - m_radius, m_offset.y() - m_radius, m_radius * 2.0, m_radius * 2.0);
    case ShapeType::Rect:
    case ShapeType::Custom:
        return m_rect;
    case ShapeType::Polygon:
        return m_polygon.boundingRect();
    case ShapeType::None:
        return QRectF();
    }
    return QRectF();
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
        QPolygonF rectPoly;
        rectPoly.reserve(4);
        rectPoly << m_rect.topLeft() << m_rect.topRight() << m_rect.bottomRight() << m_rect.bottomLeft();
        return m_owner ? m_owner->mapToScene(rectPoly) : rectPoly;
    }
    const QRectF b = worldBounds();
    QPolygonF boundsPoly;
    boundsPoly << b.topLeft() << b.topRight() << b.bottomRight() << b.bottomLeft();
    return boundsPoly;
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

bool Collider::aabbIntersectsInclusive(const QRectF &a, const QRectF &b)
{
    if (a.isNull() || b.isNull()) {
        return false;
    }
    return a.left() <= b.right()
        && a.right() >= b.left()
        && a.top() <= b.bottom()
        && a.bottom() >= b.top();
}

bool Collider::isConvexPolygon(const QPolygonF &poly)
{
    const int n = poly.size();
    if (n < 3) {
        return false;
    }
    int sign = 0;
    for (int i = 0; i < n; ++i) {
        const QPointF &p0 = poly.at(i);
        const QPointF &p1 = poly.at((i + 1) % n);
        const QPointF &p2 = poly.at((i + 2) % n);
        const qreal cross = (p1.x() - p0.x()) * (p2.y() - p1.y())
                          - (p1.y() - p0.y()) * (p2.x() - p1.x());
        if (!qFuzzyIsNull(cross)) {
            const int curSign = (cross > 0.0) ? 1 : -1;
            if (sign == 0) {
                sign = curSign;
            } else if (sign != curSign) {
                return false;
            }
        }
    }
    return sign != 0;
}

bool Collider::convexPolygonsIntersectSAT(const QPolygonF &a, const QPolygonF &b)
{
    auto hasSeparatingAxis = [](const QPolygonF &polyA, const QPolygonF &polyB) -> bool {
        const int n = polyA.size();
        for (int i = 0; i < n; ++i) {
            const QPointF &p1 = polyA.at(i);
            const QPointF &p2 = polyA.at((i + 1) % n);
            const qreal axisX = -(p2.y() - p1.y());
            const qreal axisY = p2.x() - p1.x();
            if (qFuzzyIsNull(axisX) && qFuzzyIsNull(axisY)) {
                continue;
            }

            qreal minA = std::numeric_limits<qreal>::max();
            qreal maxA = std::numeric_limits<qreal>::lowest();
            for (const QPointF &pt : polyA) {
                const qreal proj = pt.x() * axisX + pt.y() * axisY;
                minA = std::min(minA, proj);
                maxA = std::max(maxA, proj);
            }

            qreal minB = std::numeric_limits<qreal>::max();
            qreal maxB = std::numeric_limits<qreal>::lowest();
            for (const QPointF &pt : polyB) {
                const qreal proj = pt.x() * axisX + pt.y() * axisY;
                minB = std::min(minB, proj);
                maxB = std::max(maxB, proj);
            }

            if (maxA < minB || maxB < minA) {
                return true; // Found a separating axis
            }
        }
        return false;
    };

    return !hasSeparatingAxis(a, b) && !hasSeparatingAxis(b, a);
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

    // Custom collision hooks take priority; when both define custom hooks, require symmetric agreement.
    if (m_customFn && other.m_customFn) {
        return m_customFn(*this, other) && other.m_customFn(other, *this);
    }
    if (m_customFn) {
        return m_customFn(*this, other);
    }
    if (other.m_customFn) {
        return other.m_customFn(other, *this);
    }

    // Fast path 1: Circle vs Circle (pure squared distance, inclusive boundary <=)
    if (m_type == ShapeType::Circle && other.m_type == ShapeType::Circle) {
        return circleVsCircle(*this, other);
    }

    // Fast path 2: Axis-aligned Rect vs Rect (pure AABB overlap, inclusive boundary <=)
    if (m_type == ShapeType::Rect && other.m_type == ShapeType::Rect
        && isAxisAligned() && other.isAxisAligned()) {
        return aabbIntersectsInclusive(worldBounds(), other.worldBounds());
    }

    // Fast path 3: Circle vs Rect (AABB fast path when axis-aligned, polygon edge dist when rotated)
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

    // Broad-phase AABB guard before rotated Rect / Polygon intersection
    if (!aabbIntersectsInclusive(worldBounds(), other.worldBounds())) {
        return false;
    }

    const QPolygonF polyA = worldPolygon();
    const QPolygonF polyB = other.worldPolygon();
    // Fast path 5: Pure SAT for OBBs (rotated Rects) and convex polygons (zero QPainterPath allocation)
    if ((m_type == ShapeType::Rect || isConvexPolygon(polyA))
        && (other.m_type == ShapeType::Rect || isConvexPolygon(polyB))) {
        return convexPolygonsIntersectSAT(polyA, polyB);
    }

    // Concave polygon fallback
    return polyA.intersects(polyB);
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

CollisionSystem::PairKey CollisionSystem::makePairKey(const GameGraphicsItem *a, const GameGraphicsItem *b)
{
    const uint64_t idA = a->entityId();
    const uint64_t idB = b->entityId();
    return idA < idB ? qMakePair(idA, idB) : qMakePair(idB, idA);
}

void CollisionSystem::update(const QVector<GameGraphicsItem *> &items)
{
    m_activeBuffer.clear();
    m_currentPairsBuffer.clear();
    m_enterQueue.clear();
    m_stayQueue.clear();
    m_exitQueue.clear();

    m_activeBuffer.reserve(items.size());
    for (GameGraphicsItem *item : items) {
        if (!item || !item->isVisible() || !item->isEntityActive()) {
            continue;
        }
        const Collider *col = item->collider();
        if (!col || !col->isEnabled() || col->shapeType() == Collider::ShapeType::None) {
            continue;
        }
        if (col->layer() == 0u || col->mask() == 0u) {
            continue;
        }
        m_activeBuffer.push_back(BroadPhaseEntry{QPointer<GameGraphicsItem>(item), col->worldBounds()});
    }

    // Sweep-and-Prune broad-phase along X axis
    std::sort(m_activeBuffer.begin(), m_activeBuffer.end(),
              [](const BroadPhaseEntry &lhs, const BroadPhaseEntry &rhs) {
                  return lhs.bounds.left() < rhs.bounds.left();
              });

    const int n = m_activeBuffer.size();
    for (int i = 0; i < n; ++i) {
        const BroadPhaseEntry &a = m_activeBuffer.at(i);
        GameGraphicsItem *itemA = a.item.data();
        if (!itemA) {
            continue;
        }
        const Collider *colA = itemA->collider();
        for (int j = i + 1; j < n; ++j) {
            const BroadPhaseEntry &b = m_activeBuffer.at(j);
            if (b.bounds.left() > a.bounds.right()) {
                break; // All subsequent entries have even larger left X
            }
            if (b.bounds.top() > a.bounds.bottom() || b.bounds.bottom() < a.bounds.top()) {
                continue;
            }
            GameGraphicsItem *itemB = b.item.data();
            if (!itemB) {
                continue;
            }
            const Collider *colB = itemB->collider();
            if (!colA->canCollideWith(*colB)) {
                continue;
            }
            if (!colA->intersects(*colB)) {
                continue;
            }

            const PairKey key = makePairKey(itemA, itemB);
            m_currentPairsBuffer.insert(key);
            const auto existing = m_activePairs.constFind(key);
            if (existing == m_activePairs.constEnd()
                || existing->first.isNull()
                || existing->second.isNull()) {
                // Keep ActivePair in the exact same canonical entityId order as PairKey.
                const bool aFirst = itemA->entityId() < itemB->entityId();
                ActivePair pair{QPointer<GameGraphicsItem>(aFirst ? itemA : itemB),
                                QPointer<GameGraphicsItem>(aFirst ? itemB : itemA)};
                m_activePairs.insert(key, pair);
                m_enterQueue.push_back(pair);
            } else {
                m_stayQueue.push_back(existing.value());
            }
        }
    }

    // Collect Exit events and remove separated/stale pairs BEFORE invoking any user callbacks.
    for (auto it = m_activePairs.begin(); it != m_activePairs.end();) {
        if (!m_currentPairsBuffer.contains(it.key())) {
            m_exitQueue.push_back(it.value());
            it = m_activePairs.erase(it);
        } else {
            ++it;
        }
    }

    // Copy queues locally in case a callback clears or re-enters CollisionSystem.
    const QVector<ActivePair> enterDispatch = m_enterQueue;
    const QVector<ActivePair> stayDispatch = m_stayQueue;
    const QVector<ActivePair> exitDispatch = m_exitQueue;

    for (const ActivePair &pair : enterDispatch) {
        if (!pair.first || !pair.second) {
            continue;
        }
        if (!pair.first->isEntityActive() || !pair.second->isEntityActive()) {
            continue;
        }
        pair.first->onCollisionEnter(pair.second.data());
        if (pair.first && pair.second && pair.first->isEntityActive() && pair.second->isEntityActive()) {
            pair.second->onCollisionEnter(pair.first.data());
        }
        if (m_onEnter && pair.first && pair.second) {
            m_onEnter(pair.first.data(), pair.second.data());
        }
    }

    for (const ActivePair &pair : stayDispatch) {
        if (!pair.first || !pair.second) {
            continue;
        }
        if (!pair.first->isEntityActive() || !pair.second->isEntityActive()) {
            continue;
        }
        pair.first->onCollisionStay(pair.second.data());
        if (pair.first && pair.second && pair.first->isEntityActive() && pair.second->isEntityActive()) {
            pair.second->onCollisionStay(pair.first.data());
        }
        if (m_onStay && pair.first && pair.second) {
            m_onStay(pair.first.data(), pair.second.data());
        }
    }

    for (const ActivePair &pair : exitDispatch) {
        GameGraphicsItem *first = pair.first.data();
        GameGraphicsItem *second = pair.second.data();
        if (first) {
            first->onCollisionExit(second);
        }
        if (pair.second) {
            pair.second->onCollisionExit(pair.first.data());
        }
        if (m_onExit && (pair.first || pair.second)) {
            m_onExit(pair.first.data(), pair.second.data());
        }
    }
}

void CollisionSystem::removeItem(GameGraphicsItem *item)
{
    if (!item) {
        return;
    }
    QPointer<GameGraphicsItem> target(item);
    const uint64_t targetId = item->entityId();
    QVector<ActivePair> removed;
    for (auto it = m_activePairs.begin(); it != m_activePairs.end();) {
        if (it.key().first == targetId || it.key().second == targetId) {
            removed.push_back(it.value());
            it = m_activePairs.erase(it);
        } else {
            ++it;
        }
    }

    for (const ActivePair &pair : removed) {
        if (pair.first && pair.first.data() != target.data()) {
            pair.first->onCollisionExit(target.data());
        }
        if (pair.second && pair.second.data() != target.data()) {
            pair.second->onCollisionExit(target.data());
        }
        if (m_onExit && (pair.first || pair.second)) {
            m_onExit(pair.first.data(), pair.second.data());
        }
    }
}

void CollisionSystem::removeItemById(uint64_t entityId)
{
    QVector<QPair<PairKey, ActivePair>> removed;
    for (auto it = m_activePairs.begin(); it != m_activePairs.end();) {
        if (it.key().first == entityId || it.key().second == entityId) {
            removed.push_back(qMakePair(it.key(), it.value()));
            it = m_activePairs.erase(it);
        } else {
            ++it;
        }
    }

    for (const auto &entry : removed) {
        const PairKey &key = entry.first;
        const ActivePair &pair = entry.second;
        // Identify the surviving partner purely by key so we NEVER touch the destroying entity.
        const QPointer<GameGraphicsItem> survivor = (key.first == entityId) ? pair.second : pair.first;
        if (survivor) {
            survivor->onCollisionExit(nullptr);
            if (m_onExit && survivor) {
                m_onExit(survivor.data(), nullptr);
            }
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
        if (probe.shapeType() != Collider::ShapeType::Custom) {
            const QRectF targetBounds = col->worldBounds();
            if (probeBounds.left() > targetBounds.right()
                || probeBounds.right() < targetBounds.left()
                || probeBounds.top() > targetBounds.bottom()
                || probeBounds.bottom() < targetBounds.top()) {
                continue;
            }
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
