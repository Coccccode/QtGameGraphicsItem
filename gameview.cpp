#include "gameview.h"

#include <QFocusEvent>
#include <QFrame>
#include <QKeyEvent>
#include <QPaintEvent>

GameView::GameView(QWidget *parent)
    : QGraphicsView(parent)
{
    applyPerformancePreset(PerformancePreset::DynamicAction);
    m_fpsTimer.start();
}

GameView::GameView(QGraphicsScene *scene, QWidget *parent)
    : QGraphicsView(scene, parent)
{
    applyPerformancePreset(PerformancePreset::DynamicAction);
    m_fpsTimer.start();
}

void GameView::applyPerformancePreset(PerformancePreset preset)
{
    m_preset = preset;

    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setTransformationAnchor(QGraphicsView::NoAnchor);
    setResizeAnchor(QGraphicsView::NoAnchor);

    // Clear previous optimization flags before applying preset
    setOptimizationFlag(QGraphicsView::DontAdjustForAntialiasing, false);
    setOptimizationFlag(QGraphicsView::DontSavePainterState, false);

    switch (preset) {
    case PerformancePreset::DynamicAction:
        setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
        // Disable background caching for scrolling worlds so camera moves never fight stale cache tiles.
        setCacheMode(QGraphicsView::CacheNone);
        setOptimizationFlag(QGraphicsView::DontAdjustForAntialiasing, true);
        setRenderHints(QPainter::SmoothPixmapTransform);
        m_consumeNavKeys = true;
        break;
    case PerformancePreset::Balanced:
        setViewportUpdateMode(QGraphicsView::SmartViewportUpdate);
        setCacheMode(QGraphicsView::CacheBackground);
        setOptimizationFlag(QGraphicsView::DontAdjustForAntialiasing, true);
        setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        m_consumeNavKeys = true;
        break;
    case PerformancePreset::StaticScene:
        setViewportUpdateMode(QGraphicsView::MinimalViewportUpdate);
        setCacheMode(QGraphicsView::CacheBackground);
        setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        m_consumeNavKeys = false;
        break;
    }
}

GameView::PerformancePreset GameView::performancePreset() const
{
    return m_preset;
}

void GameView::setConsumeNavigationKeys(bool consume)
{
    m_consumeNavKeys = consume;
}

bool GameView::consumeNavigationKeys() const
{
    return m_consumeNavKeys;
}

bool GameView::isNavigationKey(int key)
{
    switch (key) {
    case Qt::Key_Up:
    case Qt::Key_Down:
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_PageUp:
    case Qt::Key_PageDown:
    case Qt::Key_Home:
    case Qt::Key_End:
    case Qt::Key_Space:
        return true;
    default:
        return false;
    }
}

bool GameView::isKeyPressed(int key) const
{
    return m_pressedKeys.contains(key);
}

QSet<int> GameView::pressedKeys() const
{
    return m_pressedKeys;
}

void GameView::clearPressedKeys()
{
    m_pressedKeys.clear();
}

double GameView::currentFps() const
{
    return m_currentFps;
}

void GameView::keyPressEvent(QKeyEvent *event)
{
    if (!event->isAutoRepeat()) {
        m_pressedKeys.insert(event->key());
    }
    if (m_consumeNavKeys && isNavigationKey(event->key())) {
        event->accept();
        return;
    }
    QGraphicsView::keyPressEvent(event);
}

void GameView::keyReleaseEvent(QKeyEvent *event)
{
    if (!event->isAutoRepeat()) {
        m_pressedKeys.remove(event->key());
    }
    if (m_consumeNavKeys && isNavigationKey(event->key())) {
        event->accept();
        return;
    }
    QGraphicsView::keyReleaseEvent(event);
}

void GameView::focusOutEvent(QFocusEvent *event)
{
    m_pressedKeys.clear();
    QGraphicsView::focusOutEvent(event);
}

void GameView::paintEvent(QPaintEvent *event)
{
    QGraphicsView::paintEvent(event);
    ++m_fpsFrameCount;
    const qint64 elapsedMs = m_fpsTimer.elapsed();
    if (elapsedMs >= 500) {
        m_currentFps = static_cast<double>(m_fpsFrameCount) * 1000.0 / static_cast<double>(elapsedMs);
        m_fpsFrameCount = 0;
        m_fpsTimer.restart();
    }
}
