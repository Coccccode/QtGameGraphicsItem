#ifndef GAMEGRAPHICSITEM_H
#define GAMEGRAPHICSITEM_H

#include "gamegraphicsitem_global.h"

#include <QGraphicsPixmapItem>
#include <QGraphicsSceneMouseEvent>
#include <QList>
#include <QObject>
#include <QPixmap>
#include <QPointF>
#include <QPointer>
#include <QPropertyAnimation>
#include <QString>
#include <QTimer>
#include <QVector>

class GAMEGRAPHICSITEMSHARED_EXPORT GameGraphicsItem : public QObject, public QGraphicsPixmapItem
{
    Q_OBJECT
    Q_PROPERTY(QPointF pos READ pos WRITE setPos)
    Q_PROPERTY(qreal rotation READ rotation WRITE setRotation)
    Q_PROPERTY(qreal scale READ scale WRITE setScale)
    Q_PROPERTY(qreal opacity READ opacity WRITE setOpacity)

public:
    explicit GameGraphicsItem(QObject *parent = nullptr,
                              const QString &imgSrc = QString(),
                              bool isStatic = true,
                              int time = 50,
                              int imgCount = 0,
                              const QPointF &pos = QPointF(0.0, 0.0),
                              const QList<int> &list = {},
                              bool isStringNum = false);
    GameGraphicsItem(QObject *parent, const QString &imgSrc, const QPointF &pos);
    ~GameGraphicsItem() override = default;

    bool nextPhase();
    bool backPhase();
    void setPhase(const QList<int> &value);
    QList<int> getPhase() const;

    void start();
    void stop();
    void resetAnimation();

    QPropertyAnimation animation;

    QString getImgSrc() const;
    void setImgSrc(const QString &value);

    QString getSuffix() const;
    void setSuffix(const QString &value);

    int getAnimTime() const;
    void setAnimTime(int msec);

    bool getIsStringNum() const;
    void setIsStringNum(bool value);

    bool isStaticItem() const;
    bool isAnime() const;

    void setFrames(const QVector<QPixmap> &frames);
    void clearFrames();
    void preloadFrames() const;

    void moveStop();
    void moveStart();
    void movey(int intervalMs = 10);
    void moveTo(double x, double y, double startAngle = 0.0);
    void playAnime(int x, int y, int durationMs = 300);

public slots:
    void playAnimation();
    void afterCollide();
    void move();

signals:
    void SignalCollide();
    void collidedWith(GameGraphicsItem *other);
    void Clicked();
    void phaseEnd(int phaseIndex);

public:
    static int startIndex;

    void setIsLog(bool value);
    bool getIsLog() const;

    void log(int index);
    void log(const QString &message);

    void setIndex(int value);
    int getIndex() const;

    int getImgCount() const;
    void setImgCount(int value);

    int getPhaseIndex() const;
    void setPhaseIndex(int value);

    void SetPixmap();

    void setCollideItem(GameGraphicsItem *value);
    void addCollideItem(GameGraphicsItem *value);
    void removeCollideItem(GameGraphicsItem *value);
    void clearCollideItems();
    void setCollideInterval(int msec);
    int getCollideInterval() const;

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *ev) override;

protected:
    bool isStatic = true;
    bool isWeight = false;
    bool isLog = false;

    int animTime = 50;
    int imgCount = 0;
    int index = 0;
    int incremental = 1;
    double weight = 0.0;
    QString suffix = QStringLiteral(".png");
    QTimer *animTimer = nullptr;
    QTimer *moveTimer = nullptr;
    QTimer *collideTimer = nullptr;
    QString imgSrc;
    bool isStringNum = false;
    bool isStart = true;
    QList<int> phase;
    int phaseIndex = 0;
    QPointer<GameGraphicsItem> collideItem;

private:
    void initTimers();
    void checkCollisions();
    QString buildFramePath(int frameIndex) const;
    static QPixmap loadCachedPixmap(const QString &path);

    QList<QPointer<GameGraphicsItem>> m_collideItems;
    QVector<QPixmap> m_frames;
    int m_moveTick = 0;
    bool m_moveForward = true;
    int m_collideInterval = 25;
};

#endif // GAMEGRAPHICSITEM_H
