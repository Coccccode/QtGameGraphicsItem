#include <QtTest/QtTest>

#include "gamegraphicsitem.h"
#include "gamepath.h"
#include "log.h"
#include "mathcustom.h"
#include "qgraphicsbackgroundscene.h"
#include "timetool.h"

#include <QGraphicsView>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QSignalSpy>

#include <cmath>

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
};

void TestGameGraphicsItem::testItemConstructorsAndSafeMethods()
{
    // Verify default and overloaded constructors are unambiguous and initialize all timers safely.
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

    // Zero delta should not produce NaN or change rotation.
    item.setRotation(15.0);
    item.moveTo(0.0, 0.0, 0.0);
    QCOMPARE(item.rotation(), 15.0);
    QCOMPARE(item.pos(), QPointF(0.0, 0.0));

    // Upward (0, -10) -> 0 deg
    item.moveTo(0.0, -10.0, 0.0);
    QVERIFY(qFuzzyCompare(item.rotation(), 0.0));
    QCOMPARE(item.pos(), QPointF(0.0, -10.0));

    // Right (+10, 0) -> +90 deg
    item.setPos(0.0, 0.0);
    item.moveTo(10.0, 0.0, 0.0);
    QVERIFY(qFuzzyCompare(item.rotation(), 90.0));

    // Left (-10, 0) -> -90 deg
    item.setPos(0.0, 0.0);
    item.moveTo(-10.0, 0.0, 0.0);
    QVERIFY(qFuzzyCompare(item.rotation(), -90.0));

    // Downward (0, +10) -> 180 deg
    item.setPos(0.0, 0.0);
    item.moveTo(0.0, 10.0, 0.0);
    QVERIFY(qFuzzyCompare(std::abs(item.rotation()), 180.0));

    // Diagonal (+10, -10) -> +45 deg, plus startAngle 30 -> 75 deg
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

    // Item b starts from its own independent m_moveTick = 0
    b.move();
    QVERIFY(qFuzzyCompare(b.pos().y(), 0.0));
    QVERIFY(yA3 > b.pos().y());

    // Calling movey multiple times should reuse a single timer safely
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

    // Loop mode (empty phase)
    item.start();
    QVERIFY(item.isAnime());
    item.playAnimation(); // renders frame 0, advances index -> 1
    QCOMPARE(item.getIndex(), 1);
    item.playAnimation(); // renders frame 1, advances index -> 2
    QCOMPARE(item.pixmap().width(), 17);
    QCOMPARE(item.getIndex(), 2);
    item.stop();
    QVERIFY(!item.isAnime());

    // Phase mode with 3 phases: boundaries at frames 2, 4, 6
    item.resetAnimation();
    item.setPhase({2, 4, 6});
    QSignalSpy phaseSpy(&item, &GameGraphicsItem::phaseEnd);
    item.start();
    item.playAnimation(); // phaseIndex 0 -> 1, stops timer, renders frame 0, index -> 1
    QCOMPARE(item.getPhaseIndex(), 1);
    QVERIFY(!item.isAnime());

    QVERIFY(item.nextPhase());
    QVERIFY(item.isAnime());
    item.playAnimation(); // index=1 -> index+1==phase[0]==2 -> emits phaseEnd(1), stops timer, index -> 2
    QCOMPARE(phaseSpy.count(), 1);
    QCOMPARE(phaseSpy.takeFirst().at(0).toInt(), 1);
    QVERIFY(!item.isAnime());

    // Reverse phase playback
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
    b->setPos(5, 5); // overlapping with a

    scene.addItem(a);
    scene.addItem(b);

    QSignalSpy collideSpy(a, &GameGraphicsItem::SignalCollide);
    QSignalSpy collidedWithSpy(a, &GameGraphicsItem::collidedWith);

    a->setCollideInterval(10);
    a->setCollideItem(b);
    QTRY_VERIFY_WITH_TIMEOUT(collideSpy.count() >= 1, 500);
    QVERIFY(collidedWithSpy.count() >= 1);

    // Destroy b while collision timer is running: must NOT crash (QPointer safety)
    scene.removeItem(b);
    delete b;

    // Wait a couple of timer ticks to ensure checkCollisions safely stops timer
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
    tool.start(15); // verifies start(msec) respects custom interval
    QVERIFY(tool.isRunning());
    QTRY_COMPARE_WITH_TIMEOUT(endSpy.count(), 1, 500);
    QCOMPARE(secSpy.count(), 2);
    QVERIFY(!tool.isRunning());

    // Non-blocking sleep handles <= 0 immediately and positive cleanly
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
        const int r2 = MathCustom::randomA(20, 10); // reversed bounds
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
    // Calling template methods with literals & temporaries from external TU (linker check)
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
    circle.setCircleParams(QPointF(10.0, 20.0), 5.0, 0.0);
    QCOMPARE(circle.getPos(), QPoint(15, 20));
    circle.advance(M_PI / 2.0);
    QVERIFY(qFuzzyCompare(circle.getPosF().x(), 10.0));
    QVERIFY(qFuzzyCompare(circle.getPosF().y(), 25.0));

    GamePath waypoints;
    waypoints.setWaypoints({QPointF(0, 0), QPointF(10, 0), QPointF(10, 10)});
    QCOMPARE(waypoints.advance(5.0), QPointF(5.0, 0.0));
    QCOMPARE(waypoints.advance(10.0), QPointF(10.0, 5.0));
    QCOMPARE(waypoints.advance(20.0), QPointF(10.0, 10.0));
}

QTEST_MAIN(TestGameGraphicsItem)
#include "test_gamegraphicsitem.moc"
