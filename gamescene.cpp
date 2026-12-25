#include "gamescene.h"
#include "gamegraphicsitem.h"

#include <algorithm>
#include <utility>

GameScene::GameScene(QObject *parent)
    : QGraphicsBackgroundScene(parent)
{
    initScene();
}

GameScene::GameScene(const QString &backgroundPath, QObject *parent)
    : QGraphicsBackgroundScene(backgroundPath, parent)
{
    initScene();
}

GameScene::~GameScene()
{
    m_destroying = true;
    stopLoop();
    for (GameGraphicsItem *item : std::as_const(m_entities)) {
        if (item) {
            disconnect(item, &QObject::destroyed, this, nullptr);
            item->setGameScene(nullptr);
        }
    }
    m_collisionSystem.clear();
    m_entities.clear();
    m_entitySet.clear();
    m_pendingAdd.clear();
    m_pendingRemove.clear();
}

void GameScene::initScene()
{
    // Dynamic 2D games move entities every frame; BSP indexing maintenance often becomes a bottleneck.
    setItemIndexMethod(QGraphicsScene::NoIndex);

    m_loopTimer = new QTimer(this);
    m_loopTimer->setTimerType(Qt::PreciseTimer);
    connect(m_loopTimer, &QTimer::timeout, this, &GameScene::onLoopTick);

    m_collisionSystem.setOnCollisionEnter([this](GameGraphicsItem *a, GameGraphicsItem *b) {
        emit collisionEntered(a, b);
    });
    m_collisionSystem.setOnCollisionExit([this](GameGraphicsItem *a, GameGraphicsItem *b) {
        emit collisionExited(a, b);
    });
}

void GameScene::setDynamicSceneOptimization(bool enabled)
{
    setItemIndexMethod(enabled ? QGraphicsScene::NoIndex : QGraphicsScene::BspTreeIndex);
}

bool GameScene::isDynamicSceneOptimizationEnabled() const
{
    return itemIndexMethod() == QGraphicsScene::NoIndex;
}

void GameScene::spawnItem(GameGraphicsItem *item)
{
    if (!item) {
        return;
    }

    if (m_isUpdating) {
        for (const auto &pending : std::as_const(m_pendingAdd)) {
            if (pending.data() == item) {
                return;
            }
        }
        m_pendingAdd.append(QPointer<GameGraphicsItem>(item));
        return;
    }

    attachEntityImmediate(item);
}

void GameScene::destroyItem(GameGraphicsItem *item, bool deleteObject)
{
    if (!item) {
        return;
    }

    if (m_isUpdating) {
        for (const auto &pending : std::as_const(m_pendingRemove)) {
            if (pending.item.data() == item) {
                return;
            }
        }
        m_pendingRemove.append(PendingRemoval{QPointer<GameGraphicsItem>(item), deleteObject});
        return;
    }

    detachEntityImmediate(item, deleteObject);
}

void GameScene::attachEntityImmediate(GameGraphicsItem *item)
{
    if (!item || m_entitySet.contains(item)) {
        return;
    }

    if (item->scene() != this) {
        addItem(item);
    }
    m_entities.append(item);
    m_entitySet.insert(item);
    item->setGameScene(this);

    connect(item, &QObject::destroyed, this, [this, item]() {
        if (m_destroying) {
            return;
        }
        m_entitySet.remove(item);
        m_entities.removeAll(item);
    });

    item->onCreate();
}

void GameScene::detachEntityImmediate(GameGraphicsItem *item, bool deleteObject)
{
    if (!item) {
        return;
    }

    if (m_entitySet.remove(item)) {
        disconnect(item, &QObject::destroyed, this, nullptr);
        m_entities.removeAll(item);
        item->onDestroy();
        item->setGameScene(nullptr);
    }

    if (item->scene() == this) {
        removeItem(item);
    }

    if (deleteObject) {
        item->deleteLater();
    }
}

void GameScene::flushPendingChanges()
{
    if (!m_pendingRemove.isEmpty()) {
        const auto removals = std::move(m_pendingRemove);
        m_pendingRemove.clear();
        for (const auto &entry : removals) {
            if (entry.item) {
                detachEntityImmediate(entry.item.data(), entry.deleteObject);
            }
        }
    }

    if (!m_pendingAdd.isEmpty()) {
        const auto additions = std::move(m_pendingAdd);
        m_pendingAdd.clear();
        for (const auto &entry : additions) {
            if (entry) {
                attachEntityImmediate(entry.data());
            }
        }
    }
}

bool GameScene::containsEntity(const GameGraphicsItem *item) const
{
    return item && m_entitySet.contains(const_cast<GameGraphicsItem *>(item));
}

int GameScene::entityCount() const
{
    return m_entities.size();
}

QVector<GameGraphicsItem *> GameScene::entities() const
{
    return m_entities;
}

QVector<GameGraphicsItem *> GameScene::findEntitiesByTag(const QString &tag) const
{
    QVector<GameGraphicsItem *> result;
    for (GameGraphicsItem *item : m_entities) {
        if (item && item->tag() == tag) {
            result.append(item);
        }
    }
    return result;
}

void GameScene::clearEntities(bool deleteObjects)
{
    const auto snapshot = m_entities;
    for (GameGraphicsItem *item : snapshot) {
        destroyItem(item, deleteObjects);
    }
    if (!m_isUpdating) {
        m_collisionSystem.clear();
    }
}

void GameScene::startLoop(int targetFps)
{
    m_targetFps = targetFps > 0 ? targetFps : 60;
    const int intervalMs = std::max(1, static_cast<int>(1000.0 / m_targetFps));
    m_accumulator = 0.0;
    m_elapsedTimer.start();
    m_loopTimer->start(intervalMs);
}

void GameScene::stopLoop()
{
    if (m_loopTimer) {
        m_loopTimer->stop();
    }
}

bool GameScene::isLoopRunning() const
{
    return m_loopTimer && m_loopTimer->isActive();
}

int GameScene::targetFps() const
{
    return m_targetFps;
}

void GameScene::setPaused(bool paused)
{
    m_paused = paused;
    if (!m_paused && isLoopRunning()) {
        m_elapsedTimer.restart();
    }
}

bool GameScene::isPaused() const
{
    return m_paused;
}

void GameScene::setFixedTimeStep(double stepSeconds)
{
    m_fixedTimeStep = stepSeconds > 0.0 ? stepSeconds : 0.0;
}

double GameScene::fixedTimeStep() const
{
    return m_fixedTimeStep;
}

void GameScene::setMaxDeltaTime(double maxSeconds)
{
    if (maxSeconds > 0.0) {
        m_maxDeltaTime = maxSeconds;
    }
}

double GameScene::maxDeltaTime() const
{
    return m_maxDeltaTime;
}

void GameScene::onLoopTick()
{
    if (m_paused) {
        m_elapsedTimer.restart();
        return;
    }

    const double rawDt = static_cast<double>(m_elapsedTimer.restart()) / 1000.0;
    const double clampedDt = std::min(std::max(rawDt, 0.0), m_maxDeltaTime);

    if (m_fixedTimeStep > 0.0) {
        m_accumulator += clampedDt;
        while (m_accumulator >= m_fixedTimeStep) {
            runSingleStep(m_fixedTimeStep);
            m_accumulator -= m_fixedTimeStep;
        }
    } else {
        runSingleStep(clampedDt);
    }
}

void GameScene::step(double dt)
{
    if (dt < 0.0) {
        return;
    }
    runSingleStep(dt);
}

void GameScene::runSingleStep(double dt)
{
    m_isUpdating = true;

    onBeforeUpdate(dt);

    const auto snapshot = m_entities;
    for (GameGraphicsItem *item : snapshot) {
        if (item && item->isEntityActive()) {
            item->onUpdate(dt);
        }
    }

    if (m_collisionEnabled) {
        m_collisionSystem.update(m_entities);
    }

    onAfterUpdate(dt);

    m_isUpdating = false;
    flushPendingChanges();

    emit frameUpdated(dt);
}

CollisionSystem &GameScene::collisionSystem()
{
    return m_collisionSystem;
}

const CollisionSystem &GameScene::collisionSystem() const
{
    return m_collisionSystem;
}

void GameScene::setCollisionEnabled(bool enabled)
{
    m_collisionEnabled = enabled;
}

bool GameScene::isCollisionEnabled() const
{
    return m_collisionEnabled;
}

void GameScene::onBeforeUpdate(double dt)
{
    Q_UNUSED(dt);
}

void GameScene::onAfterUpdate(double dt)
{
    Q_UNUSED(dt);
}
