#include "gamegraphicsitem.h"
#include "mathcustom.h"

#include <QDebug>
#include <QPixmapCache>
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
{
    this->setPos(pos);
    animation.setTargetObject(this);
    initTimers();

    if (!this->isStatic) {
        if (this->imgCount > 0) {
            animTimer->start(this->animTime);
        }
    } else if (!this->imgSrc.isEmpty()) {
        this->setPixmap(loadCachedPixmap(this->imgSrc));
    }
}

GameGraphicsItem::GameGraphicsItem(QObject *parent, const QString &imgSrc, const QPointF &pos)
    : GameGraphicsItem(parent, imgSrc, true, 50, 0, pos, {}, false)
{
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

QPixmap GameGraphicsItem::loadCachedPixmap(const QString &path)
{
    if (path.isEmpty()) {
        return QPixmap();
    }

    QPixmap pixmap;
    if (!QPixmapCache::find(path, &pixmap)) {
        if (pixmap.load(path)) {
            QPixmapCache::insert(path, pixmap);
        }
    }
    return pixmap;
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

void GameGraphicsItem::checkCollisions()
{
    bool hasTargets = false;

    if (collideItem) {
        hasTargets = true;
        if (collideItem != this && this->collidesWithItem(collideItem.data())) {
            emit SignalCollide();
            emit collidedWith(collideItem.data());
            afterCollide();
        }
    }

    for (auto it = m_collideItems.begin(); it != m_collideItems.end();) {
        if (it->isNull()) {
            it = m_collideItems.erase(it);
            continue;
        }
        hasTargets = true;
        GameGraphicsItem *target = it->data();
        if (target != this && target != collideItem.data() && this->collidesWithItem(target)) {
            emit SignalCollide();
            emit collidedWith(target);
            afterCollide();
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
    if (!m_frames.isEmpty()) {
        if (index >= 0 && index < m_frames.size()) {
            this->setPixmap(m_frames.at(index));
        }
        return;
    }

    const QString src = buildFramePath(index);
    const QPixmap pixmap = loadCachedPixmap(src);
    if (!pixmap.isNull()) {
        this->setPixmap(pixmap);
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
        this->setPixmap(loadCachedPixmap(imgSrc));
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
    m_frames = frames;
    imgCount = frames.size();
    isStatic = frames.size() <= 1;
    index = 0;
    if (!frames.isEmpty()) {
        this->setPixmap(frames.first());
    }
}

void GameGraphicsItem::clearFrames()
{
    m_frames.clear();
}

void GameGraphicsItem::preloadFrames() const
{
    if (!m_frames.isEmpty() || imgCount <= 0 || imgSrc.isEmpty()) {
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
