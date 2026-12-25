#include "gamegraphicsitem.h"
#include "gamescene.h"
#include "mathcustom.h"

#include <QDebug>
#include <QtMath>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <utility>

namespace {
std::atomic<uint64_t> g_nextEntityId{1};
} // namespace

int GameGraphicsItem::startIndex = 1;

GameGraphicsItem::GameGraphicsItem(QObject *parent,
                                   const QString &imgSrc,
                                   bool isStatic,
                                   int time,
                                   int imgCount,
                                   const QPointF &pos,
                                   const QList<int> &list,
                                   bool isStringNum)
    : QObject(parent)
    , isStatic(isStatic)
    , animTime(time > 0 ? time : 50)
    , imgCount(imgCount > 0 ? imgCount : 0)
    , imgSrc(imgSrc)
    , isStringNum(isStringNum)
    , phase(list)
    , m_entityId(g_nextEntityId.fetch_add(1, std::memory_order_relaxed))
    , m_collider(this)
{
    this->setPos(pos);
    this->setFlag(QGraphicsItem::ItemUsesExtendedStyleOption, true);
    animation.setTargetObject(this);

    if (!this->isStatic) {
        if (this->imgCount > 0) {
            ensureAnimTimer()->start(this->animTime);
        }
    } else if (!this->imgSrc.isEmpty()) {
        setSharedPixmap(loadCachedPixmap(this->imgSrc), this->imgSrc);
    }
}

GameGraphicsItem::GameGraphicsItem(QObject *parent, const QString &imgSrc, const QPointF &pos)
    : GameGraphicsItem(parent, imgSrc, true, 50, 0, pos, {}, false)
{
}

GameGraphicsItem::~GameGraphicsItem()
{
    clearComponents();
}

uint64_t GameGraphicsItem::entityId() const
{
    return m_entityId;
}

void GameGraphicsItem::onCreate()
{
}

void GameGraphicsItem::onUpdate(double dt)
{
    if (m_components.empty()) {
        return;
    }

    m_updatingComponents = true;
    for (std::size_t i = 0; i < m_components.size(); ++i) {
        GameComponent *comp = m_components[i].get();
        if (comp && comp->isEnabled()) {
            comp->onUpdate(dt);
        }
    }
    m_updatingComponents = false;

    if (m_needsComponentCompact) {
        m_components.erase(
            std::remove_if(m_components.begin(), m_components.end(),
                           [](const std::unique_ptr<GameComponent> &ptr) { return !ptr; }),
            m_components.end());
        m_needsComponentCompact = false;
    }
}

void GameGraphicsItem::onDestroy()
{
}

void GameGraphicsItem::onCollisionEnter(GameGraphicsItem *other)
{
    emit SignalCollide();
    emit collidedWith(other);
    afterCollide();
}

void GameGraphicsItem::onCollisionStay(GameGraphicsItem *other)
{
    Q_UNUSED(other);
}

void GameGraphicsItem::onCollisionExit(GameGraphicsItem *other)
{
    Q_UNUSED(other);
}

void GameGraphicsItem::setEntityActive(bool active)
{
    m_entityActive = active;
}

bool GameGraphicsItem::isEntityActive() const
{
    return m_entityActive;
}

void GameGraphicsItem::setTag(const QString &tag)
{
    m_tag = tag;
}

QString GameGraphicsItem::tag() const
{
    return m_tag;
}

GameScene *GameGraphicsItem::gameScene() const
{
    return m_gameScene.data();
}

void GameGraphicsItem::setGameScene(GameScene *scene)
{
    m_gameScene = scene;
}

int GameGraphicsItem::componentCount() const
{
    int count = 0;
    for (const auto &comp : m_components) {
        if (comp) {
            ++count;
        }
    }
    return count;
}

void GameGraphicsItem::clearComponents()
{
    for (auto &comp : m_components) {
        if (comp) {
            comp->onDetach();
        }
    }
    if (m_updatingComponents) {
        for (auto &comp : m_components) {
            comp.reset();
        }
        m_needsComponentCompact = true;
    } else {
        m_components.clear();
    }
}

void GameGraphicsItem::setCollider(const Collider &collider)
{
    prepareGeometryChange();
    m_collider = collider;
    m_collider.setOwner(this);
}

void GameGraphicsItem::setCircleCollider(qreal radius, const QPointF &offset)
{
    prepareGeometryChange();
    m_collider.setOwner(this);
    m_collider.setCircle(radius, offset);
}

void GameGraphicsItem::setRectCollider(const QRectF &rect)
{
    prepareGeometryChange();
    m_collider.setOwner(this);
    m_collider.setRect(rect);
}

void GameGraphicsItem::setPolygonCollider(const QPolygonF &polygon)
{
    prepareGeometryChange();
    m_collider.setOwner(this);
    m_collider.setPolygon(polygon);
}

void GameGraphicsItem::clearCollider()
{
    prepareGeometryChange();
    m_collider = Collider(this);
}

Collider *GameGraphicsItem::collider()
{
    return &m_collider;
}

const Collider *GameGraphicsItem::collider() const
{
    return &m_collider;
}

bool GameGraphicsItem::hasCollider() const
{
    return m_collider.shapeType() != Collider::ShapeType::None;
}

void GameGraphicsItem::setSharedPixmap(const SharedPixmap &pixmap, const QString &shapeKey)
{
    m_currentSharedPixmap = pixmap;
    m_currentShapeKey = shapeKey;
    if (pixmap && !pixmap->isNull()) {
        this->setPixmap(*pixmap);
        if (m_opaqueHitTesting) {
            refreshOpaqueShape(shapeKey);
        }
    } else {
        this->setPixmap(QPixmap());
        m_cachedOpaqueShape.reset();
    }
}

SharedPixmap GameGraphicsItem::sharedPixmap() const
{
    return m_currentSharedPixmap;
}

void GameGraphicsItem::setSharedFrames(const QVector<SharedPixmap> &frames)
{
    m_frames.clear();
    m_frameOpaqueShapes.clear();
    m_sharedFrames = frames;
    imgCount = frames.size();
    isStatic = frames.size() <= 1;
    index = 0;
    if (isStatic && animTimer && animTimer->isActive()) {
        animTimer->stop();
    }
    if (!frames.isEmpty() && frames.first()) {
        m_currentSharedPixmap = frames.first();
        m_currentShapeKey.clear();
        this->setPixmap(*m_currentSharedPixmap);
        if (m_opaqueHitTesting) {
            refreshOpaqueShape(QString(), 0);
        }
    } else {
        setSharedPixmap(nullptr);
    }
}

void GameGraphicsItem::setOpaqueHitTesting(bool enabled, int alphaThreshold)
{
    m_opaqueHitTesting = enabled;
    m_alphaThreshold = alphaThreshold;
    m_frameOpaqueShapes.clear();
    if (enabled) {
        const QString effectiveKey = !m_currentShapeKey.isEmpty() ? m_currentShapeKey : imgSrc;
        refreshOpaqueShape(effectiveKey);
    } else {
        m_cachedOpaqueShape.reset();
    }
}

bool GameGraphicsItem::isOpaqueHitTestingEnabled() const
{
    return m_opaqueHitTesting;
}

void GameGraphicsItem::refreshOpaqueShape(const QString &key, int frameIdx)
{
    if (frameIdx >= 0 && frameIdx < m_frameOpaqueShapes.size() && m_frameOpaqueShapes.at(frameIdx)) {
        m_cachedOpaqueShape = m_frameOpaqueShapes.at(frameIdx);
        return;
    }

    const QPixmap current = this->pixmap();
    if (current.isNull()) {
        m_cachedOpaqueShape.reset();
        return;
    }

    const QString cacheKey = key.isEmpty()
        ? QString()
        : key + QStringLiteral("#alpha_") + QString::number(m_alphaThreshold);
    m_cachedOpaqueShape = ResourceManager::instance().opaqueShapeForPixmap(cacheKey, current, m_alphaThreshold);

    if (frameIdx >= 0) {
        if (m_frameOpaqueShapes.size() <= frameIdx) {
            m_frameOpaqueShapes.resize(frameIdx + 1);
        }
        m_frameOpaqueShapes[frameIdx] = m_cachedOpaqueShape;
    }
}

void GameGraphicsItem::setCustomShape(const QPainterPath &path)
{
    prepareGeometryChange();
    m_customShape = path;
    m_hasCustomShape = true;
}

void GameGraphicsItem::clearCustomShape()
{
    prepareGeometryChange();
    m_customShape = QPainterPath();
    m_hasCustomShape = false;
}

void GameGraphicsItem::enableSpriteCache(bool enabled)
{
    setCacheMode(enabled ? QGraphicsItem::DeviceCoordinateCache : QGraphicsItem::NoCache);
}

QRectF GameGraphicsItem::boundingRect() const
{
    QRectF rect = QGraphicsPixmapItem::boundingRect();
    if (m_hasCustomShape) {
        rect = rect.isNull() ? m_customShape.boundingRect() : rect.united(m_customShape.boundingRect());
    } else if (m_collider.shapeType() != Collider::ShapeType::None) {
        const QRectF colRect = m_collider.localBounds();
        rect = rect.isNull() ? colRect : rect.united(colRect);
    }
    return rect;
}

QPainterPath GameGraphicsItem::shape() const
{
    if (m_hasCustomShape) {
        return m_customShape;
    }
    if (m_opaqueHitTesting && m_cachedOpaqueShape && !m_cachedOpaqueShape->isEmpty()) {
        return *m_cachedOpaqueShape;
    }
    if (m_collider.isEnabled() && m_collider.shapeType() != Collider::ShapeType::None) {
        return m_collider.localShape();
    }
    return QGraphicsPixmapItem::shape();
}

QTimer *GameGraphicsItem::ensureAnimTimer()
{
    if (!animTimer) {
        animTimer = new QTimer(this);
        animTimer->setInterval(animTime);
        connect(animTimer, &QTimer::timeout, this, &GameGraphicsItem::playAnimation);
    }
    return animTimer;
}

QTimer *GameGraphicsItem::ensureCollideTimer()
{
    if (!collideTimer) {
        collideTimer = new QTimer(this);
        collideTimer->setInterval(m_collideInterval);
        connect(collideTimer, &QTimer::timeout, this, &GameGraphicsItem::checkCollisions);
    }
    return collideTimer;
}

QString GameGraphicsItem::buildFramePath(int frameIndex) const
{
    const int frameNumber = frameIndex + startIndex;
    const QString num = isStringNum ? MathCustom::number(frameNumber)
                                    : QString::number(frameNumber);
    return imgSrc + num + suffix;
}

SharedPixmap GameGraphicsItem::loadCachedPixmap(const QString &path)
{
    return ResourceManager::instance().loadPixmap(path);
}

void GameGraphicsItem::moveTo(double x, double y, double startAngle)
{
    const double dx = x - this->pos().x();
    const double dy = y - this->pos().y();
    if (qFuzzyIsNull(dx) && qFuzzyIsNull(dy)) {
        return;
    }

    // Angle relative to the negative Y axis (screen upward): left is negative, right is positive.
    const double angle = qRadiansToDegrees(std::atan2(dx, -dy));
    this->setRotation(startAngle + angle);
    this->moveBy(dx, dy);
}

void GameGraphicsItem::playAnime(int x, int y, int durationMs)
{
    animation.stop();
    animation.setTargetObject(this);
    animation.setPropertyName("pos");
    animation.setDuration(durationMs > 0 ? durationMs : 300);
    animation.setStartValue(this->pos());
    animation.setEndValue(QPointF(x, y));
    animation.start();
}

void GameGraphicsItem::log(const QString &message)
{
    qDebug() << message;
}

void GameGraphicsItem::log(int index)
{
    qDebug() << index;
}

bool GameGraphicsItem::nextPhase()
{
    if (isStatic || imgCount <= 0) {
        return false;
    }

    incremental = 1;
    if (index + startIndex < imgCount) {
        isStart = true;
        ensureAnimTimer()->start(animTime);
        if (phase.length() >= 2 && index + startIndex == phase[phase.length() - 2]) {
            return false;
        }
        return true;
    }
    return false;
}

bool GameGraphicsItem::backPhase()
{
    if (isStatic || imgCount <= 0) {
        return false;
    }
    if ((!animTimer || !animTimer->isActive()) && index <= 0) {
        return false;
    }

    if (isLog) {
        qDebug() << "phaseIndex:" << phaseIndex;
    }
    incremental = -1;
    isStart = true;
    QTimer *timer = ensureAnimTimer();
    timer->stop();
    timer->start(animTime);
    return true;
}

void GameGraphicsItem::playAnimation()
{
    if (!isStart || imgCount <= 0) {
        return;
    }

    if (!phase.isEmpty() && phaseIndex == 0) {
        phaseIndex += 1;
        if (animTimer) {
            animTimer->stop();
        }
    }

    if (isLog) {
        qDebug() << "phaseIndex:" << phaseIndex;
        qDebug() << "index:" << index;
    }

    if (!phase.isEmpty()
        && phaseIndex >= 1
        && phaseIndex - 1 < phase.length()
        && index + 1 == phase[phaseIndex - 1]) {
        if (isLog) {
            qDebug() << "phaseIndex:" << phaseIndex;
        }
        if (phaseIndex + incremental >= 1) {
            phaseIndex += incremental;
        }
        if (animTimer) {
            animTimer->stop();
        }
        emit phaseEnd(phaseIndex - 1);
    }

    SetPixmap();

    if (index + incremental >= 0 && index + incremental < imgCount) {
        index += incremental;
    } else {
        if (phase.isEmpty()) {
            index = 0;
            incremental = 1;
            phaseIndex = 1;
        } else if (animTimer) {
            animTimer->stop();
        }
    }

    if (isLog) {
        log(buildFramePath(index));
        log(index);
    }
}

void GameGraphicsItem::afterCollide()
{
}

bool GameGraphicsItem::intersectsTarget(const GameGraphicsItem *other) const
{
    if (!other || other == this) {
        return false;
    }
    if (hasCollider() && other->hasCollider()) {
        return m_collider.intersects(*other->collider());
    }
    return this->collidesWithItem(other);
}

void GameGraphicsItem::checkCollisions()
{
    QPointer<GameGraphicsItem> self(this);
    bool hasTargets = false;

    if (collideItem) {
        hasTargets = true;
        GameGraphicsItem *target = collideItem.data();
        if (intersectsTarget(target)) {
            onCollisionEnter(target);
            if (!self) {
                return;
            }
        }
    }

    // Snapshot before invoking callbacks so slots mutating m_collideItems cannot invalidate iterators.
    const QList<QPointer<GameGraphicsItem>> snapshot = m_collideItems;
    for (const QPointer<GameGraphicsItem> &entry : snapshot) {
        if (!self) {
            return;
        }
        if (entry.isNull()) {
            continue;
        }
        hasTargets = true;
        GameGraphicsItem *target = entry.data();
        if (target != collideItem.data() && intersectsTarget(target)) {
            onCollisionEnter(target);
            if (!self) {
                return;
            }
        }
    }

    // Prune dead QPointer entries safely after callback dispatch.
    for (auto it = m_collideItems.begin(); it != m_collideItems.end();) {
        if (it->isNull()) {
            it = m_collideItems.erase(it);
        } else {
            ++it;
        }
    }

    if (!hasTargets && !collideItem && m_collideItems.isEmpty() && collideTimer) {
        collideTimer->stop();
    }
}

void GameGraphicsItem::move()
{
    this->moveBy(0, 0.01 * m_moveTick);
    if (m_moveForward) {
        ++m_moveTick;
    } else {
        --m_moveTick;
    }

    if (m_moveTick >= 100) {
        m_moveForward = false;
    } else if (m_moveTick <= -100) {
        m_moveForward = true;
    }
}

void GameGraphicsItem::setIsLog(bool value)
{
    isLog = value;
}

bool GameGraphicsItem::getIsLog() const
{
    return isLog;
}

void GameGraphicsItem::movey(int intervalMs)
{
    if (!moveTimer) {
        moveTimer = new QTimer(this);
        connect(moveTimer, &QTimer::timeout, this, &GameGraphicsItem::move);
    }
    moveTimer->start(intervalMs > 0 ? intervalMs : 10);
}

void GameGraphicsItem::mousePressEvent(QGraphicsSceneMouseEvent *ev)
{
    emit Clicked();
    QGraphicsPixmapItem::mousePressEvent(ev);
}

void GameGraphicsItem::setCollideItem(GameGraphicsItem *value)
{
    collideItem = value;
    if (collideItem) {
        QTimer *timer = ensureCollideTimer();
        if (!timer->isActive()) {
            timer->start(m_collideInterval);
        }
    } else if (m_collideItems.isEmpty() && collideTimer) {
        collideTimer->stop();
    }
}

void GameGraphicsItem::addCollideItem(GameGraphicsItem *value)
{
    if (!value || value == this) {
        return;
    }
    for (const auto &existing : std::as_const(m_collideItems)) {
        if (existing.data() == value) {
            return;
        }
    }
    m_collideItems.append(QPointer<GameGraphicsItem>(value));
    QTimer *timer = ensureCollideTimer();
    if (!timer->isActive()) {
        timer->start(m_collideInterval);
    }
}

void GameGraphicsItem::removeCollideItem(GameGraphicsItem *value)
{
    if (collideItem.data() == value) {
        collideItem.clear();
    }
    for (auto it = m_collideItems.begin(); it != m_collideItems.end();) {
        if (it->isNull() || it->data() == value) {
            it = m_collideItems.erase(it);
        } else {
            ++it;
        }
    }
    if (!collideItem && m_collideItems.isEmpty() && collideTimer) {
        collideTimer->stop();
    }
}

void GameGraphicsItem::clearCollideItems()
{
    collideItem.clear();
    m_collideItems.clear();
    if (collideTimer) {
        collideTimer->stop();
    }
}

void GameGraphicsItem::setCollideInterval(int msec)
{
    if (msec <= 0) {
        return;
    }
    m_collideInterval = msec;
    if (collideTimer) {
        collideTimer->setInterval(m_collideInterval);
    }
}

int GameGraphicsItem::getCollideInterval() const
{
    return m_collideInterval;
}

int GameGraphicsItem::getPhaseIndex() const
{
    return phaseIndex;
}

void GameGraphicsItem::setPhaseIndex(int value)
{
    phaseIndex = value;
}

void GameGraphicsItem::SetPixmap()
{
    if (!m_sharedFrames.isEmpty()) {
        if (index >= 0 && index < m_sharedFrames.size() && m_sharedFrames.at(index)) {
            m_currentSharedPixmap = m_sharedFrames.at(index);
            this->setPixmap(*m_currentSharedPixmap);
            if (m_opaqueHitTesting) {
                refreshOpaqueShape(QString(), index);
            }
        }
        return;
    }

    if (!m_frames.isEmpty()) {
        if (index >= 0 && index < m_frames.size()) {
            this->setPixmap(m_frames.at(index));
            if (m_opaqueHitTesting) {
                refreshOpaqueShape(QString(), index);
            }
        }
        return;
    }

    const QString src = buildFramePath(index);
    const SharedPixmap pixmap = loadCachedPixmap(src);
    if (pixmap && !pixmap->isNull()) {
        setSharedPixmap(pixmap, src);
    }
}

int GameGraphicsItem::getIndex() const
{
    return index;
}

int GameGraphicsItem::getImgCount() const
{
    return imgCount;
}

void GameGraphicsItem::setImgCount(int value)
{
    imgCount = value > 0 ? value : 0;
}

void GameGraphicsItem::setIndex(int value)
{
    index = value;
}

void GameGraphicsItem::setPhase(const QList<int> &value)
{
    phase = value;
}

QList<int> GameGraphicsItem::getPhase() const
{
    return phase;
}

void GameGraphicsItem::start()
{
    isStart = true;
    if (!isStatic && imgCount > 0) {
        QTimer *timer = ensureAnimTimer();
        if (!timer->isActive()) {
            timer->start(animTime);
        }
    }
}

void GameGraphicsItem::stop()
{
    isStart = false;
    if (animTimer && animTimer->isActive()) {
        animTimer->stop();
    }
}

void GameGraphicsItem::resetAnimation()
{
    index = 0;
    incremental = 1;
    phaseIndex = 0;
    if (!isStatic && imgCount > 0) {
        SetPixmap();
    }
}

QString GameGraphicsItem::getImgSrc() const
{
    return imgSrc;
}

void GameGraphicsItem::setImgSrc(const QString &value)
{
    imgSrc = value;
    if (isStatic) {
        setSharedPixmap(loadCachedPixmap(imgSrc), imgSrc);
    }
}

QString GameGraphicsItem::getSuffix() const
{
    return suffix;
}

void GameGraphicsItem::setSuffix(const QString &value)
{
    suffix = value;
}

int GameGraphicsItem::getAnimTime() const
{
    return animTime;
}

void GameGraphicsItem::setAnimTime(int msec)
{
    if (msec <= 0) {
        return;
    }
    animTime = msec;
    if (animTimer) {
        animTimer->setInterval(animTime);
    }
}

bool GameGraphicsItem::getIsStringNum() const
{
    return isStringNum;
}

void GameGraphicsItem::setIsStringNum(bool value)
{
    isStringNum = value;
}

bool GameGraphicsItem::isStaticItem() const
{
    return isStatic;
}

bool GameGraphicsItem::isAnime() const
{
    return animTimer && animTimer->isActive();
}

void GameGraphicsItem::setFrames(const QVector<QPixmap> &frames)
{
    m_sharedFrames.clear();
    m_frameOpaqueShapes.clear();
    m_frames = frames;
    imgCount = frames.size();
    isStatic = frames.size() <= 1;
    index = 0;
    if (isStatic && animTimer && animTimer->isActive()) {
        animTimer->stop();
    }
    if (!frames.isEmpty()) {
        this->setPixmap(frames.first());
        if (m_opaqueHitTesting) {
            refreshOpaqueShape(QString(), 0);
        }
    } else {
        this->setPixmap(QPixmap());
        m_cachedOpaqueShape.reset();
    }
}

void GameGraphicsItem::clearFrames()
{
    if (animTimer && animTimer->isActive()) {
        animTimer->stop();
    }
    m_frames.clear();
    m_sharedFrames.clear();
    m_frameOpaqueShapes.clear();
    imgCount = 0;
    index = 0;
    isStatic = true;
}

void GameGraphicsItem::preloadFrames() const
{
    if (!m_frames.isEmpty() || !m_sharedFrames.isEmpty() || imgCount <= 0 || imgSrc.isEmpty()) {
        return;
    }
    for (int i = 0; i < imgCount; ++i) {
        loadCachedPixmap(buildFramePath(i));
    }
}

void GameGraphicsItem::moveStop()
{
    if (moveTimer) {
        moveTimer->stop();
    }
}

void GameGraphicsItem::moveStart()
{
    if (moveTimer) {
        moveTimer->start();
    }
}
