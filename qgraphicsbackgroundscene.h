#ifndef QGRAPHICSBACKGROUNDSCENE_H
#define QGRAPHICSBACKGROUNDSCENE_H

#include "gamegraphicsitem_global.h"

#include <QGraphicsScene>
#include <QPainter>
#include <QPixmap>
#include <QString>

class GAMEGRAPHICSITEMSHARED_EXPORT QGraphicsBackgroundScene : public QGraphicsScene
{
    Q_OBJECT
public:
    explicit QGraphicsBackgroundScene(QObject *parent = nullptr);
    explicit QGraphicsBackgroundScene(const QString &path, QObject *parent = nullptr);
    ~QGraphicsBackgroundScene() override = default;

    void setBackgroundPath(const QString &path);
    QString backgroundPath() const;

    void setBackgroundPixmap(const QPixmap &pixmap);
    QPixmap backgroundPixmap() const;

    void setAspectRatioMode(Qt::AspectRatioMode mode);
    Qt::AspectRatioMode aspectRatioMode() const;

    void setSmoothTransform(bool enabled);
    bool smoothTransform() const;

protected:
    void drawBackground(QPainter *painter, const QRectF &rect) override;

private:
    QString path;
    QPixmap m_backgroundPixmap;
    Qt::AspectRatioMode m_aspectRatioMode = Qt::IgnoreAspectRatio;
    bool m_smoothTransform = true;
};

#endif // QGRAPHICSBACKGROUNDSCENE_H
