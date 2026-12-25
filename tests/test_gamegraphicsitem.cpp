#include <QtTest/QtTest>

#include "collider.h"
#include "gamecomponent.h"
#include "gamegraphicsitem.h"
#include "gamepath.h"
#include "gamescene.h"
#include "gameview.h"
#include "log.h"
#include "mathcustom.h"
#include "objectpool.h"
#include "qgraphicsbackgroundscene.h"
#include "resourcemanager.h"
#include "timetool.h"

#include <QFocusEvent>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QSignalSpy>
#include <QtMath>

#include <cmath>

namespace {

class VelocityComponent : public GameComponent
{
public:
    VelocityComponent(qreal vx, qreal vy)
        : m_vx(vx), m_vy(vy)
    {
    }

    void onUpdate(double dt) override
    {
        if (m_owner) {
            m_owner->moveBy(m_vx * dt, m_vy * dt);
        }
    }

private:
    qreal m_vx;
    qreal m_vy;
};

class SpawnerEntity : public GameGraphicsItem
{
public:
    bool created = false;
    bool destroyed = false;
    int updates = 0;
    bool spawnOnFirstUpdate = false;
    bool destroySelfOnSecondUpdate = false;
    GameGraphicsItem *spawnedChild = nullptr;

    void onCreate() override { created = true; }
    void onDestroy() override { destroyed = true; }

    void onUpdate(double dt) override
    {
        GameGraphicsItem::onUpdate(dt);
        ++updates;
        if (spawnOnFirstUpdate && updates == 1 && gameScene()) {
            spawnedChild = new GameGraphicsItem();
            spawnedChild->setTag(QStringLiteral("child"));
            gameScene()->spawnItem(spawnedChild);
        }
        if (destroySelfOnSecondUpdate && updates == 2 && gameScene()) {
            gameScene()->destroyItem(this, false);
        }
    }
};

} // namespace

class TestGameGraphicsItem : public QObject
{
    Q_OBJECT

private slots:
    void testItemConstructorsAndSafeMethods();
    void testMoveToAnglesAndZeroDelta();
    void testIndependentMoveState();
    void testFrameAnimationAndPhases();
    void testCollisionAndDanglingPointerSafety();
    void testPropertyAnimation();
    void testBackgroundSceneCachingAndRender();
    void testTimeToolFormattingAndCountdown();
    void testMathCustom();
    void testLogTemplate();
    void testGamePathTrajectories();

    // New v2 framework tests
    void testResourceManagerAndOpaqueShape();
    void testColliderShapesLayersAndFastPaths();
    void testCollisionSystemEnterStayExit();
    void testGameSceneLifecycleDeferredMutationAndComponents();
    void testObjectPoolLifecycle();
    void testGameViewPresetsAndKeyPolling();

    // Code review regression tests
    void testColliderRotatedOBBAndPolygon();
    void testCollisionSystemCallbackClearAndSingleSideRemove();
    void testGameScenePendingOrderReentrancyAndBoundingRect();
    void testObjectPoolSceneOwnershipSafety();
};

void TestGameGraphicsItem::testItemConstructorsAndSafeMethods()
{
    GameGraphicsItem defaultItem;
    QVERIFY(defaultItem.isStaticItem());
    QVERIFY(!defaultItem.isAnime());
    QVERIFY(!defaultItem.nextPhase());
    QVERIFY(!defaultItem.backPhase());
    defaultItem.moveStart();
    defaultItem.moveStop();

    GameGraphicsItem positionedItem(nullptr, QString(), QPointF(12.5, -7.5));
    QCOMPARE(positionedItem.pos(), QPointF(12.5, -7.5));
    QVERIFY(positionedItem.isStaticItem());
    QVERIFY(!positionedItem.isAnime());
    positionedItem.moveStart();
    positionedItem.moveStop();
}

void TestGameGraphicsItem::testMoveToAnglesAndZeroDelta()
{
    GameGraphicsItem item;
    item.setPos(0.0, 0.0);

    item.setRotation(15.0);
    item.moveTo(0.0, 0.0, 0.0);
    QCOMPARE(item.rotation(), 15.0);
    QCOMPARE(item.pos(), QPointF(0.0, 0.0));

    item.moveTo(0.0, -10.0, 0.0);
    QVERIFY(qFuzzyCompare(item.rotation(), 0.0));
    QCOMPARE(item.pos(), QPointF(0.0, -10.0));

    item.setPos(0.0, 0.0);
    item.moveTo(10.0, 0.0, 0.0);
    QVERIFY(qFuzzyCompare(item.rotation(), 90.0));

    item.setPos(0.0, 0.0);
    item.moveTo(-10.0, 0.0, 0.0);
    QVERIFY(qFuzzyCompare(item.rotation(), -90.0));

    item.setPos(0.0, 0.0);
    item.moveTo(0.0, 10.0, 0.0);
    QVERIFY(qFuzzyCompare(std::abs(item.rotation()), 180.0));

    item.setPos(0.0, 0.0);
    item.moveTo(10.0, -10.0, 30.0);
    QVERIFY(qFuzzyCompare(item.rotation(), 75.0));
}

void TestGameGraphicsItem::testIndependentMoveState()
{
    GameGraphicsItem a;
    GameGraphicsItem b;

    a.move();
    a.move();
    a.move();
    const qreal yA3 = a.pos().y();

    b.move();
    QVERIFY(qFuzzyCompare(b.pos().y(), 0.0));
    QVERIFY(yA3 > b.pos().y());

    a.movey(20);
    a.movey(20);
    a.moveStop();
}

void TestGameGraphicsItem::testFrameAnimationAndPhases()
{
    QVector<QPixmap> frames;
    for (int i = 0; i < 6; ++i) {
        QPixmap pm(16 + i, 16);
        pm.fill(Qt::red);
        frames.append(pm);
    }

    GameGraphicsItem item;
    item.setFrames(frames);
    QCOMPARE(item.getImgCount(), 6);
    QVERIFY(!item.isStaticItem());
    QCOMPARE(item.pixmap().width(), 16);

    item.start();
    QVERIFY(item.isAnime());
    item.playAnimation();
    QCOMPARE(item.getIndex(), 1);
    item.playAnimation();
    QCOMPARE(item.pixmap().width(), 17);
    QCOMPARE(item.getIndex(), 2);
    item.stop();
    QVERIFY(!item.isAnime());

    item.resetAnimation();
    item.setPhase({2, 4, 6});
    QSignalSpy phaseSpy(&item, &GameGraphicsItem::phaseEnd);
    item.start();
    item.playAnimation();
    QCOMPARE(item.getPhaseIndex(), 1);
    QVERIFY(!item.isAnime());

    QVERIFY(item.nextPhase());
    QVERIFY(item.isAnime());
    item.playAnimation();
    QCOMPARE(phaseSpy.count(), 1);
    QCOMPARE(phaseSpy.takeFirst().at(0).toInt(), 1);
    QVERIFY(!item.isAnime());

    QVERIFY(item.backPhase());
    QVERIFY(item.isAnime());
    item.stop();
}

void TestGameGraphicsItem::testCollisionAndDanglingPointerSafety()
{
    QGraphicsScene scene;
    QPixmap box(20, 20);
    box.fill(Qt::blue);

    auto *a = new GameGraphicsItem();
    a->setPixmap(box);
    a->setPos(0, 0);

    auto *b = new GameGraphicsItem();
    b->setPixmap(box);
    b->setPos(5, 5);

    scene.addItem(a);
    scene.addItem(b);

    QSignalSpy collideSpy(a, &GameGraphicsItem::SignalCollide);
    QSignalSpy collidedWithSpy(a, &GameGraphicsItem::collidedWith);

    a->setCollideInterval(10);
    a->setCollideItem(b);
    QTRY_VERIFY_WITH_TIMEOUT(collideSpy.count() >= 1, 500);
    QVERIFY(collidedWithSpy.count() >= 1);

    scene.removeItem(b);
    delete b;
    QTest::qWait(50);

    scene.removeItem(a);
    delete a;
}

void TestGameGraphicsItem::testPropertyAnimation()
{
    GameGraphicsItem item;
    item.setPos(0, 0);
    item.playAnime(50, 80, 40);
    QTRY_COMPARE_WITH_TIMEOUT(item.animation.state(), QAbstractAnimation::Stopped, 500);
    QCOMPARE(item.pos(), QPointF(50, 80));
}

void TestGameGraphicsItem::testBackgroundSceneCachingAndRender()
{
    QGraphicsBackgroundScene defaultScene;
    QVERIFY(defaultScene.backgroundPixmap().isNull());

    QObject parentObj;
    auto *childScene = new QGraphicsBackgroundScene(QString(), &parentObj);
    QCOMPARE(childScene->parent(), &parentObj);

    QPixmap bg(32, 32);
    bg.fill(Qt::green);
    childScene->setBackgroundPixmap(bg);
    QCOMPARE(childScene->backgroundPixmap().size(), QSize(32, 32));
    childScene->setSceneRect(0, 0, 64, 64);

    QImage target(64, 64, QImage::Format_ARGB32);
    target.fill(Qt::black);
    QPainter painter(&target);
    childScene->render(&painter);
    painter.end();

    QCOMPARE(target.pixelColor(32, 32), QColor(Qt::green));
}

void TestGameGraphicsItem::testTimeToolFormattingAndCountdown()
{
    QCOMPARE(TimeTool::numToStr(0), QStringLiteral("00"));
    QCOMPARE(TimeTool::numToStr(9), QStringLiteral("09"));
    QCOMPARE(TimeTool::numToStr(10), QStringLiteral("10"));
    QCOMPARE(TimeTool::numToStr(-3), QStringLiteral("-3"));

    QCOMPARE(TimeTool::secToTime(-5), QStringLiteral("00:00"));
    QCOMPARE(TimeTool::secToTime(65), QStringLiteral("01:05"));
    QCOMPARE(TimeTool::secToTime(3661), QStringLiteral("01:01:01"));
    QCOMPARE(TimeTool::secToTime(65, true), QStringLiteral("00:01:05"));

    TimeTool tool;
    tool.int2QString(42.5);
    QCOMPARE(tool.getTimeStr(), QStringLiteral("42.5"));
    tool.setTimeStr(QStringLiteral("custom"));
    QCOMPARE(tool.getTimeStr(), QStringLiteral("custom"));

    QSignalSpy endSpy(&tool, &TimeTool::timeEnd);
    QSignalSpy secSpy(&tool, QOverload<int>::of(&TimeTool::timeSec));
    tool.setTime(2);
    tool.start(15);
    QVERIFY(tool.isRunning());
    QTRY_COMPARE_WITH_TIMEOUT(endSpy.count(), 1, 500);
    QCOMPARE(secSpy.count(), 2);
    QCOMPARE(tool.getTime(), 0);
    QVERIFY(!tool.isRunning());

    TimeTool::sleep(0);
    TimeTool::sleep(-10);
    TimeTool::sleep(20);
}

void TestGameGraphicsItem::testMathCustom()
{
    QCOMPARE(MathCustom::random(5, 5), 5);
    QCOMPARE(MathCustom::randomA(7, 7), 7);

    for (int i = 0; i < 50; ++i) {
        const int r1 = MathCustom::random(10, 20);
        QVERIFY(r1 >= 10 && r1 < 20);
        const int r2 = MathCustom::randomA(20, 10);
        QVERIFY(r2 >= 10 && r2 < 20);
        const double rd = MathCustom::randomDouble(1.0, 2.0);
        QVERIFY(rd >= 1.0 && rd <= 2.0);
    }

    QCOMPARE(MathCustom::number(5), QStringLiteral("05"));
    QCOMPARE(MathCustom::number(15), QStringLiteral("15"));
    QCOMPARE(MathCustom::number(-2), QStringLiteral("-2"));

    QVERIFY(qFuzzyCompare(MathCustom::distance(QPointF(0, 0), QPointF(3, 4)), 5.0));
    QVERIFY(qFuzzyCompare(MathCustom::angleDegrees(QPointF(0, 0), QPointF(1, 0)), 90.0));
    QCOMPARE(MathCustom::clamp(15, 0, 10), 10);
    QCOMPARE(MathCustom::clamp(-5, 0, 10), 0);
}

void TestGameGraphicsItem::testLogTemplate()
{
    Log::setEnabled(false);
    QVERIFY(!Log::isEnabled());
    Log::log("silenced literal");
    Log::info(123);
    Log::warning(QStringLiteral("warn"));
    Log::error(3.14);
    Log::setEnabled(true);
    QVERIFY(Log::isEnabled());
}

void TestGameGraphicsItem::testGamePathTrajectories()
{
    gamePath defaultPath;
    QCOMPARE(defaultPath.getPos(), QPoint(0, 0));

    GamePath linear;
    linear.setLinearParams(2.0, 3.0);
    QCOMPARE(linear.evaluate(4.0), QPointF(4.0, 11.0));
    QCOMPARE(linear.advance(5.0), QPointF(5.0, 13.0));

    GamePath quad;
    quad.setQuadraticParams(1.0, 0.0, 2.0);
    QCOMPARE(quad.evaluate(3.0), QPointF(3.0, 11.0));

    GamePath circle;
    circle.setCircleParams(QPointF(10.0, 20.0), 5.0, M_PI / 2.0);
    QVERIFY(qFuzzyCompare(circle.getPosF().x(), 10.0));
    QVERIFY(qFuzzyCompare(circle.getPosF().y(), 25.0));
    circle.advance(M_PI / 2.0);
    circle.reset();
    QVERIFY(qFuzzyCompare(circle.getPosF().x(), 10.0));
    QVERIFY(qFuzzyCompare(circle.getPosF().y(), 25.0));

    GamePath sine;
    sine.setSineParams(10.0, 1.0, 5.0);
    QVERIFY(qFuzzyCompare(sine.evaluate(0.0).y(), 5.0));
    QVERIFY(qFuzzyCompare(sine.evaluate(M_PI / 2.0).y(), 15.0));

    GamePath waypoints;
    waypoints.setWaypoints({QPointF(0, 0), QPointF(10, 0), QPointF(10, 10)});
    QCOMPARE(waypoints.evaluate(0.5), QPointF(10.0, 0.0));
    QCOMPARE(waypoints.evaluate(0.75), QPointF(10.0, 5.0));
    QCOMPARE(waypoints.advance(5.0), QPointF(5.0, 0.0));
    QCOMPARE(waypoints.advance(10.0), QPointF(10.0, 5.0));
    QCOMPARE(waypoints.advance(20.0), QPointF(10.0, 10.0));
}

void TestGameGraphicsItem::testResourceManagerAndOpaqueShape()
{
    ResourceManager rm;

    // Create a 32x32 sprite with only the central 12x12 opaque (transparent border)
    QPixmap sprite(32, 32);
    sprite.fill(Qt::transparent);
    {
        QPainter p(&sprite);
        p.fillRect(10, 10, 12, 12, Qt::red);
    }

    SharedPixmap p1 = rm.registerPixmap(QStringLiteral("hero"), sprite);
    SharedPixmap p2 = rm.pixmap(QStringLiteral("hero"));
    QVERIFY(p1 && p1 == p2);
    QCOMPARE(rm.pixmapCount(), 1);

    // clearUnused keeps resources still held by callers
    QCOMPARE(rm.clearUnused(), 0);
    p1.reset();
    p2.reset();
    QCOMPARE(rm.clearUnused(), 1);
    QCOMPARE(rm.pixmapCount(), 0);

    // Verify slicePixmap extracts, mirrors, and scales cleanly
    rm.registerPixmap(QStringLiteral("atlas"), sprite);
    SharedPixmap sliced = rm.slicePixmap(QStringLiteral("atlas"),
                                         QStringLiteral("sliced_hero"),
                                         QRect(10, 10, 12, 12),
                                         2,
                                         true);
    QVERIFY(sliced && sliced->size() == QSize(24, 24));
    QCOMPARE(rm.pixmap(QStringLiteral("sliced_hero")), sliced);

    // Opaque shape hit-testing excludes transparent corners and includes opaque center
    auto shape = rm.opaqueShapeForPixmap(QStringLiteral("hero_shape"), sprite, 16);
    QVERIFY(shape && !shape->isEmpty());
    QVERIFY(!shape->contains(QPointF(2, 2)));
    QVERIFY(shape->contains(QPointF(15, 15)));

    // Verify GameGraphicsItem::shape() uses opaque shape when enabled
    GameGraphicsItem item;
    item.setSharedPixmap(ResourceManager::instance().registerPixmap(QStringLiteral("test_opaque_sprite"), sprite),
                         QStringLiteral("test_opaque_sprite"));
    item.setOpaqueHitTesting(true, 16);
    const QPainterPath itemShape = item.shape();
    QVERIFY(!itemShape.contains(QPointF(2, 2)));
    QVERIFY(itemShape.contains(QPointF(15, 15)));
    ResourceManager::instance().releasePixmap(QStringLiteral("test_opaque_sprite"));
}

void TestGameGraphicsItem::testColliderShapesLayersAndFastPaths()
{
    GameGraphicsItem a;
    GameGraphicsItem b;
    a.setPos(0, 0);
    b.setPos(15, 0);

    // Circle vs Circle fast path
    a.setCircleCollider(10.0);
    b.setCircleCollider(10.0);
    QVERIFY(a.collider()->intersects(*b.collider()));

    b.setPos(25, 0);
    QVERIFY(!a.collider()->intersects(*b.collider()));

    // Layer / mask filtering
    b.setPos(10, 0);
    a.collider()->setLayer(1u << 0);
    a.collider()->setMask(1u << 1);
    b.collider()->setLayer(1u << 2); // Not matched by a's mask
    b.collider()->setMask(1u << 0);
    QVERIFY(!a.collider()->intersects(*b.collider()));

    b.collider()->setLayer(1u << 1); // Now matched!
    QVERIFY(a.collider()->intersects(*b.collider()));

    // Circle vs AABB Rect fast path
    b.setRectCollider(QRectF(0, -10, 20, 20));
    b.setPos(9, 0);
    QVERIFY(a.collider()->intersects(*b.collider()));
    b.setPos(12, 0);
    QVERIFY(!a.collider()->intersects(*b.collider()));

    // Custom collision hook priority
    bool customCalled = false;
    a.setCollider(Collider::makeCustom(QRectF(-10, -10, 20, 20), [&](const Collider &, const Collider &) {
        customCalled = true;
        return true;
    }));
    QVERIFY(a.collider()->intersects(*b.collider()));
    QVERIFY(customCalled);
}

void TestGameGraphicsItem::testCollisionSystemEnterStayExit()
{
    CollisionSystem sys;
    int enterCount = 0;
    int stayCount = 0;
    int exitCount = 0;

    sys.setOnCollisionEnter([&](GameGraphicsItem *, GameGraphicsItem *) { ++enterCount; });
    sys.setOnCollisionStay([&](GameGraphicsItem *, GameGraphicsItem *) { ++stayCount; });
    sys.setOnCollisionExit([&](GameGraphicsItem *, GameGraphicsItem *) { ++exitCount; });

    GameGraphicsItem a;
    GameGraphicsItem b;
    a.setCircleCollider(10.0);
    b.setCircleCollider(10.0);
    a.setPos(0, 0);
    b.setPos(10, 0);

    QVector<GameGraphicsItem *> list{&a, &b};

    sys.update(list);
    QCOMPARE(enterCount, 1);
    QCOMPARE(stayCount, 0);
    QCOMPARE(exitCount, 0);
    QCOMPARE(sys.activeCollisionCount(), 1);

    sys.update(list);
    QCOMPARE(enterCount, 1);
    QCOMPARE(stayCount, 1);
    QCOMPARE(exitCount, 0);

    // Move apart -> triggers exit
    b.setPos(100, 0);
    sys.update(list);
    QCOMPARE(exitCount, 1);
    QCOMPARE(sys.activeCollisionCount(), 0);

    // Spatial query
    Collider probe = Collider::makeCircle(15.0, QPointF(0, 0));
    const auto hits = CollisionSystem::queryCollisions(probe, list);
    QCOMPARE(hits.size(), 1);
    QCOMPARE(hits.first(), &a);
}

void TestGameGraphicsItem::testGameSceneLifecycleDeferredMutationAndComponents()
{
    GameScene scene;
    QVERIFY(scene.isDynamicSceneOptimizationEnabled());
    QCOMPARE(scene.itemIndexMethod(), QGraphicsScene::NoIndex);

    auto *entity = new SpawnerEntity();
    entity->spawnOnFirstUpdate = true;
    entity->destroySelfOnSecondUpdate = true;
    entity->addComponent<VelocityComponent>(100.0, 0.0);
    QCOMPARE(entity->componentCount(), 1);
    QVERIFY(entity->getComponent<VelocityComponent>() != nullptr);

    scene.spawnItem(entity);
    QVERIFY(entity->created);
    QCOMPARE(scene.entityCount(), 1);

    // Step 1: moves by 100*0.1 = 10px and deferred-spawns child entity
    scene.step(0.1);
    QVERIFY(qFuzzyCompare(entity->x(), 10.0));
    QCOMPARE(scene.entityCount(), 2);
    QCOMPARE(scene.findEntitiesByTag(QStringLiteral("child")).size(), 1);

    // Step 2: entity deferred-destroys itself cleanly without mutating mid-iteration
    scene.step(0.1);
    QVERIFY(entity->destroyed);
    QCOMPARE(scene.entityCount(), 1);
    QVERIFY(!scene.containsEntity(entity));

    delete entity;
    // Intentionally leave spawned child in scene to verify safe GameScene::~GameScene() destruction order
}

void TestGameGraphicsItem::testObjectPoolLifecycle()
{
    int acquiredHooks = 0;
    int releasedHooks = 0;
    ObjectPool<GameGraphicsItem> pool(
        []() { return new GameGraphicsItem(); },
        [&](GameGraphicsItem *item) {
            ++acquiredHooks;
            item->setVisible(true);
        },
        [&](GameGraphicsItem *item) {
            ++releasedHooks;
            item->setVisible(false);
        },
        3);

    pool.prewarm(2);
    QCOMPARE(pool.availableCount(), 2);
    QCOMPARE(pool.activeCount(), 0);
    QCOMPARE(releasedHooks, 2);

    auto *a = pool.acquire();
    auto *b = pool.acquire();
    auto *c = pool.acquire();
    auto *d = pool.acquire(); // Exceeds maxCapacity == 3 -> nullptr
    QVERIFY(a && b && c);
    QVERIFY(!d);
    QCOMPARE(pool.activeCount(), 3);
    QCOMPARE(acquiredHooks, 3);

    QVERIFY(pool.release(b));
    QCOMPARE(pool.activeCount(), 2);
    QCOMPARE(pool.availableCount(), 1);

    // Next acquire reuses b without new allocation
    auto *reused = pool.acquire();
    QCOMPARE(reused, b);
}

void TestGameGraphicsItem::testGameViewPresetsAndKeyPolling()
{
    GameView view;
    QCOMPARE(view.performancePreset(), GameView::PerformancePreset::DynamicAction);
    QCOMPARE(view.viewportUpdateMode(), QGraphicsView::FullViewportUpdate);
    QVERIFY(view.optimizationFlags().testFlag(QGraphicsView::DontAdjustForAntialiasing));

    view.applyPerformancePreset(GameView::PerformancePreset::Balanced);
    QCOMPARE(view.viewportUpdateMode(), QGraphicsView::SmartViewportUpdate);

    view.applyPerformancePreset(GameView::PerformancePreset::StaticScene);
    QCOMPARE(view.viewportUpdateMode(), QGraphicsView::MinimalViewportUpdate);

    // Verify continuous key press/release state polling
    QKeyEvent pressEvt(QEvent::KeyPress, Qt::Key_D, Qt::NoModifier);
    QCoreApplication::sendEvent(&view, &pressEvt);
    QVERIFY(view.isKeyPressed(Qt::Key_D));

    QKeyEvent releaseEvt(QEvent::KeyRelease, Qt::Key_D, Qt::NoModifier);
    QCoreApplication::sendEvent(&view, &releaseEvt);
    QVERIFY(!view.isKeyPressed(Qt::Key_D));

    // Verify navigation keys are consumed under DynamicAction and focusOut clears pressed keys
    view.applyPerformancePreset(GameView::PerformancePreset::DynamicAction);
    QVERIFY(view.consumeNavigationKeys());
    QKeyEvent rightEvt(QEvent::KeyPress, Qt::Key_Right, Qt::NoModifier);
    QCoreApplication::sendEvent(&view, &rightEvt);
    QVERIFY(view.isKeyPressed(Qt::Key_Right));
    QFocusEvent focusOut(QEvent::FocusOut);
    QCoreApplication::sendEvent(&view, &focusOut);
    QVERIFY(!view.isKeyPressed(Qt::Key_Right));
}

void TestGameGraphicsItem::testColliderRotatedOBBAndPolygon()
{
    GameGraphicsItem a;
    GameGraphicsItem b;
    a.setRectCollider(QRectF(-10, -10, 20, 20));
    b.setRectCollider(QRectF(-10, -10, 20, 20));

    // Tangent axis-aligned edges intersect consistently (inclusive boundary)
    a.setPos(0, 0);
    b.setPos(20, 0);
    QVERIFY(a.collider()->intersects(*b.collider()));

    // 90-degree rotation is still axis-aligned
    a.setRotation(90.0);
    QVERIFY(a.collider()->isAxisAligned());

    // 45-degree rotated OBBs: diagonal half-extent is 10*sqrt(2) ~= 14.14 -> at x=25 they overlap, at x=30 they don't
    a.setRotation(45.0);
    b.setRotation(45.0);
    QVERIFY(!a.collider()->isAxisAligned());
    b.setPos(25, 0);
    QVERIFY(a.collider()->intersects(*b.collider()));
    b.setPos(30, 0);
    QVERIFY(!a.collider()->intersects(*b.collider()));

    // Circle vs 45-degree rotated OBB (corner distance ~14.14, flat edge distance 10.0)
    b.setRotation(0.0);
    b.setCircleCollider(5.0);
    b.setPos(18, 0); // 18 - 14.14 = 3.86 <= 5 -> intersects rotated corner
    QVERIFY(a.collider()->intersects(*b.collider()));
    b.setPos(20, 0); // 20 - 14.14 = 5.86 > 5 -> does not intersect
    QVERIFY(!a.collider()->intersects(*b.collider()));
    b.setPos(0, 0);  // center strictly inside rotated OBB
    QVERIFY(a.collider()->intersects(*b.collider()));

    // Convex triangle vs Circle
    QPolygonF tri;
    tri << QPointF(0, -10) << QPointF(10, 10) << QPointF(-10, 10);
    a.setRotation(0.0);
    a.setPolygonCollider(tri);
    b.setRotation(0.0);
    b.setCircleCollider(5.0);
    b.setPos(0, 12);
    QVERIFY(a.collider()->intersects(*b.collider()));
    b.setPos(0, 20);
    QVERIFY(!a.collider()->intersects(*b.collider()));
}

void TestGameGraphicsItem::testCollisionSystemCallbackClearAndSingleSideRemove()
{
    CollisionSystem sys;
    int exitCount = 0;

    GameGraphicsItem a;
    GameGraphicsItem b;
    QVERIFY(a.entityId() != b.entityId());
    a.setCircleCollider(10.0);
    b.setCircleCollider(10.0);
    a.setPos(0, 0);
    b.setPos(5, 0);

    // Callback calling sys.clear() during Exit must NOT invalidate iterators or crash
    sys.setOnCollisionExit([&](GameGraphicsItem *, GameGraphicsItem *) {
        ++exitCount;
        sys.clear();
    });

    QVector<GameGraphicsItem *> list{&a, &b};
    sys.update(list);
    QCOMPARE(sys.activeCollisionCount(), 1);

    // Removing b notifies surviving partner a via Exit
    sys.removeItem(&b);
    QCOMPARE(exitCount, 1);
    QCOMPARE(sys.activeCollisionCount(), 0);

    // Direct deletion of a colliding entity inside GameScene triggers safe removeItemById with nullptr
    GameScene scene;
    int survivorExitCount = 0;
    GameGraphicsItem *lastExitPartner = reinterpret_cast<GameGraphicsItem *>(0x1);
    class ExitTracker : public GameGraphicsItem
    {
    public:
        int *countPtr = nullptr;
        GameGraphicsItem **partnerPtr = nullptr;
        void onCollisionExit(GameGraphicsItem *other) override
        {
            if (countPtr) {
                ++(*countPtr);
            }
            if (partnerPtr) {
                *partnerPtr = other;
            }
        }
    };
    auto *survivor = new ExitTracker();
    survivor->countPtr = &survivorExitCount;
    survivor->partnerPtr = &lastExitPartner;
    survivor->setCircleCollider(10.0);
    survivor->setPos(0, 0);

    auto *doomed = new GameGraphicsItem();
    doomed->setCircleCollider(10.0);
    doomed->setPos(5, 0);

    scene.spawnItem(survivor);
    scene.spawnItem(doomed);
    scene.step(0.016);
    QCOMPARE(scene.collisionSystem().activeCollisionCount(), 1);

    delete doomed; // Direct delete during active collision must NOT touch doomed or crash!
    QCOMPARE(survivorExitCount, 1);
    QVERIFY(lastExitPartner == nullptr);
    QCOMPARE(scene.collisionSystem().activeCollisionCount(), 0);

    // Reversed X/ID order: higher-ID item placed to the LEFT of lower-ID item
    // so sweep-and-prune order differs from canonical entityId order!
    int rightSurvivorExits = 0;
    GameGraphicsItem *rightLastPartner = reinterpret_cast<GameGraphicsItem *>(0x1);
    auto *rightLowerId = new ExitTracker();
    rightLowerId->countPtr = &rightSurvivorExits;
    rightLowerId->partnerPtr = &rightLastPartner;
    rightLowerId->setCircleCollider(10.0);
    rightLowerId->setPos(200, 0);

    auto *leftHigherId = new GameGraphicsItem();
    QVERIFY(leftHigherId->entityId() > rightLowerId->entityId());
    leftHigherId->setCircleCollider(10.0);
    leftHigherId->setPos(195, 0);

    scene.spawnItem(rightLowerId);
    scene.spawnItem(leftHigherId);
    scene.step(0.016);
    QCOMPARE(scene.collisionSystem().activeCollisionCount(), 1);

    delete leftHigherId;
    QCOMPARE(rightSurvivorExits, 1);
    QVERIFY(rightLastPartner == nullptr);
    QCOMPARE(scene.collisionSystem().activeCollisionCount(), 0);

    // Also test deleting the lower-ID partner while higher-ID partner survives on the left
    int leftSurvivorExits = 0;
    GameGraphicsItem *leftLastPartner = reinterpret_cast<GameGraphicsItem *>(0x1);
    auto *lowerDoomed = new GameGraphicsItem();
    lowerDoomed->setCircleCollider(10.0);
    lowerDoomed->setPos(405, 0);

    auto *higherSurvivorLeft = new ExitTracker();
    QVERIFY(higherSurvivorLeft->entityId() > lowerDoomed->entityId());
    higherSurvivorLeft->countPtr = &leftSurvivorExits;
    higherSurvivorLeft->partnerPtr = &leftLastPartner;
    higherSurvivorLeft->setCircleCollider(10.0);
    higherSurvivorLeft->setPos(400, 0);

    scene.spawnItem(lowerDoomed);
    scene.spawnItem(higherSurvivorLeft);
    scene.step(0.016);
    QCOMPARE(scene.collisionSystem().activeCollisionCount(), 1);

    delete lowerDoomed;
    QCOMPARE(leftSurvivorExits, 1);
    QVERIFY(leftLastPartner == nullptr);
    QCOMPARE(scene.collisionSystem().activeCollisionCount(), 0);
}

void TestGameGraphicsItem::testGameScenePendingOrderReentrancyAndBoundingRect()
{
    GameScene scene;

    // Verify shape() <= boundingRect() even with no QPixmap set
    auto *trigger = new GameGraphicsItem();
    trigger->setRectCollider(QRectF(0, 0, 40, 60));
    QVERIFY(trigger->boundingRect().contains(trigger->shape().boundingRect()));
    scene.spawnItem(trigger);

    // Same-frame spawnItem(x) followed by destroyItem(x) must honor chronological order
    class OrderTester : public GameGraphicsItem
    {
    public:
        bool ran = false;
        GameGraphicsItem *ephemeral = nullptr;
        void onUpdate(double) override
        {
            if (ran || !gameScene()) {
                return;
            }
            ran = true;
            // Re-entrant step() call must be safely ignored
            gameScene()->step(0.016);
            ephemeral = new GameGraphicsItem();
            gameScene()->spawnItem(ephemeral);
            gameScene()->destroyItem(ephemeral, false);
        }
    };

    auto *tester = new OrderTester();
    scene.spawnItem(tester);
    scene.step(0.016);
    QVERIFY(tester->ran);
    QVERIFY(tester->ephemeral != nullptr);
    QVERIFY(!scene.containsEntity(tester->ephemeral));
    delete tester->ephemeral;
}

void TestGameGraphicsItem::testObjectPoolSceneOwnershipSafety()
{
    // Verify ObjectPool holding QObject/GameGraphicsItem does NOT double-free if QGraphicsScene
    // destroys the items before ObjectPool::~ObjectPool() runs!
    ObjectPool<GameGraphicsItem> pool(
        []() { return new GameGraphicsItem(); },
        nullptr,
        nullptr,
        4);

    {
        QGraphicsScene tempScene;
        auto *a = pool.acquire();
        auto *b = pool.acquire();
        tempScene.addItem(a);
        tempScene.addItem(b);
        pool.release(b);
        // tempScene destructor deletes both a and b here!
    }

    QCOMPARE(pool.activeCount(), 0);
    QCOMPARE(pool.availableCount(), 0);
    pool.clear(); // Must safely no-op without double-free!

    // Duplicate release and releasing unknown pointer must return false
    auto *c = pool.acquire();
    QVERIFY(pool.release(c));
    QVERIFY(!pool.release(c));
    GameGraphicsItem external;
    QVERIFY(!pool.release(&external));
    pool.releaseAll();

    // If onRelease callback itself deletes a QObject, release() must NOT double-free or UAF!
    ObjectPool<GameGraphicsItem> selfDeletePool(
        []() { return new GameGraphicsItem(); },
        nullptr,
        [](GameGraphicsItem *item) { delete item; },
        2);
    auto *ephemeral = selfDeletePool.acquire();
    QVERIFY(selfDeletePool.release(ephemeral));
    QCOMPARE(selfDeletePool.totalCount(), 0);
}

QTEST_MAIN(TestGameGraphicsItem)
#include "test_gamegraphicsitem.moc"
