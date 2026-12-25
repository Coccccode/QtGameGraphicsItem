#ifndef GAMEGRAPHICSITEM_H
#define GAMEGRAPHICSITEM_H

#include "collider.h"
#include "gamecomponent.h"
#include "gamegraphicsitem_global.h"
#include "resourcemanager.h"

#include <QGraphicsPixmapItem>
#include <QGraphicsSceneMouseEvent>
#include <QList>
#include <QObject>
#include <QPainterPath>
#include <QPixmap>
#include <QPointF>
#include <QPointer>
#include <QPropertyAnimation>
#include <QRectF>
#include <QString>
#include <QTimer>
#include <QVector>

#include <cstdint>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

class GameScene;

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
    ~GameGraphicsItem() override;

    // Monotonically unique ID per entity instance (prevents pointer-address ABA in CollisionSystem).
    uint64_t entityId() const;

    // Entity lifecycle hooks (invoked by GameScene)
    virtual void onCreate();
    virtual void onUpdate(double dt);
    virtual void onDestroy();
    virtual void onCollisionEnter(GameGraphicsItem *other);
    virtual void onCollisionStay(GameGraphicsItem *other);
    virtual void onCollisionExit(GameGraphicsItem *other);

    void setEntityActive(bool active);
    bool isEntityActive() const;

    void setTag(const QString &tag);
    QString tag() const;

    GameScene *gameScene() const;

    // Lightweight component management (ECS-ready extension point)
    template<typename T, typename... Args>
    T *addComponent(Args &&...args)
    {
        static_assert(std::is_base_of<GameComponent, T>::value,
                      "T must derive from GameComponent");
        auto comp = std::make_unique<T>(std::forward<Args>(args)...);
        T *raw = comp.get();
        m_components.push_back(std::move(comp));
        raw->onAttach(this);
        return raw;
    }

    template<typename T>
    T *getComponent() const
    {
        static_assert(std::is_base_of<GameComponent, T>::value,
                      "T must derive from GameComponent");
        for (const auto &comp : m_components) {
            if (auto *casted = dynamic_cast<T *>(comp.get())) {
                return casted;
            }
        }
        return nullptr;
    }

    template<typename T>
    bool removeComponent()
    {
        static_assert(std::is_base_of<GameComponent, T>::value,
                      "T must derive from GameComponent");
        for (auto it = m_components.begin(); it != m_components.end(); ++it) {
            if (*it && dynamic_cast<T *>(it->get()) != nullptr) {
                (*it)->onDetach();
                if (m_updatingComponents) {
                    it->reset();
                    m_needsComponentCompact = true;
                } else {
                    m_components.erase(it);
                }
                return true;
            }
        }
        return false;
    }

    int componentCount() const;
    void clearComponents();

    // Decoupled Collider configuration
    void setCollider(const Collider &collider);
    void setCircleCollider(qreal radius, const QPointF &offset = QPointF(0.0, 0.0));
    void setRectCollider(const QRectF &rect);
    void setPolygonCollider(const QPolygonF &polygon);
    void clearCollider();
    Collider *collider();
    const Collider *collider() const;
    bool hasCollider() const;

    // Shared resource & hit-testing shape optimization
    void setSharedPixmap(const SharedPixmap &pixmap, const QString &shapeKey = QString());
    SharedPixmap sharedPixmap() const;
    void setSharedFrames(const QVector<SharedPixmap> &frames);
    void setOpaqueHitTesting(bool enabled, int alphaThreshold = 16);
    bool isOpaqueHitTestingEnabled() const;
    void setCustomShape(const QPainterPath &path);
    void clearCustomShape();
    void enableSpriteCache(bool enabled);

    QRectF boundingRect() const override;
    QPainterPath shape() const override;

    // Frame & phase animation API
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

    // Legacy standalone collision helper (uses fast Collider path when available)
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
    friend class GameScene;
    void setGameScene(GameScene *scene);

    QTimer *ensureAnimTimer();
    QTimer *ensureCollideTimer();
    void checkCollisions();
    bool intersectsTarget(const GameGraphicsItem *other) const;
    void refreshOpaqueShape(const QString &key, int frameIdx = -1);
    QString buildFramePath(int frameIndex) const;
    static SharedPixmap loadCachedPixmap(const QString &path);

    uint64_t m_entityId = 0;
    QPointer<GameScene> m_gameScene;
    bool m_entityActive = true;
    QString m_tag;

    std::vector<std::unique_ptr<GameComponent>> m_components;
    bool m_updatingComponents = false;
    bool m_needsComponentCompact = false;

    Collider m_collider;

    SharedPixmap m_currentSharedPixmap;
    QString m_currentShapeKey;
    QVector<SharedPixmap> m_sharedFrames;
    QVector<QPixmap> m_frames;
    QVector<SharedPainterPath> m_frameOpaqueShapes;

    bool m_opaqueHitTesting = false;
    int m_alphaThreshold = 16;
    SharedPainterPath m_cachedOpaqueShape;
    bool m_hasCustomShape = false;
    QPainterPath m_customShape;

    QList<QPointer<GameGraphicsItem>> m_collideItems;
    int m_moveTick = 0;
    bool m_moveForward = true;
    int m_collideInterval = 25;
};

#endif // GAMEGRAPHICSITEM_H
