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
    m_stepSnapshot.clear();
    m_pendingOps.clear();
    m_pendingDestroySet.clear();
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
    if (!item || m_destroying) {
        return;
    }

    if (m_isUpdating) {
        m_pendingDestroySet.remove(item);
        m_pendingOps.push_back(PendingOp{PendingOpKind::Spawn, QPointer<GameGraphicsItem>(item), false});
        return;
    }

    attachEntityImmediate(item);
}

void GameScene::destroyItem(GameGraphicsItem *item, bool deleteObject)
{
    if (!item || m_destroying) {
        return;
    }

    if (m_isUpdating) {
        // Immediately prevent further updates/collisions for this item in the current frame.
        item->setEntityActive(false);
        m_pendingDestroySet.insert(item);
        // If already queued for Destroy, upgrade deleteObject if newly requested.
        for (int i = m_pendingOps.size() - 1; i >= 0; --i) {
            if (m_pendingOps[i].item.data() == item) {
                if (m_pendingOps[i].kind == PendingOpKind::Destroy) {
                    m_pendingOps[i].deleteObject = m_pendingOps[i].deleteObject || deleteObject;
                    return;
                }
                break;
            }
        }
        m_pendingOps.push_back(PendingOp{PendingOpKind::Destroy, QPointer<GameGraphicsItem>(item), deleteObject});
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

    const uint64_t entityId = item->entityId();
    connect(item, &QObject::destroyed, this, [this, item, entityId]() {
        if (m_destroying) {
            return;
        }
        m_entitySet.remove(item);
        m_entities.removeAll(item);
        m_collisionSystem.removeItemById(entityId);
    });

    item->onCreate();
}

void GameScene::detachEntityImmediate(GameGraphicsItem *item, bool deleteObject)
{
    if (!item) {
        return;
    }

    m_collisionSystem.removeItem(item);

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
    // Preserve exact chronological order of Spawn/Destroy calls, keeping m_isUpdating true
    // so any secondary spawn/destroy inside onCreate()/onDestroy() queues cleanly.
    constexpr int kMaxFlushPasses = 8;
    int pass = 0;
    while (!m_pendingOps.isEmpty() && pass < kMaxFlushPasses) {
        ++pass;
        const QVector<PendingOp> ops = std::move(m_pendingOps);
        m_pendingOps.clear();
        m_pendingDestroySet.clear();

        for (const PendingOp &op : ops) {
            GameGraphicsItem *raw = op.item.data();
            if (!raw) {
                continue;
            }
            if (op.kind == PendingOpKind::Spawn) {
                attachEntityImmediate(raw);
            } else {
                detachEntityImmediate(raw, op.deleteObject);
            }
        }
    }
    m_pendingDestroySet.clear();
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
    if (m_isUpdating) {
        const auto snapshot = m_entities;
        for (GameGraphicsItem *item : snapshot) {
            destroyItem(item, deleteObjects);
        }
        return;
    }

    // O(N) bulk detachment with QPointer snapshot so onDestroy() safely handles cross-entity deletion.
    QVector<QPointer<GameGraphicsItem>> snapshot;
    snapshot.reserve(m_entities.size());
    for (GameGraphicsItem *item : std::as_const(m_entities)) {
        snapshot.push_back(QPointer<GameGraphicsItem>(item));
    }
    m_entities.clear();
    m_entitySet.clear();
    m_collisionSystem.clear();

    for (const QPointer<GameGraphicsItem> &entry : std::as_const(snapshot)) {
        GameGraphicsItem *item = entry.data();
        if (!item) {
            continue;
        }
        disconnect(item, &QObject::destroyed, this, nullptr);
        item->onDestroy();
        if (entry.isNull()) {
            continue;
        }
        item->setGameScene(nullptr);
        if (item->scene() == this) {
            removeItem(item);
        }
        if (deleteObjects) {
            item->deleteLater();
        }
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
    if (m_paused || m_isUpdating) {
        m_elapsedTimer.restart();
        return;
    }

    // Sub-millisecond precision avoids 60/120/144Hz quantization jitter.
    const double rawDt = static_cast<double>(m_elapsedTimer.nsecsElapsed()) * 1e-9;
    m_elapsedTimer.restart();
    const double clampedDt = std::min(std::max(rawDt, 0.0), m_maxDeltaTime);

    if (m_fixedTimeStep > 0.0) {
        m_accumulator += clampedDt;
        while (m_accumulator >= m_fixedTimeStep && !m_paused && isLoopRunning()) {
            runSingleStep(m_fixedTimeStep);
            m_accumulator -= m_fixedTimeStep;
        }
    } else {
        runSingleStep(clampedDt);
    }
}

void GameScene::step(double dt)
{
    if (dt < 0.0 || m_isUpdating) {
        return;
    }
    runSingleStep(dt);
}

void GameScene::runSingleStep(double dt)
{
    if (m_isUpdating || m_destroying) {
        return;
    }

    m_isUpdating = true;

    onBeforeUpdate(dt);

    // Safe QPointer snapshot prevents UAF if one entity deletes another during onUpdate(dt).
    m_stepSnapshot.clear();
    m_stepSnapshot.reserve(m_entities.size());
    for (GameGraphicsItem *item : std::as_const(m_entities)) {
        m_stepSnapshot.push_back(QPointer<GameGraphicsItem>(item));
    }

    for (const QPointer<GameGraphicsItem> &entry : std::as_const(m_stepSnapshot)) {
        GameGraphicsItem *item = entry.data();
        if (item && item->isEntityActive() && !m_pendingDestroySet.contains(item)) {
            item->onUpdate(dt);
        }
    }

    if (m_collisionEnabled) {
        m_collisionSystem.update(m_entities);
    }

    onAfterUpdate(dt);

    flushPendingChanges();
    m_isUpdating = false;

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
