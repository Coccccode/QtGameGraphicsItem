#include "qgraphicsbackgroundscene.h"

#include <QGraphicsView>

QGraphicsBackgroundScene::QGraphicsBackgroundScene(QObject *parent)
    : QGraphicsScene(parent)
{
}

QGraphicsBackgroundScene::QGraphicsBackgroundScene(const QString &path, QObject *parent)
    : QGraphicsScene(parent)
{
    setBackgroundPath(path);
}

void QGraphicsBackgroundScene::setBackgroundPath(const QString &newPath)
{
    path = newPath;
    m_backgroundPixmap = path.isEmpty() ? QPixmap() : QPixmap(path);
    invalidate(QRectF(), QGraphicsScene::BackgroundLayer);
}

QString QGraphicsBackgroundScene::backgroundPath() const
{
    return path;
}

void QGraphicsBackgroundScene::setBackgroundPixmap(const QPixmap &pixmap)
{
    path.clear();
    m_backgroundPixmap = pixmap;
    invalidate(QRectF(), QGraphicsScene::BackgroundLayer);
}

QPixmap QGraphicsBackgroundScene::backgroundPixmap() const
{
    return m_backgroundPixmap;
}

void QGraphicsBackgroundScene::setAspectRatioMode(Qt::AspectRatioMode mode)
{
    if (m_aspectRatioMode == mode) {
        return;
    }
    m_aspectRatioMode = mode;
    invalidate(QRectF(), QGraphicsScene::BackgroundLayer);
}

Qt::AspectRatioMode QGraphicsBackgroundScene::aspectRatioMode() const
{
    return m_aspectRatioMode;
}

void QGraphicsBackgroundScene::setSmoothTransform(bool enabled)
{
    if (m_smoothTransform == enabled) {
        return;
    }
    m_smoothTransform = enabled;
    invalidate(QRectF(), QGraphicsScene::BackgroundLayer);
}

bool QGraphicsBackgroundScene::smoothTransform() const
{
    return m_smoothTransform;
}

void QGraphicsBackgroundScene::drawBackground(QPainter *painter, const QRectF &rect)
{
    if (m_backgroundPixmap.isNull()) {
        QGraphicsScene::drawBackground(painter, rect);
        return;
    }

    QRectF targetRect = rect;
    const auto viewList = views();
    if (!viewList.isEmpty()) {
        // Compute viewport bounds in scene coordinates to avoid ghosting when dragging items.
        QGraphicsView *pView = viewList.first();
        const QRect contentRect = pView->viewport()->contentsRect();
        targetRect = pView->mapToScene(contentRect).boundingRect();
    }

    painter->save();
    if (m_smoothTransform) {
        painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
    }

    if (m_aspectRatioMode == Qt::IgnoreAspectRatio) {
        painter->drawPixmap(targetRect, m_backgroundPixmap, QRectF(m_backgroundPixmap.rect()));
    } else {
        QSizeF scaledSize = QSizeF(m_backgroundPixmap.size());
        scaledSize.scale(targetRect.size(), m_aspectRatioMode);
        QRectF drawRect(QPointF(0.0, 0.0), scaledSize);
        drawRect.moveCenter(targetRect.center());
        painter->drawPixmap(drawRect, m_backgroundPixmap, QRectF(m_backgroundPixmap.rect()));
    }
    painter->restore();
}
