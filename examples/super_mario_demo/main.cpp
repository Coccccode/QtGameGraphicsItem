#include "collider.h"
#include "gamecomponent.h"
#include "gamegraphicsitem.h"
#include "gamepath.h"
#include "gamescene.h"
#include "gameview.h"
#include "mathcustom.h"
#include "objectpool.h"
#include "resourcemanager.h"
#include "timetool.h"

#include <QApplication>
#include <QFont>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QPainter>
#include <QPixmap>
#include <QTransform>

#include <cmath>
#include <cstdint>
#include <functional>

namespace {

constexpr int kViewWidth = 960;
constexpr int kViewHeight = 560;
constexpr int kWorldWidth = 3200;
constexpr int kWorldHeight = 560;
constexpr int kTileSize = 40;
constexpr qreal kGroundY = 480.0;
constexpr qreal kGravity = 1650.0;

// Collision layer bitmasks (demonstrating decoupled layered collision filtering)
enum CollisionLayer : uint32_t
{
    LayerPlayer   = 1u << 0,
    LayerSolid    = 1u << 1,
    LayerEnemy    = 1u << 2,
    LayerCoin     = 1u << 3,
    LayerFireball = 1u << 4,
    LayerGoal     = 1u << 5,
    LayerQuestion = 1u << 6
};

// ============================================================================
// Procedural Retro Pixel-Art Assets registered into ResourceManager
// ============================================================================
void registerMarioAssets()
{
    auto &rm = ResourceManager::instance();

    auto makeMarioFrame = [](int legStep, bool jumping) {
        QPixmap pm(32, 36);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setPen(Qt::NoPen);

        // Red cap & brim
        p.setBrush(QColor(225, 38, 38));
        p.drawRect(6, 2, 18, 6);
        p.drawRect(4, 6, 24, 4);

        // Face & hair
        p.setBrush(QColor(255, 206, 150));
        p.drawRect(6, 10, 18, 9);
        p.setBrush(QColor(95, 52, 24));
        p.drawRect(5, 10, 5, 5);   // sideburn
        p.drawRect(19, 11, 3, 3);  // eye
        p.drawRect(16, 15, 9, 3);  // mustache

        // Red shirt & arms
        p.setBrush(QColor(225, 38, 38));
        p.drawRect(4, 19, 24, 8);
        if (jumping) {
            p.drawRect(24, 10, 5, 10); // raised jumping fist
            p.setBrush(QColor(255, 206, 150));
            p.drawRect(24, 8, 5, 4);
        }

        // Blue overalls & yellow buttons
        p.setBrush(QColor(34, 84, 214));
        p.drawRect(8, 19, 16, 11);
        p.setBrush(QColor(255, 224, 64));
        p.drawRect(10, 22, 3, 3);
        p.drawRect(19, 22, 3, 3);

        // Boots (animated walk / jump)
        p.setBrush(QColor(112, 58, 22));
        if (jumping) {
            p.drawRect(4, 29, 9, 6);
            p.drawRect(19, 27, 9, 6);
        } else if (legStep == 1) {
            p.drawRect(3, 30, 10, 6);
            p.drawRect(19, 30, 10, 6);
        } else if (legStep == 2) {
            p.drawRect(8, 30, 9, 6);
            p.drawRect(15, 30, 9, 6);
        } else {
            p.drawRect(6, 30, 9, 6);
            p.drawRect(17, 30, 9, 6);
        }
        return pm;
    };

    const QPixmap idleR = makeMarioFrame(0, false);
    const QPixmap run1R = makeMarioFrame(1, false);
    const QPixmap run2R = makeMarioFrame(2, false);
    const QPixmap jumpR = makeMarioFrame(0, true);
    const QTransform flipH = QTransform::fromScale(-1.0, 1.0);

    rm.registerPixmap(QStringLiteral("mario_idle_r"), idleR);
    rm.registerPixmap(QStringLiteral("mario_run1_r"), run1R);
    rm.registerPixmap(QStringLiteral("mario_run2_r"), run2R);
    rm.registerPixmap(QStringLiteral("mario_jump_r"), jumpR);
    rm.registerPixmap(QStringLiteral("mario_idle_l"), idleR.transformed(flipH));
    rm.registerPixmap(QStringLiteral("mario_run1_l"), run1R.transformed(flipH));
    rm.registerPixmap(QStringLiteral("mario_run2_l"), run2R.transformed(flipH));
    rm.registerPixmap(QStringLiteral("mario_jump_l"), jumpR.transformed(flipH));

    // Ground tile (40x40)
    {
        QPixmap pm(kTileSize, kTileSize);
        QPainter p(&pm);
        p.fillRect(pm.rect(), QColor(168, 92, 42));
        p.fillRect(0, 0, kTileSize, 10, QColor(58, 178, 62));
        p.fillRect(0, 8, kTileSize, 4, QColor(42, 136, 46));
        p.setPen(QColor(118, 60, 24));
        p.drawRect(0, 12, kTileSize - 1, kTileSize - 13);
        p.drawLine(0, 26, kTileSize, 26);
        p.drawLine(20, 12, 20, 26);
        p.drawLine(10, 26, 10, kTileSize);
        p.drawLine(30, 26, 30, kTileSize);
        rm.registerPixmap(QStringLiteral("tile_ground"), pm);
    }

    // Brick block (40x40)
    {
        QPixmap pm(kTileSize, kTileSize);
        QPainter p(&pm);
        p.fillRect(pm.rect(), QColor(194, 86, 44));
        p.setPen(QColor(92, 34, 14));
        p.drawRect(0, 0, kTileSize - 1, kTileSize - 1);
        p.drawLine(0, 13, kTileSize, 13);
        p.drawLine(0, 27, kTileSize, 27);
        p.drawLine(20, 0, 20, 13);
        p.drawLine(10, 13, 10, 27);
        p.drawLine(30, 13, 30, 27);
        p.drawLine(20, 27, 20, kTileSize);
        rm.registerPixmap(QStringLiteral("tile_brick"), pm);
    }

    // Question block '?' (40x40)
    {
        QPixmap pm(kTileSize, kTileSize);
        QPainter p(&pm);
        p.fillRect(pm.rect(), QColor(246, 184, 34));
        p.setPen(QPen(QColor(148, 86, 12), 2));
        p.drawRect(1, 1, kTileSize - 2, kTileSize - 2);
        p.setBrush(QColor(148, 86, 12));
        p.drawRect(5, 5, 3, 3);
        p.drawRect(kTileSize - 8, 5, 3, 3);
        p.drawRect(5, kTileSize - 8, 3, 3);
        p.drawRect(kTileSize - 8, kTileSize - 8, 3, 3);
        QFont f(QStringLiteral("Monospace"), 18, QFont::Bold);
        p.setFont(f);
        p.setPen(QColor(255, 252, 232));
        p.drawText(pm.rect(), Qt::AlignCenter, QStringLiteral("?"));
        rm.registerPixmap(QStringLiteral("tile_question"), pm);
    }

    // Used question block (40x40)
    {
        QPixmap pm(kTileSize, kTileSize);
        QPainter p(&pm);
        p.fillRect(pm.rect(), QColor(146, 114, 78));
        p.setPen(QPen(QColor(86, 64, 42), 2));
        p.drawRect(1, 1, kTileSize - 2, kTileSize - 2);
        rm.registerPixmap(QStringLiteral("tile_used"), pm);
    }

    // Warp pipe (64x80)
    {
        QPixmap pm(64, 80);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        // Lip
        p.setBrush(QColor(34, 178, 54));
        p.setPen(QPen(QColor(18, 92, 28), 2));
        p.drawRect(1, 1, 62, 22);
        p.fillRect(8, 3, 10, 18, QColor(112, 236, 116));
        // Body
        p.setBrush(QColor(28, 158, 48));
        p.drawRect(7, 23, 50, 56);
        p.fillRect(13, 25, 9, 52, QColor(100, 224, 106));
        rm.registerPixmap(QStringLiteral("tile_pipe"), pm);
    }

    // Moving platform (120x20)
    {
        QPixmap pm(120, 20);
        QPainter p(&pm);
        p.fillRect(pm.rect(), QColor(232, 134, 46));
        p.setPen(QPen(QColor(122, 54, 16), 2));
        p.drawRect(1, 1, 118, 18);
        for (int x = 16; x < 116; x += 24) {
            p.fillRect(x, 6, 8, 8, QColor(255, 226, 134));
        }
        rm.registerPixmap(QStringLiteral("moving_platform"), pm);
    }

    // Goomba frames (32x32)
    auto makeGoomba = [](bool leftFoot) {
        QPixmap pm(32, 32);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setPen(Qt::NoPen);
        // Cap
        p.setBrush(QColor(152, 76, 30));
        p.drawRoundedRect(2, 2, 28, 18, 10, 10);
        // Stem
        p.setBrush(QColor(242, 202, 148));
        p.drawRect(8, 18, 16, 8);
        // Angry eyes
        p.setBrush(Qt::white);
        p.drawRect(8, 10, 5, 6);
        p.drawRect(19, 10, 5, 6);
        p.setBrush(Qt::black);
        p.drawRect(10, 12, 3, 4);
        p.drawRect(19, 12, 3, 4);
        p.drawLine(7, 9, 13, 12);
        p.drawLine(25, 9, 19, 12);
        // Feet
        p.setBrush(QColor(68, 34, 14));
        if (leftFoot) {
            p.drawRoundedRect(3, 25, 11, 6, 3, 3);
            p.drawRoundedRect(17, 26, 11, 5, 3, 3);
        } else {
            p.drawRoundedRect(4, 26, 11, 5, 3, 3);
            p.drawRoundedRect(18, 25, 11, 6, 3, 3);
        }
        return pm;
    };
    rm.registerPixmap(QStringLiteral("goomba_1"), makeGoomba(true));
    rm.registerPixmap(QStringLiteral("goomba_2"), makeGoomba(false));

    // Spinning coin frames (24x24)
    const int coinWidths[4] = {18, 12, 6, 12};
    for (int i = 0; i < 4; ++i) {
        QPixmap pm(24, 24);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        const int w = coinWidths[i];
        const int x = (24 - w) / 2;
        p.setBrush(QColor(255, 212, 38));
        p.setPen(QPen(QColor(196, 126, 12), 2));
        p.drawEllipse(x, 2, w, 20);
        if (w >= 12) {
            p.fillRect(11, 6, 2, 12, QColor(255, 248, 178));
        }
        rm.registerPixmap(QStringLiteral("coin_%1").arg(i), pm);
    }

    // Fireball (16x16)
    {
        QPixmap pm(16, 16);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 88, 20));
        p.drawEllipse(1, 1, 14, 14);
        p.setBrush(QColor(255, 232, 74));
        p.drawEllipse(4, 4, 8, 8);
        rm.registerPixmap(QStringLiteral("fireball"), pm);
    }

    // Goal flagpole (40x240)
    {
        QPixmap pm(40, 240);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setPen(Qt::NoPen);
        // Pole
        p.setBrush(QColor(232, 236, 242));
        p.drawRect(18, 14, 5, 226);
        // Golden finial ball
        p.setBrush(QColor(255, 212, 38));
        p.drawEllipse(13, 4, 15, 15);
        // Red flag triangle
        p.setBrush(QColor(225, 42, 42));
        QPolygon flag;
        flag << QPoint(23, 22) << QPoint(39, 36) << QPoint(23, 50);
        p.drawPolygon(flag);
        rm.registerPixmap(QStringLiteral("flagpole"), pm);
    }

    // Scrolling sky + clouds + hills background
    {
        QPixmap bg(kViewWidth, kViewHeight);
        QPainter p(&bg);
        QLinearGradient sky(0, 0, 0, kViewHeight);
        sky.setColorAt(0.0, QColor(92, 168, 255));
        sky.setColorAt(1.0, QColor(174, 222, 255));
        p.fillRect(bg.rect(), sky);

        // Clouds
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 230));
        auto drawCloud = [&p](int x, int y, int s) {
            p.drawEllipse(x, y, s * 2, s);
            p.drawEllipse(x + s / 2, y - s / 2, s * 2, s);
            p.drawEllipse(x + s, y, s * 2, s);
        };
        drawCloud(80, 75, 28);
        drawCloud(360, 55, 34);
        drawCloud(680, 90, 26);

        // Distant hills
        p.setBrush(QColor(96, 198, 108));
        p.drawEllipse(-60, 380, 320, 220);
        p.drawEllipse(280, 410, 280, 180);
        p.drawEllipse(620, 370, 380, 240);
        rm.registerPixmap(QStringLiteral("sky_bg"), bg);
    }
}

// ============================================================================
// Reusable GameComponents (demonstrating ECS-ready composition)
// ============================================================================
class BobbingComponent : public GameComponent
{
public:
    BobbingComponent(qreal baseY, qreal amplitude = 5.0, qreal speed = 4.0)
        : m_baseY(baseY), m_amplitude(amplitude), m_speed(speed)
    {
    }

    void onUpdate(double dt) override
    {
        if (!m_owner) {
            return;
        }
        m_elapsed += dt;
        m_owner->setY(m_baseY + std::sin(m_elapsed * m_speed) * m_amplitude);
    }

private:
    qreal m_baseY;
    qreal m_amplitude;
    qreal m_speed;
    double m_elapsed = 0.0;
};

class WaypointPlatformComponent : public GameComponent
{
public:
    WaypointPlatformComponent(const QPointF &start, const QPointF &end, qreal speed)
        : m_start(start), m_end(end), m_speed(speed)
    {
        m_path.setWaypoints({start, end});
    }

    void onUpdate(double dt) override
    {
        if (!m_owner) {
            return;
        }
        const QPointF prev = m_owner->pos();
        const QPointF next = m_path.advance(m_speed * dt);
        m_delta = next - prev;
        m_owner->setPos(next);

        const QPointF target = m_forward ? m_end : m_start;
        if (MathCustom::distance(next, target) < 1.0) {
            m_forward = !m_forward;
            m_path.setWaypoints(m_forward ? QVector<QPointF>{m_start, m_end}
                                          : QVector<QPointF>{m_end, m_start});
        }
    }

    QPointF lastDelta() const { return m_delta; }

private:
    QPointF m_start;
    QPointF m_end;
    qreal m_speed;
    bool m_forward = true;
    GamePath m_path;
    QPointF m_delta;
};

// ============================================================================
// Entities
// ============================================================================
class BlockItem : public GameGraphicsItem
{
public:
    enum class Kind { Ground, Brick, Question, Pipe, MovingPlatform };

    BlockItem(Kind kind, const QString &texKey, const QPointF &pos)
        : m_kind(kind)
    {
        setPos(pos);
        auto pix = ResourceManager::instance().pixmap(texKey);
        setSharedPixmap(pix);
        setRectCollider(QRectF(0, 0, pix->width(), pix->height()));
        collider()->setLayer(kind == Kind::Question ? (LayerSolid | LayerQuestion) : LayerSolid);
        collider()->setMask(LayerPlayer | LayerEnemy | LayerFireball);
        setTag(kind == Kind::Question ? QStringLiteral("question") : QStringLiteral("solid"));
    }

    Kind kind() const { return m_kind; }
    bool isUsed() const { return m_used; }

    bool hitFromBelow()
    {
        if (m_kind != Kind::Question || m_used) {
            return false;
        }
        m_used = true;
        setSharedPixmap(ResourceManager::instance().pixmap(QStringLiteral("tile_used")));
        // Small bump animation using built-in Q_PROPERTY("pos")
        const QPointF base = pos();
        playAnime(static_cast<int>(base.x()), static_cast<int>(base.y() - 10), 80);
        QTimer::singleShot(90, this, [this, base]() {
            playAnime(static_cast<int>(base.x()), static_cast<int>(base.y()), 90);
        });
        return true;
    }

private:
    Kind m_kind;
    bool m_used = false;
};

class CoinItem : public GameGraphicsItem
{
public:
    explicit CoinItem(const QPointF &pos)
    {
        auto &rm = ResourceManager::instance();
        QVector<SharedPixmap> frames;
        for (int i = 0; i < 4; ++i) {
            frames.append(rm.pixmap(QStringLiteral("coin_%1").arg(i)));
        }
        setSharedFrames(frames);
        setAnimTime(110);
        setPos(pos);
        setCircleCollider(11.0, QPointF(12.0, 12.0));
        collider()->setLayer(LayerCoin);
        collider()->setMask(LayerPlayer);
        collider()->setTrigger(true);
        setTag(QStringLiteral("coin"));
        addComponent<BobbingComponent>(pos.y(), 4.5, 5.0);
        start();
    }
};

class GoombaItem : public GameGraphicsItem
{
public:
    GoombaItem(const QPointF &pos, qreal minX, qreal maxX, qreal speed = 85.0)
        : m_minX(minX), m_maxX(maxX), m_vx(-std::abs(speed))
    {
        auto &rm = ResourceManager::instance();
        setSharedFrames({rm.pixmap(QStringLiteral("goomba_1")),
                         rm.pixmap(QStringLiteral("goomba_2"))});
        setAnimTime(180);
        setPos(pos);
        setRectCollider(QRectF(2, 2, 28, 28));
        collider()->setLayer(LayerEnemy);
        collider()->setMask(LayerPlayer | LayerFireball);
        setTag(QStringLiteral("enemy"));
        start();
    }

    void onUpdate(double dt) override
    {
        GameGraphicsItem::onUpdate(dt);
        qreal nx = x() + m_vx * dt;
        if (nx <= m_minX) {
            nx = m_minX;
            m_vx = std::abs(m_vx);
        } else if (nx >= m_maxX) {
            nx = m_maxX;
            m_vx = -std::abs(m_vx);
        }
        setX(nx);
    }

private:
    qreal m_minX;
    qreal m_maxX;
    qreal m_vx;
};

class FireballItem : public GameGraphicsItem
{
public:
    FireballItem()
    {
        setSharedPixmap(ResourceManager::instance().pixmap(QStringLiteral("fireball")));
        setCircleCollider(7.5, QPointF(8.0, 8.0));
        collider()->setLayer(LayerFireball);
        collider()->setMask(LayerEnemy | LayerSolid);
        setTag(QStringLiteral("fireball"));
        setVisible(false);
        setEntityActive(false);
    }

    void launch(const QPointF &startPos, bool facingRight, std::function<void(FireballItem *)> onExpire)
    {
        m_vx = facingRight ? 460.0 : -460.0;
        m_vy = -120.0;
        m_life = 2.0;
        m_onExpire = std::move(onExpire);
        setPos(startPos);
        setVisible(true);
        setEntityActive(true);
    }

    void bounce()
    {
        m_vy = -310.0;
    }

    void expire()
    {
        if (!isEntityActive()) {
            return;
        }
        setVisible(false);
        setEntityActive(false);
        if (m_onExpire) {
            m_onExpire(this);
        }
    }

    void onUpdate(double dt) override
    {
        m_life -= dt;
        if (m_life <= 0.0 || y() > kWorldHeight + 40.0) {
            expire();
            return;
        }
        m_vy += kGravity * 0.75 * dt;
        moveBy(m_vx * dt, m_vy * dt);
        setRotation(rotation() + 540.0 * dt);
    }

    qreal velocityY() const { return m_vy; }

private:
    qreal m_vx = 0.0;
    qreal m_vy = 0.0;
    double m_life = 0.0;
    std::function<void(FireballItem *)> m_onExpire;
};

class MarioPlayer : public GameGraphicsItem
{
public:
    explicit MarioPlayer(const QPointF &spawnPos)
        : m_spawnPos(spawnPos)
    {
        setSharedPixmap(ResourceManager::instance().pixmap(QStringLiteral("mario_idle_r")));
        setPos(spawnPos);
        setRectCollider(QRectF(4, 2, 24, 34));
        collider()->setLayer(LayerPlayer);
        collider()->setMask(LayerSolid | LayerQuestion | LayerEnemy | LayerCoin | LayerGoal);
        setTag(QStringLiteral("player"));
        setZValue(10);
    }

    void reset()
    {
        setPos(m_spawnPos);
        m_vx = 0.0;
        m_vy = 0.0;
        m_onGround = false;
        m_facingRight = true;
        m_coyoteTimer = 0.0;
        m_fireCooldown = 0.0;
        m_invincibleTimer = 0.0;
        setOpacity(1.0);
    }

    qreal vx() const { return m_vx; }
    qreal vy() const { return m_vy; }
    void setVx(qreal v) { m_vx = v; }
    void setVy(qreal v) { m_vy = v; }
    bool isOnGround() const { return m_onGround; }
    void setOnGround(bool onGround) { m_onGround = onGround; }
    bool isFacingRight() const { return m_facingRight; }

    bool canShootFireball() const { return m_fireCooldown <= 0.0; }
    void triggerFireCooldown() { m_fireCooldown = 0.32; }

    bool isInvincible() const { return m_invincibleTimer > 0.0; }
    void startInvincibility(double sec = 1.4) { m_invincibleTimer = sec; }

    void updateInputAndPhysics(double dt, GameView *view)
    {
        if (m_fireCooldown > 0.0) {
            m_fireCooldown -= dt;
        }
        if (m_invincibleTimer > 0.0) {
            m_invincibleTimer -= dt;
            setOpacity(static_cast<int>(m_invincibleTimer * 16.0) % 2 == 0 ? 0.45 : 1.0);
        } else {
            setOpacity(1.0);
        }

        const bool left = view && (view->isKeyPressed(Qt::Key_A) || view->isKeyPressed(Qt::Key_Left));
        const bool right = view && (view->isKeyPressed(Qt::Key_D) || view->isKeyPressed(Qt::Key_Right));
        const bool jump = view && (view->isKeyPressed(Qt::Key_W)
                                   || view->isKeyPressed(Qt::Key_Up)
                                   || view->isKeyPressed(Qt::Key_Space));

        constexpr qreal maxSpeed = 275.0;
        constexpr qreal accel = 1800.0;
        constexpr qreal friction = 2100.0;

        if (left && !right) {
            m_vx = std::max(-maxSpeed, m_vx - accel * dt);
            m_facingRight = false;
        } else if (right && !left) {
            m_vx = std::min(maxSpeed, m_vx + accel * dt);
            m_facingRight = true;
        } else {
            if (std::abs(m_vx) <= friction * dt) {
                m_vx = 0.0;
            } else {
                m_vx -= (m_vx > 0.0 ? 1.0 : -1.0) * friction * dt;
            }
        }

        if (m_onGround) {
            m_coyoteTimer = 0.10;
        } else if (m_coyoteTimer > 0.0) {
            m_coyoteTimer -= dt;
        }

        if (jump && m_coyoteTimer > 0.0) {
            m_vy = -610.0;
            m_onGround = false;
            m_coyoteTimer = 0.0;
        }

        // Variable jump height: release jump early for shorter hop
        if (!jump && m_vy < -240.0) {
            m_vy += kGravity * 0.85 * dt;
        }

        m_vy = std::min<qreal>(m_vy + kGravity * dt, 900.0);

        updateSpriteAnimation(dt);
    }

private:
    void updateSpriteAnimation(double dt)
    {
        auto &rm = ResourceManager::instance();
        const QString dir = m_facingRight ? QStringLiteral("r") : QStringLiteral("l");
        if (!m_onGround) {
            setSharedPixmap(rm.pixmap(QStringLiteral("mario_jump_") + dir));
            return;
        }
        if (std::abs(m_vx) > 20.0) {
            m_animTimer += dt;
            const int frame = (static_cast<int>(m_animTimer * 10.0) % 2) + 1;
            setSharedPixmap(rm.pixmap(QStringLiteral("mario_run%1_%2").arg(frame).arg(dir)));
        } else {
            m_animTimer = 0.0;
            setSharedPixmap(rm.pixmap(QStringLiteral("mario_idle_") + dir));
        }
    }

    QPointF m_spawnPos;
    qreal m_vx = 0.0;
    qreal m_vy = 0.0;
    bool m_onGround = false;
    bool m_facingRight = true;
    double m_coyoteTimer = 0.0;
    double m_animTimer = 0.0;
    double m_fireCooldown = 0.0;
    double m_invincibleTimer = 0.0;
};

// ============================================================================
// SuperMarioScene: GameScene subclass orchestrating level, physics, pool & HUD
// ============================================================================
class SuperMarioScene : public GameScene
{
    Q_OBJECT
public:
    explicit SuperMarioScene(GameView *view, QObject *parent = nullptr)
        : GameScene(parent)
        , m_view(view)
        , m_levelTimer(new TimeTool(this))
        , m_fireballPool(
              [this]() {
                  auto *fb = new FireballItem();
                  spawnItem(fb);
                  return fb;
              },
              nullptr,
              [](FireballItem *fb) {
                  fb->setVisible(false);
                  fb->setEntityActive(false);
              },
              16)
    {
        setSceneRect(0, 0, kWorldWidth, kWorldHeight);
        setBackgroundPixmap(*ResourceManager::instance().pixmap(QStringLiteral("sky_bg")));
        setDynamicSceneOptimization(true); // NoIndex for fast moving entities
        setMaxDeltaTime(0.033);

        connect(m_levelTimer, &TimeTool::timeEnd, this, [this]() {
            if (!m_won && !m_gameOver) {
                m_gameOver = true;
            }
        });

        collisionSystem().setOnCollisionEnter([this](GameGraphicsItem *a, GameGraphicsItem *b) {
            handleCollisionPair(a, b);
        });

        buildLevel();
    }

    void restartGame()
    {
        m_score = 0;
        m_coins = 0;
        m_lives = 3;
        m_won = false;
        m_gameOver = false;
        setPaused(false);
        m_fireballPool.releaseAll();

        const auto allEntities = entities();
        for (GameGraphicsItem *item : allEntities) {
            const bool isPooledFireball = (item && item->tag() == QStringLiteral("fireball"));
            destroyItem(item, !isPooledFireball);
        }
        collisionSystem().clear();

        m_solids.clear();
        m_movingPlatforms.clear();
        m_player = nullptr;
        m_fireballPool.clear();
        buildLevel();
    }

protected:
    void onBeforeUpdate(double dt) override
    {
        const bool rPressed = m_view && m_view->isKeyPressed(Qt::Key_R);
        if (rPressed && !m_restartHeld) {
            m_restartHeld = true;
            QTimer::singleShot(0, this, &SuperMarioScene::restartGame);
            return;
        }
        if (!rPressed) {
            m_restartHeld = false;
        }
        if (m_won || m_gameOver || !m_player) {
            return;
        }

        // Handle fireball shooting via ObjectPool<FireballItem>
        if ((m_view->isKeyPressed(Qt::Key_J) || m_view->isKeyPressed(Qt::Key_F))
            && m_player->canShootFireball()) {
            if (auto *fb = m_fireballPool.acquire()) {
                const QPointF muzzle = m_player->pos()
                    + QPointF(m_player->isFacingRight() ? 26.0 : -10.0, 12.0);
                fb->launch(muzzle, m_player->isFacingRight(), [this](FireballItem *expired) {
                    m_fireballPool.release(expired);
                });
                m_player->triggerFireCooldown();
            }
        }

        m_player->updateInputAndPhysics(dt, m_view);
    }

    void onAfterUpdate(double dt) override
    {
        if (m_won || m_gameOver || !m_player) {
            return;
        }

        // Carry player smoothly if standing on a moving platform
        for (BlockItem *plat : m_movingPlatforms) {
            auto *comp = plat->getComponent<WaypointPlatformComponent>();
            if (!comp) {
                continue;
            }
            const QRectF pRect = m_player->collider()->worldBounds();
            const QRectF platRect = plat->collider()->worldBounds();
            const bool standingOn = std::abs(pRect.bottom() - platRect.top()) <= 4.0
                && pRect.right() > platRect.left() + 2.0
                && pRect.left() < platRect.right() - 2.0
                && m_player->vy() >= 0.0;
            if (standingOn) {
                m_player->moveBy(comp->lastDelta().x(), comp->lastDelta().y());
            }
        }

        // Axis-separated AABB movement & solid resolution for Mario
        resolvePlayerMovement(dt);

        // Pit hazard check
        if (m_player->y() > kWorldHeight + 30.0) {
            damageOrRespawnPlayer(true);
        }

        // Smooth camera follow clamped to world bounds
        if (m_view) {
            const qreal targetCenterX = MathCustom::clamp(
                m_player->x() + 120.0,
                static_cast<qreal>(kViewWidth) * 0.5,
                static_cast<qreal>(kWorldWidth) - static_cast<qreal>(kViewWidth) * 0.5);
            m_view->centerOn(targetCenterX, kViewHeight * 0.5);
        }
    }

    void drawForeground(QPainter *painter, const QRectF &rect) override
    {
        Q_UNUSED(rect);
        if (!m_view) {
            return;
        }
        painter->save();
        painter->resetTransform();

        // Semi-transparent top HUD bar
        painter->fillRect(0, 0, m_view->viewport()->width(), 44, QColor(15, 23, 42, 165));
        painter->setPen(Qt::white);
        painter->setFont(QFont(QStringLiteral("Monospace"), 12, QFont::Bold));

        const QString hud = QStringLiteral("MARIO   SCORE: %1   COINS: %2   LIVES: %3   TIME: %4   FPS: %5   POOL: %6/%7")
            .arg(m_score, 5, 10, QLatin1Char('0'))
            .arg(m_coins, 2, 10, QLatin1Char('0'))
            .arg(m_lives)
            .arg(TimeTool::secToTime(m_levelTimer->getTime()))
            .arg(static_cast<int>(m_view->currentFps()))
            .arg(m_fireballPool.activeCount())
            .arg(m_fireballPool.totalCount());
        painter->drawText(16, 28, hud);

        // Bottom controls hint
        painter->setFont(QFont(QStringLiteral("Sans"), 10));
        painter->setPen(QColor(255, 255, 255, 210));
        painter->drawText(16, m_view->viewport()->height() - 12,
                          QStringLiteral("Move: A/D or Arrows | Jump: Space/W/Up | Fireball: J/F | Restart: R"));

        if (m_won || m_gameOver) {
            const QRect vp = m_view->viewport()->rect();
            painter->fillRect(vp, QColor(0, 0, 0, 140));
            painter->setFont(QFont(QStringLiteral("Monospace"), 28, QFont::Bold));
            painter->setPen(m_won ? QColor(255, 224, 72) : QColor(255, 92, 92));
            painter->drawText(vp.adjusted(0, -40, 0, -40), Qt::AlignCenter,
                              m_won ? QStringLiteral("COURSE CLEAR!") : QStringLiteral("GAME OVER"));
            painter->setFont(QFont(QStringLiteral("Monospace"), 14, QFont::Bold));
            painter->setPen(Qt::white);
            painter->drawText(vp.adjusted(0, 20, 0, 20), Qt::AlignCenter,
                              QStringLiteral("Final Score: %1   |   Press R to Play Again").arg(m_score));
        }

        painter->restore();
    }

private:
    void addSolid(BlockItem::Kind kind, const QString &texKey, const QPointF &pos)
    {
        auto *b = new BlockItem(kind, texKey, pos);
        spawnItem(b);
        m_solids.append(b);
        if (kind == BlockItem::Kind::MovingPlatform) {
            m_movingPlatforms.append(b);
        }
    }

    void buildLevel()
    {
        // Ground tiles with two jumpable pits
        for (int x = 0; x < kWorldWidth; x += kTileSize) {
            if ((x >= 880 && x < 1000) || (x >= 1840 && x < 2000)) {
                continue; // pit gap
            }
            addSolid(BlockItem::Kind::Ground, QStringLiteral("tile_ground"), QPointF(x, kGroundY));
            addSolid(BlockItem::Kind::Ground, QStringLiteral("tile_ground"), QPointF(x, kGroundY + kTileSize));
        }

        // First brick + question block cluster
        addSolid(BlockItem::Kind::Question, QStringLiteral("tile_question"), QPointF(260, 340));
        addSolid(BlockItem::Kind::Brick, QStringLiteral("tile_brick"), QPointF(380, 340));
        addSolid(BlockItem::Kind::Question, QStringLiteral("tile_question"), QPointF(420, 340));
        addSolid(BlockItem::Kind::Brick, QStringLiteral("tile_brick"), QPointF(460, 340));
        addSolid(BlockItem::Kind::Question, QStringLiteral("tile_question"), QPointF(500, 340));
        addSolid(BlockItem::Kind::Question, QStringLiteral("tile_question"), QPointF(460, 210));

        // Warp pipes
        addSolid(BlockItem::Kind::Pipe, QStringLiteral("tile_pipe"), QPointF(680, kGroundY - 80));
        addSolid(BlockItem::Kind::Pipe, QStringLiteral("tile_pipe"), QPointF(1320, kGroundY - 80));
        addSolid(BlockItem::Kind::Pipe, QStringLiteral("tile_pipe"), QPointF(2360, kGroundY - 80));

        // Mid-air brick steps & question blocks
        for (int i = 0; i < 4; ++i) {
            addSolid(BlockItem::Kind::Brick, QStringLiteral("tile_brick"), QPointF(1080 + i * kTileSize, 340));
        }
        addSolid(BlockItem::Kind::Question, QStringLiteral("tile_question"), QPointF(1160, 210));
        addSolid(BlockItem::Kind::Brick, QStringLiteral("tile_brick"), QPointF(1520, 350));
        addSolid(BlockItem::Kind::Question, QStringLiteral("tile_question"), QPointF(1560, 350));
        addSolid(BlockItem::Kind::Brick, QStringLiteral("tile_brick"), QPointF(1600, 350));

        // Moving platform across the second pit (using GamePath WaypointPlatformComponent!)
        {
            auto *plat = new BlockItem(BlockItem::Kind::MovingPlatform,
                                       QStringLiteral("moving_platform"),
                                       QPointF(1820, 380));
            plat->addComponent<WaypointPlatformComponent>(QPointF(1810, 380), QPointF(1950, 290), 95.0);
            spawnItem(plat);
            m_solids.append(plat);
            m_movingPlatforms.append(plat);
        }

        // End staircase before the flagpole
        for (int step = 0; step < 5; ++step) {
            for (int row = 0; row <= step; ++row) {
                addSolid(BlockItem::Kind::Brick,
                         QStringLiteral("tile_brick"),
                         QPointF(2580 + step * kTileSize, kGroundY - (row + 1) * kTileSize));
            }
        }

        // Collectible floating coins
        const QVector<QPointF> coinPositions = {
            {268, 280}, {428, 280}, {468, 150}, {700, 340},
            {915, 360}, {955, 340}, {1120, 280}, {1160, 280},
            {1568, 290}, {1880, 240}, {2140, 390}, {2180, 390}, {2220, 390}
        };
        for (const QPointF &cp : coinPositions) {
            spawnItem(new CoinItem(cp));
        }

        // Patrolling Goombas
        spawnItem(new GoombaItem(QPointF(520, kGroundY - 32), 260, 640, 80.0));
        spawnItem(new GoombaItem(QPointF(1140, kGroundY - 32), 1020, 1280, 95.0));
        spawnItem(new GoombaItem(QPointF(1640, kGroundY - 32), 1410, 1800, 105.0));
        spawnItem(new GoombaItem(QPointF(2200, kGroundY - 32), 2020, 2320, 90.0));
        spawnItem(new GoombaItem(QPointF(1180, 340 - 32), 1080, 1205, 70.0));

        // Goal flagpole
        auto *flag = new GameGraphicsItem();
        flag->setSharedPixmap(ResourceManager::instance().pixmap(QStringLiteral("flagpole")));
        flag->setPos(2920, kGroundY - 240);
        flag->setRectCollider(QRectF(14, 0, 16, 240));
        flag->collider()->setLayer(LayerGoal);
        flag->collider()->setMask(LayerPlayer);
        flag->collider()->setTrigger(true);
        flag->setTag(QStringLiteral("goal"));
        spawnItem(flag);

        // Prewarm fireball ObjectPool
        m_fireballPool.prewarm(10);

        // Spawn Mario
        m_player = new MarioPlayer(QPointF(80, kGroundY - 40));
        spawnItem(m_player);

        // Start 180-second level countdown
        m_levelTimer->timeStart(180);
    }

    void resolvePlayerMovement(double dt)
    {
        // Horizontal move & collide
        m_player->setX(MathCustom::clamp(m_player->x() + m_player->vx() * dt,
                                         0.0,
                                         static_cast<qreal>(kWorldWidth - 32)));
        QRectF pRect = m_player->collider()->worldBounds();
        for (BlockItem *solid : m_solids) {
            if (!solid || !solid->isEntityActive()) {
                continue;
            }
            const QRectF sRect = solid->collider()->worldBounds();
            if (pRect.intersects(sRect)) {
                if (m_player->vx() > 0.0) {
                    m_player->setX(m_player->x() - (pRect.right() - sRect.left()));
                } else if (m_player->vx() < 0.0) {
                    m_player->setX(m_player->x() + (sRect.right() - pRect.left()));
                }
                m_player->setVx(0.0);
                pRect = m_player->collider()->worldBounds();
            }
        }

        // Vertical move & collide
        m_player->setOnGround(false);
        m_player->setY(m_player->y() + m_player->vy() * dt);
        pRect = m_player->collider()->worldBounds();
        for (BlockItem *solid : m_solids) {
            if (!solid || !solid->isEntityActive()) {
                continue;
            }
            const QRectF sRect = solid->collider()->worldBounds();
            if (pRect.intersects(sRect)) {
                if (m_player->vy() >= 0.0) {
                    m_player->setY(m_player->y() - (pRect.bottom() - sRect.top()));
                    m_player->setVy(0.0);
                    m_player->setOnGround(true);
                } else {
                    m_player->setY(m_player->y() + (sRect.bottom() - pRect.top()));
                    m_player->setVy(0.0);
                    if (solid->hitFromBelow()) {
                        m_coins += 1;
                        m_score += 200;
                        // Deferred spawn of a popping bonus coin above the question block
                        auto *bonusCoin = new CoinItem(solid->pos() + QPointF(8, -34));
                        spawnItem(bonusCoin);
                    }
                }
                pRect = m_player->collider()->worldBounds();
            }
        }
    }

    void handleCollisionPair(GameGraphicsItem *a, GameGraphicsItem *b)
    {
        if (!a || !b || m_won || m_gameOver) {
            return;
        }

        auto matchTags = [&](const QString &t1, const QString &t2,
                             GameGraphicsItem *&out1, GameGraphicsItem *&out2) {
            if (a->tag() == t1 && b->tag() == t2) {
                out1 = a;
                out2 = b;
                return true;
            }
            if (a->tag() == t2 && b->tag() == t1) {
                out1 = b;
                out2 = a;
                return true;
            }
            return false;
        };

        GameGraphicsItem *first = nullptr;
        GameGraphicsItem *second = nullptr;

        // Player collects coin (deferred destroyItem safe inside collision callback!)
        if (matchTags(QStringLiteral("player"), QStringLiteral("coin"), first, second)) {
            m_coins += 1;
            m_score += 100;
            destroyItem(second);
            return;
        }

        // Player reaches goal flagpole
        if (matchTags(QStringLiteral("player"), QStringLiteral("goal"), first, second)) {
            m_won = true;
            m_score += m_levelTimer->getTime() * 10;
            m_levelTimer->stop();
            return;
        }

        // Player vs Goomba (stomp from above vs take damage)
        if (matchTags(QStringLiteral("player"), QStringLiteral("enemy"), first, second)) {
            const QRectF pRect = m_player->collider()->worldBounds();
            const QRectF eRect = second->collider()->worldBounds();
            const bool stomping = m_player->vy() > 0.0 && (pRect.bottom() - eRect.top() < 18.0);
            if (stomping) {
                m_player->setVy(-420.0);
                m_score += 250;
                destroyItem(second);
            } else if (!m_player->isInvincible()) {
                damageOrRespawnPlayer(false);
            }
            return;
        }

        // Fireball vs Goomba
        if (matchTags(QStringLiteral("fireball"), QStringLiteral("enemy"), first, second)) {
            auto *fb = static_cast<FireballItem *>(first);
            fb->expire();
            destroyItem(second);
            m_score += 200;
            return;
        }

        // Fireball vs Solid block (bounce on top, expire on wall)
        if (matchTags(QStringLiteral("fireball"), QStringLiteral("solid"), first, second)
            || matchTags(QStringLiteral("fireball"), QStringLiteral("question"), first, second)) {
            auto *fb = static_cast<FireballItem *>(first);
            const QRectF fRect = fb->collider()->worldBounds();
            const QRectF sRect = second->collider()->worldBounds();
            if (fb->velocityY() > 0.0 && (fRect.bottom() - sRect.top() < 12.0)) {
                fb->setY(sRect.top() - 16.0);
                fb->bounce();
            } else {
                fb->expire();
            }
        }
    }

    void damageOrRespawnPlayer(bool fellInPit)
    {
        --m_lives;
        if (m_lives <= 0) {
            m_gameOver = true;
            m_levelTimer->stop();
            return;
        }
        if (fellInPit) {
            m_player->reset();
        }
        m_player->startInvincibility(1.5);
    }

    GameView *m_view = nullptr;
    TimeTool *m_levelTimer = nullptr;
    MarioPlayer *m_player = nullptr;
    QVector<BlockItem *> m_solids;
    QVector<BlockItem *> m_movingPlatforms;
    ObjectPool<FireballItem> m_fireballPool;

    int m_score = 0;
    int m_coins = 0;
    int m_lives = 3;
    bool m_won = false;
    bool m_gameOver = false;
    bool m_restartHeld = false;
};

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    registerMarioAssets();

    GameView view;
    view.setWindowTitle(QStringLiteral("QtGameGraphicsItem - Super Mario Demo"));
    view.setFixedSize(kViewWidth, kViewHeight);
    view.applyPerformancePreset(GameView::PerformancePreset::DynamicAction);

    SuperMarioScene scene(&view);
    view.setScene(&scene);
    view.centerOn(kViewWidth * 0.5, kViewHeight * 0.5);
    view.show();

    scene.startLoop(60);

    return app.exec();
}

#include "main.moc"
