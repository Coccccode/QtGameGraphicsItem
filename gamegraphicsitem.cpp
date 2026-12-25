#include "gamegraphicsitem.h"
#include "gamescene.h"
#include "mathcustom.h"

#include <QDebug>
#include <QtMath>

#include <cmath>
#include <utility>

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
    , m_collider(this)
{
    this->setPos(pos);
    this->setFlag(QGraphicsItem::ItemUsesExtendedStyleOption, true);
    animation.setTargetObject(this);
    initTimers();

    if (!this->isStatic) {
        if (this->imgCount > 0) {
            animTimer->start(this->animTime);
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

void GameGraphicsItem::onCreate()
{
}

void GameGraphicsItem::onUpdate(double dt)
{
    for (const auto &comp : m_components) {
        if (comp && comp->isEnabled()) {
            comp->onUpdate(dt);
        }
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
    return static_cast<int>(m_components.size());
}

void GameGraphicsItem::clearComponents()
{
    for (auto &comp : m_components) {
        if (comp) {
            comp->onDetach();
        }
    }
    m_components.clear();
}

void GameGraphicsItem::setCollider(const Collider &collider)
{
    m_collider = collider;
    m_collider.setOwner(this);
}

void GameGraphicsItem::setCircleCollider(qreal radius, const QPointF &offset)
{
    m_collider.setOwner(this);
    m_collider.setCircle(radius, offset);
}

void GameGraphicsItem::setRectCollider(const QRectF &rect)
{
    m_collider.setOwner(this);
    m_collider.setRect(rect);
}

void GameGraphicsItem::setPolygonCollider(const QPolygonF &polygon)
{
    m_collider.setOwner(this);
    m_collider.setPolygon(polygon);
}

void GameGraphicsItem::clearCollider()
{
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
    if (pixmap && !pixmap->isNull()) {
        this->setPixmap(*pixmap);
        if (m_opaqueHitTesting) {
            refreshOpaqueShape(shapeKey);
        }
    }
}

SharedPixmap GameGraphicsItem::sharedPixmap() const
{
    return m_currentSharedPixmap;
}

void GameGraphicsItem::setSharedFrames(const QVector<SharedPixmap> &frames)
{
    m_frames.clear();
    m_sharedFrames = frames;
    imgCount = frames.size();
    isStatic = frames.size() <= 1;
    index = 0;
    if (!frames.isEmpty() && frames.first()) {
        setSharedPixmap(frames.first());
    }
}

void GameGraphicsItem::setOpaqueHitTesting(bool enabled, int alphaThreshold)
{
    m_opaqueHitTesting = enabled;
    m_alphaThreshold = alphaThreshold;
    if (enabled) {
        refreshOpaqueShape(imgSrc);
    } else {
        m_cachedOpaqueShape.reset();
    }
}

bool GameGraphicsItem::isOpaqueHitTestingEnabled() const
{
    return m_opaqueHitTesting;
}

void GameGraphicsItem::refreshOpaqueShape(const QString &key)
{
    const QPixmap current = this->pixmap();
    if (current.isNull()) {
        m_cachedOpaqueShape.reset();
        return;
    }
    const QString cacheKey = key.isEmpty()
        ? QString()
        : key + QStringLiteral("#alpha_") + QString::number(m_alphaThreshold);
    m_cachedOpaqueShape = ResourceManager::instance().opaqueShapeForPixmap(cacheKey, current, m_alphaThreshold);
}

void GameGraphicsItem::setCustomShape(const QPainterPath &path)
{
    m_customShape = path;
    m_hasCustomShape = true;
}

void GameGraphicsItem::clearCustomShape()
{
    m_customShape = QPainterPath();
    m_hasCustomShape = false;
}

void GameGraphicsItem::enableSpriteCache(bool enabled)
{
    setCacheMode(enabled ? QGraphicsItem::DeviceCoordinateCache : QGraphicsItem::NoCache);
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

void GameGraphicsItem::initTimers()
{
    animTimer = new QTimer(this);
    animTimer->setInterval(animTime);
    connect(animTimer, &QTimer::timeout, this, &GameGraphicsItem::playAnimation);

    collideTimer = new QTimer(this);
    collideTimer->setInterval(m_collideInterval);
    connect(collideTimer, &QTimer::timeout, this, &GameGraphicsItem::checkCollisions);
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
    if (isStatic || !animTimer || imgCount <= 0) {
        return false;
    }

    incremental = 1;
    if (index + startIndex < imgCount) {
        isStart = true;
        animTimer->start(animTime);
        if (phase.length() >= 2 && index + startIndex == phase[phase.length() - 2]) {
            return false;
        }
        return true;
    }
    return false;
}

bool GameGraphicsItem::backPhase()
{
    if (isStatic || !animTimer || imgCount <= 0) {
        return false;
    }
    if (!animTimer->isActive() && index <= 0) {
        return false;
    }

    if (isLog) {
        qDebug() << "phaseIndex:" << phaseIndex;
    }
    incremental = -1;
    isStart = true;
    animTimer->stop();
    animTimer->start(animTime);
    return true;
}

void GameGraphicsItem::playAnimation()
{
    if (!isStart || imgCount <= 0) {
        return;
    }

    if (!phase.isEmpty() && phaseIndex == 0) {
        phaseIndex += 1;
        animTimer->stop();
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
        animTimer->stop();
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
        } else {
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
    bool hasTargets = false;

    if (collideItem) {
        hasTargets = true;
        if (intersectsTarget(collideItem.data())) {
            onCollisionEnter(collideItem.data());
        }
    }

    for (auto it = m_collideItems.begin(); it != m_collideItems.end();) {
        if (it->isNull()) {
            it = m_collideItems.erase(it);
            continue;
        }
        hasTargets = true;
        GameGraphicsItem *target = it->data();
        if (target != collideItem.data() && intersectsTarget(target)) {
            onCollisionEnter(target);
        }
        ++it;
    }

    if (!hasTargets && collideTimer) {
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
        if (collideTimer && !collideTimer->isActive()) {
            collideTimer->start(m_collideInterval);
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
    if (collideTimer && !collideTimer->isActive()) {
        collideTimer->start(m_collideInterval);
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
            setSharedPixmap(m_sharedFrames.at(index));
        }
        return;
    }

    if (!m_frames.isEmpty()) {
        if (index >= 0 && index < m_frames.size()) {
            this->setPixmap(m_frames.at(index));
            if (m_opaqueHitTesting) {
                refreshOpaqueShape(QString());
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
    if (!isStatic && animTimer && imgCount > 0 && !animTimer->isActive()) {
        animTimer->start(animTime);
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
    m_frames = frames;
    imgCount = frames.size();
    isStatic = frames.size() <= 1;
    index = 0;
    if (!frames.isEmpty()) {
        this->setPixmap(frames.first());
        if (m_opaqueHitTesting) {
            refreshOpaqueShape(QString());
        }
    }
}

void GameGraphicsItem::clearFrames()
{
    m_frames.clear();
    m_sharedFrames.clear();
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
