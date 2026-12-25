#ifndef GAMESCENE_H
#define GAMESCENE_H

#include "collider.h"
#include "gamegraphicsitem_global.h"
#include "qgraphicsbackgroundscene.h"

#include <QElapsedTimer>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QVector>

class GameGraphicsItem;

class GAMEGRAPHICSITEMSHARED_EXPORT GameScene : public QGraphicsBackgroundScene
{
    Q_OBJECT
public:
    explicit GameScene(QObject *parent = nullptr);
    explicit GameScene(const QString &backgroundPath, QObject *parent = nullptr);
    ~GameScene() override;

    // Configures QGraphicsScene::NoIndex (optimal for dynamic game objects) vs BspTreeIndex.
    void setDynamicSceneOptimization(bool enabled);
    bool isDynamicSceneOptimizationEnabled() const;

    // Deferred-safe entity lifecycle management: safe to call inside onUpdate(dt) / collision callbacks.
    void spawnItem(GameGraphicsItem *item);
    void destroyItem(GameGraphicsItem *item, bool deleteObject = true);
    bool containsEntity(const GameGraphicsItem *item) const;
    int entityCount() const;
    QVector<GameGraphicsItem *> entities() const;
    QVector<GameGraphicsItem *> findEntitiesByTag(const QString &tag) const;
    void clearEntities(bool deleteObjects = true);

    // Unified game loop control
    void startLoop(int targetFps = 60);
    void stopLoop();
    bool isLoopRunning() const;
    int targetFps() const;

    void setPaused(bool paused);
    bool isPaused() const;

    // Set fixedTimeStep > 0.0 for deterministic fixed-timestep simulation (e.g. 1.0 / 60.0).
    // Set <= 0.0 (default) to pass clamped real frame dt directly to onUpdate(dt).
    void setFixedTimeStep(double stepSeconds);
    double fixedTimeStep() const;

    void setMaxDeltaTime(double maxSeconds);
    double maxDeltaTime() const;

    // Advances the simulation by a deterministic dt (useful for unit tests & replays).
    void step(double dt);

    CollisionSystem &collisionSystem();
    const CollisionSystem &collisionSystem() const;

    void setCollisionEnabled(bool enabled);
    bool isCollisionEnabled() const;

signals:
    void frameUpdated(double dt);
    void collisionEntered(GameGraphicsItem *first, GameGraphicsItem *second);
    void collisionExited(GameGraphicsItem *first, GameGraphicsItem *second);

protected:
    virtual void onBeforeUpdate(double dt);
    virtual void onAfterUpdate(double dt);

private slots:
    void onLoopTick();

private:
    enum class PendingOpKind
    {
        Spawn,
        Destroy
    };

    struct PendingOp
    {
        PendingOpKind kind = PendingOpKind::Spawn;
        QPointer<GameGraphicsItem> item;
        bool deleteObject = true;
    };

    void initScene();
    void runSingleStep(double dt);
    void flushPendingChanges();
    void attachEntityImmediate(GameGraphicsItem *item);
    void detachEntityImmediate(GameGraphicsItem *item, bool deleteObject);

    QTimer *m_loopTimer = nullptr;
    QElapsedTimer m_elapsedTimer;
    int m_targetFps = 60;
    bool m_paused = false;
    bool m_isUpdating = false;
    bool m_destroying = false;
    bool m_collisionEnabled = true;
    double m_fixedTimeStep = 0.0;
    double m_maxDeltaTime = 0.05;
    double m_accumulator = 0.0;

    QVector<GameGraphicsItem *> m_entities;
    QSet<GameGraphicsItem *> m_entitySet;
    QVector<QPointer<GameGraphicsItem>> m_stepSnapshot;
    QVector<PendingOp> m_pendingOps;
    QSet<GameGraphicsItem *> m_pendingDestroySet;

    CollisionSystem m_collisionSystem;
};

#endif // GAMESCENE_H
