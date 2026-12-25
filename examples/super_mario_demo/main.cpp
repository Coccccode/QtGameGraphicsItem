#include "collider.h"
#include "gamecomponent.h"
#include "gamegraphicsitem.h"
#include "gamescene.h"
#include "gameview.h"
#include "mathcustom.h"
#include "objectpool.h"
#include "resourcemanager.h"
#include "timetool.h"

#include <QApplication>
#include <QFont>
#include <QFontDatabase>
#include <QGraphicsPixmapItem>
#include <QImage>
#include <QKeyEvent>
#include <QPainter>
#include <QPixmap>
#include <QStringList>
#include <QTimer>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <utility>

namespace {

constexpr int kScale = 3; // Exact 3x integer pixel scaling (16px NES tile -> 48px)
constexpr int kTile = 16 * kScale; // 48 px
constexpr int kWorldWidth = 3392 * kScale; // 10176 px (212 NES tiles)
constexpr int kWorldHeight = 224 * kScale; // 672 px (14 NES tiles)
constexpr int kViewWidth = 960; // 20 tiles wide
constexpr int kViewHeight = kWorldHeight; // 672 px
constexpr qreal kGroundY = 200.0 * kScale; // 600 px
constexpr qreal kGravity = 2100.0;

inline qreal tileX(double col) { return col * static_cast<qreal>(kTile); }
inline qreal tileY(double rowsAboveGround) { return kGroundY - rowsAboveGround * static_cast<qreal>(kTile); }

inline QFont retroMonoFont(int pointSize)
{
    QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    f.setPointSize(pointSize);
    f.setBold(true);
    return f;
}

enum CollisionLayer : uint32_t
{
    LayerPlayer   = 1u << 0,
    LayerSolid    = 1u << 1,
    LayerEnemy    = 1u << 2,
    LayerPowerup  = 1u << 3,
    LayerFireball = 1u << 4,
    LayerGoal     = 1u << 5
};

// ============================================================================
// Load & Slice Authentic NES World 1-1 Sprite Sheets via ResourceManager
// ============================================================================
void loadWorld11Assets()
{
    auto &rm = ResourceManager::instance();

    const QString marioSheet = QStringLiteral(":/assets/mario_bros.png");
    const QString enemySheet = QStringLiteral(":/assets/smb_enemies_sheet.png");
    const QString tileSheet  = QStringLiteral(":/assets/tile_set.png");
    const QString itemSheet  = QStringLiteral(":/assets/item_objects.png");
    const QString levelSheet = QStringLiteral(":/assets/level_1.png");

    rm.loadPixmap(marioSheet);
    rm.loadPixmap(enemySheet);
    rm.loadPixmap(tileSheet);
    rm.loadPixmap(itemSheet);

    // Full World 1-1 map scaled cleanly at 3x nearest-neighbor
    rm.slicePixmap(levelSheet, QStringLiteral("world_1_1_bg"), QRect(0, 0, 3392, 224), kScale, false);

    auto sliceBothDirs = [&](const QString &sheet, const QString &baseName, const QRect &rect) {
        rm.slicePixmap(sheet, baseName + QStringLiteral("_r"), rect, kScale, false);
        rm.slicePixmap(sheet, baseName + QStringLiteral("_l"), rect, kScale, true);
    };

    // Small Mario (consistent 16x16 grid cells at y = 32 to avoid horizontal jitter)
    sliceBothDirs(marioSheet, QStringLiteral("mario_small_idle"),  QRect(176, 32, 16, 16));
    sliceBothDirs(marioSheet, QStringLiteral("mario_small_walk1"), QRect(80,  32, 16, 16));
    sliceBothDirs(marioSheet, QStringLiteral("mario_small_walk2"), QRect(96,  32, 16, 16));
    sliceBothDirs(marioSheet, QStringLiteral("mario_small_walk3"), QRect(112, 32, 16, 16));
    sliceBothDirs(marioSheet, QStringLiteral("mario_small_skid"),  QRect(128, 32, 16, 16));
    sliceBothDirs(marioSheet, QStringLiteral("mario_small_jump"),  QRect(144, 32, 16, 16));
    sliceBothDirs(marioSheet, QStringLiteral("mario_small_flag1"), QRect(192, 32, 16, 16));
    sliceBothDirs(marioSheet, QStringLiteral("mario_small_flag2"), QRect(208, 32, 16, 16));
    rm.slicePixmap(marioSheet, QStringLiteral("mario_small_dead"), QRect(160, 32, 16, 16), kScale, false);

    // Mid-size transition Mario for classic NES grow/shrink animation (16x24 at x=320)
    sliceBothDirs(marioSheet, QStringLiteral("mario_mid"),      QRect(320, 8,  16, 24));
    sliceBothDirs(marioSheet, QStringLiteral("mario_fire_mid"), QRect(320, 56, 16, 24));

    // Super Mario (consistent 16x32 grid cells at y = 0)
    sliceBothDirs(marioSheet, QStringLiteral("mario_big_idle"),   QRect(176, 0,  16, 32));
    sliceBothDirs(marioSheet, QStringLiteral("mario_big_walk1"),  QRect(80,  0,  16, 32));
    sliceBothDirs(marioSheet, QStringLiteral("mario_big_walk2"),  QRect(96,  0,  16, 32));
    sliceBothDirs(marioSheet, QStringLiteral("mario_big_walk3"),  QRect(112, 0,  16, 32));
    sliceBothDirs(marioSheet, QStringLiteral("mario_big_skid"),   QRect(128, 0,  16, 32));
    sliceBothDirs(marioSheet, QStringLiteral("mario_big_jump"),   QRect(144, 0,  16, 32));
    sliceBothDirs(marioSheet, QStringLiteral("mario_big_crouch"), QRect(160, 10, 16, 22));
    sliceBothDirs(marioSheet, QStringLiteral("mario_big_flag1"),  QRect(192, 0,  16, 32));
    sliceBothDirs(marioSheet, QStringLiteral("mario_big_flag2"),  QRect(208, 0,  16, 32));

    // Fire Mario (consistent 16x32 grid cells at y = 48)
    sliceBothDirs(marioSheet, QStringLiteral("mario_fire_idle"),   QRect(176, 48, 16, 32));
    sliceBothDirs(marioSheet, QStringLiteral("mario_fire_walk1"),  QRect(80,  48, 16, 32));
    sliceBothDirs(marioSheet, QStringLiteral("mario_fire_walk2"),  QRect(96,  48, 16, 32));
    sliceBothDirs(marioSheet, QStringLiteral("mario_fire_walk3"),  QRect(112, 48, 16, 32));
    sliceBothDirs(marioSheet, QStringLiteral("mario_fire_skid"),   QRect(128, 48, 16, 32));
    sliceBothDirs(marioSheet, QStringLiteral("mario_fire_jump"),   QRect(144, 48, 16, 32));
    sliceBothDirs(marioSheet, QStringLiteral("mario_fire_crouch"), QRect(160, 58, 16, 22));
    sliceBothDirs(marioSheet, QStringLiteral("mario_fire_flag1"),  QRect(192, 48, 16, 32));
    sliceBothDirs(marioSheet, QStringLiteral("mario_fire_flag2"),  QRect(208, 48, 16, 32));

    // Enemies: Goomba & Koopa Troopa
    rm.slicePixmap(enemySheet, QStringLiteral("goomba_1"),      QRect(0,  4, 16, 16), kScale, false);
    rm.slicePixmap(enemySheet, QStringLiteral("goomba_2"),      QRect(30, 4, 16, 16), kScale, false);
    rm.slicePixmap(enemySheet, QStringLiteral("goomba_squish"), QRect(61, 0, 16, 16), kScale, false);
    // Koopa faces left natively on the sheet
    rm.slicePixmap(enemySheet, QStringLiteral("koopa_walk1_l"), QRect(150, 0, 16, 24), kScale, false);
    rm.slicePixmap(enemySheet, QStringLiteral("koopa_walk2_l"), QRect(180, 0, 16, 24), kScale, false);
    rm.slicePixmap(enemySheet, QStringLiteral("koopa_walk1_r"), QRect(150, 0, 16, 24), kScale, true);
    rm.slicePixmap(enemySheet, QStringLiteral("koopa_walk2_r"), QRect(180, 0, 16, 24), kScale, true);
    rm.slicePixmap(enemySheet, QStringLiteral("koopa_shell"),   QRect(360, 5, 16, 15), kScale, false);

    // Blocks & Flagpole tiles
    rm.slicePixmap(tileSheet, QStringLiteral("tile_brick"),   QRect(16,  0, 16, 16), kScale, false);
    rm.slicePixmap(tileSheet, QStringLiteral("tile_q0"),      QRect(384, 0, 16, 16), kScale, false);
    rm.slicePixmap(tileSheet, QStringLiteral("tile_q1"),      QRect(400, 0, 16, 16), kScale, false);
    rm.slicePixmap(tileSheet, QStringLiteral("tile_q2"),      QRect(416, 0, 16, 16), kScale, false);
    rm.slicePixmap(tileSheet, QStringLiteral("tile_used"),    QRect(432, 0, 16, 16), kScale, false);
    rm.slicePixmap(tileSheet, QStringLiteral("brick_debris"), QRect(68, 20,  8,  8), kScale, false);
    rm.slicePixmap(tileSheet, QStringLiteral("pole_seg"),     QRect(263, 144, 2, 16), kScale, false);
    rm.slicePixmap(tileSheet, QStringLiteral("pole_finial"),  QRect(228, 120, 8,  8), kScale, false);

    // Powerups, Coins, Fireball, Flag
    rm.slicePixmap(itemSheet, QStringLiteral("mushroom_red"), QRect(0,   0, 16, 16), kScale, false);
    rm.slicePixmap(itemSheet, QStringLiteral("mushroom_1up"), QRect(16,  0, 16, 16), kScale, false);
    for (int i = 0; i < 4; ++i) {
        rm.slicePixmap(itemSheet, QStringLiteral("flower_%1").arg(i), QRect(i * 16, 32, 16, 16), kScale, false);
        rm.slicePixmap(itemSheet, QStringLiteral("star_%1").arg(i),   QRect(1 + i * 16, 48, 15, 16), kScale, false);
        rm.slicePixmap(itemSheet, QStringLiteral("coin_%1").arg(i),   QRect(i * 16, 96, 16, 16), kScale, false);
    }
    rm.slicePixmap(itemSheet, QStringLiteral("fire_0"), QRect(96,  144, 8, 8), kScale, false);
    rm.slicePixmap(itemSheet, QStringLiteral("fire_1"), QRect(104, 144, 8, 8), kScale, false);
    rm.slicePixmap(itemSheet, QStringLiteral("fire_2"), QRect(96,  152, 8, 8), kScale, false);
    rm.slicePixmap(itemSheet, QStringLiteral("fire_3"), QRect(104, 152, 8, 8), kScale, false);
    rm.slicePixmap(itemSheet, QStringLiteral("fire_boom_0"), QRect(112, 144, 16, 16), kScale, false);
    rm.slicePixmap(itemSheet, QStringLiteral("fire_boom_1"), QRect(112, 160, 16, 16), kScale, false);
    rm.slicePixmap(itemSheet, QStringLiteral("fire_boom_2"), QRect(112, 176, 16, 16), kScale, false);
    rm.slicePixmap(itemSheet, QStringLiteral("goal_flag"), QRect(128, 32, 16, 16), kScale, false);
}

// ============================================================================
// Visual FX Entities (Popping Coin, Shattered Brick Debris, Floating Score)
// ============================================================================
class PopCoinItem : public GameGraphicsItem
{
public:
    explicit PopCoinItem(const QPointF &pos)
    {
        auto &rm = ResourceManager::instance();
        setSharedFrames({rm.pixmap(QStringLiteral("coin_0")),
                         rm.pixmap(QStringLiteral("coin_1")),
                         rm.pixmap(QStringLiteral("coin_2")),
                         rm.pixmap(QStringLiteral("coin_3"))});
        setAnimTime(70);
        setPos(pos);
        setZValue(15);
        start();
    }

    void onUpdate(double dt) override
    {
        m_vy += kGravity * 0.85 * dt;
        moveBy(0.0, m_vy * dt);
        m_life -= dt;
        if (m_life <= 0.0 && gameScene()) {
            gameScene()->destroyItem(this);
        }
    }

private:
    qreal m_vy = -560.0;
    double m_life = 0.48;
};

class BrickDebrisItem : public GameGraphicsItem
{
public:
    BrickDebrisItem(const QPointF &pos, qreal vx, qreal vy)
        : m_vx(vx), m_vy(vy)
    {
        setSharedPixmap(ResourceManager::instance().pixmap(QStringLiteral("brick_debris")));
        setPos(pos);
        setZValue(16);
    }

    void onUpdate(double dt) override
    {
        m_vy += kGravity * dt;
        moveBy(m_vx * dt, m_vy * dt);
        setRotation(rotation() + (m_vx >= 0 ? 540.0 : -540.0) * dt);
        if (y() > kWorldHeight + 60.0 && gameScene()) {
            gameScene()->destroyItem(this);
        }
    }

private:
    qreal m_vx;
    qreal m_vy;
};

class FloatingScoreItem : public GameGraphicsItem
{
public:
    FloatingScoreItem(const QString &text, const QPointF &pos, const QColor &color = Qt::white)
    {
        QPixmap pm(84, 24);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setFont(retroMonoFont(12));
        p.setPen(Qt::black);
        p.drawText(pm.rect().translated(2, 2), Qt::AlignCenter, text);
        p.setPen(color);
        p.drawText(pm.rect(), Qt::AlignCenter, text);
        setPixmap(pm);
        setPos(pos - QPointF(20, 12));
        setZValue(25);
    }

    void onUpdate(double dt) override
    {
        moveBy(0.0, -70.0 * dt);
        m_life -= dt;
        setOpacity(MathCustom::clamp(m_life / 0.7, 0.0, 1.0));
        if (m_life <= 0.0 && gameScene()) {
            gameScene()->destroyItem(this);
        }
    }

private:
    double m_life = 0.7;
};

// ============================================================================
// Solid & Interactive Blocks (Ground/Pipe/Stair Colliders, Bricks, ? Blocks)
// ============================================================================
class WorldBlock : public GameGraphicsItem
{
public:
    enum class Kind
    {
        InvisibleSolid, // Ground, pipes, stairs already rendered in level_1.png
        Brick,
        Question,
        HiddenOneUp
    };

    enum class Content
    {
        None,
        Coin,
        MultiCoin,
        Powerup, // Super Mushroom when small, Fire Flower when big/fire
        Star,
        OneUp
    };

    // Invisible static collider aligned precisely with level_1.png artwork
    static WorldBlock *makeSolidRect(const QRectF &worldRect)
    {
        auto *b = new WorldBlock(Kind::InvisibleSolid, Content::None, worldRect.topLeft());
        b->setRectCollider(QRectF(0.0, 0.0, worldRect.width(), worldRect.height()));
        return b;
    }

    WorldBlock(Kind kind, Content content, const QPointF &pos)
        : m_kind(kind), m_content(content), m_basePos(pos)
    {
        setPos(pos);
        setRectCollider(QRectF(0.0, 0.0, kTile, kTile));
        collider()->setLayer(LayerSolid);
        // Solid terrain is resolved directly via axis-separated physics, so mask=0 keeps 100+ static
        // blocks out of CollisionSystem's per-frame broad-phase sort.
        collider()->setMask(0u);
        setTag(QStringLiteral("solid"));
        setZValue(2);

        auto &rm = ResourceManager::instance();
        if (kind == Kind::Brick) {
            setSharedPixmap(rm.pixmap(QStringLiteral("tile_brick")));
            if (content == Content::MultiCoin) {
                m_coinsLeft = 6;
            }
        } else if (kind == Kind::Question) {
            setSharedFrames({rm.pixmap(QStringLiteral("tile_q0")),
                             rm.pixmap(QStringLiteral("tile_q1")),
                             rm.pixmap(QStringLiteral("tile_q2")),
                             rm.pixmap(QStringLiteral("tile_q1"))});
            setAnimTime(180);
            start();
        } else if (kind == Kind::HiddenOneUp) {
            setSharedPixmap(rm.pixmap(QStringLiteral("tile_used")));
            setVisible(false); // Hidden until bonked from below!
        }
    }

    Kind kind() const { return m_kind; }
    Content content() const { return m_content; }
    bool isUsed() const { return m_used; }
    bool isSolidForSideAndTop() const { return m_kind != Kind::HiddenOneUp || m_used; }

    void startBump()
    {
        m_bumpOffset = -14.0;
        m_bumpTimer = 0.14;
        setY(m_basePos.y() + m_bumpOffset);
    }

    // Returns what spawned (or Content::None if nothing spawned / brick shattered)
    Content hitFromBelow(bool canBreakBrick, bool &outShattered)
    {
        outShattered = false;
        if (m_kind == Kind::InvisibleSolid || m_used) {
            return Content::None;
        }

        if (m_kind == Kind::HiddenOneUp) {
            m_used = true;
            setVisible(true);
            startBump();
            return Content::OneUp;
        }

        if (m_kind == Kind::Question) {
            m_used = true;
            stop();
            setSharedPixmap(ResourceManager::instance().pixmap(QStringLiteral("tile_used")));
            startBump();
            return m_content;
        }

        if (m_kind == Kind::Brick) {
            if (m_content == Content::MultiCoin && m_coinsLeft > 0) {
                --m_coinsLeft;
                startBump();
                if (m_coinsLeft == 0) {
                    m_used = true;
                    setSharedPixmap(ResourceManager::instance().pixmap(QStringLiteral("tile_used")));
                }
                return Content::Coin;
            }
            if (m_content == Content::Star) {
                m_used = true;
                setSharedPixmap(ResourceManager::instance().pixmap(QStringLiteral("tile_used")));
                startBump();
                return Content::Star;
            }
            if (canBreakBrick) {
                outShattered = true;
                return Content::None;
            }
            startBump();
            return Content::None;
        }
        return Content::None;
    }

    void onUpdate(double dt) override
    {
        if (m_bumpTimer > 0.0) {
            m_bumpTimer -= dt;
            if (m_bumpTimer <= 0.0) {
                m_bumpOffset = 0.0;
                setY(m_basePos.y());
            } else {
                const qreal t = m_bumpTimer / 0.14;
                setY(m_basePos.y() - 14.0 * std::sin(t * M_PI));
            }
        }
    }

private:
    Kind m_kind;
    Content m_content;
    QPointF m_basePos;
    bool m_used = false;
    int m_coinsLeft = 0;
    qreal m_bumpOffset = 0.0;
    double m_bumpTimer = 0.0;
};

// ============================================================================
// Powerup Entities (Super Mushroom, 1-UP Mushroom, Fire Flower, Super Star)
// ============================================================================
class PowerupItem : public GameGraphicsItem
{
public:
    enum class Type { SuperMushroom, OneUpMushroom, FireFlower, Star };

    PowerupItem(Type type, const QPointF &blockPos)
        : m_type(type), m_targetY(blockPos.y() - kTile)
    {
        auto &rm = ResourceManager::instance();
        setPos(blockPos.x(), blockPos.y() - 6.0);
        setZValue(1); // Emerges behind block, then moves to front

        if (type == Type::SuperMushroom) {
            setSharedPixmap(rm.pixmap(QStringLiteral("mushroom_red")));
        } else if (type == Type::OneUpMushroom) {
            setSharedPixmap(rm.pixmap(QStringLiteral("mushroom_1up")));
        } else if (type == Type::FireFlower) {
            setSharedFrames({rm.pixmap(QStringLiteral("flower_0")),
                             rm.pixmap(QStringLiteral("flower_1")),
                             rm.pixmap(QStringLiteral("flower_2")),
                             rm.pixmap(QStringLiteral("flower_3"))});
            setAnimTime(80);
            start();
        } else if (type == Type::Star) {
            setSharedFrames({rm.pixmap(QStringLiteral("star_0")),
                             rm.pixmap(QStringLiteral("star_1")),
                             rm.pixmap(QStringLiteral("star_2")),
                             rm.pixmap(QStringLiteral("star_3"))});
            setAnimTime(70);
            start();
        }

        setRectCollider(QRectF(4, 4, kTile - 8, kTile - 4));
        collider()->setLayer(LayerPowerup);
        collider()->setMask(LayerPlayer);
        setTag(QStringLiteral("powerup"));
    }

    Type powerupType() const { return m_type; }

    void stepWithSolids(double dt, const QVector<QPointer<WorldBlock>> &solids)
    {
        if (m_emerging) {
            moveBy(0.0, -75.0 * dt);
            if (y() <= m_targetY) {
                setY(m_targetY);
                m_emerging = false;
                setZValue(6);
                if (m_type == Type::SuperMushroom || m_type == Type::OneUpMushroom) {
                    m_vx = 135.0;
                } else if (m_type == Type::Star) {
                    m_vx = 180.0;
                    m_vy = -420.0;
                }
            }
            return;
        }

        if (m_type == Type::FireFlower) {
            return;
        }

        // Horizontal movement & wall bounce
        moveBy(m_vx * dt, 0.0);
        QRectF r = collider()->worldBounds();
        for (const QPointer<WorldBlock> &s : solids) {
            if (!s || !s->isEntityActive() || !s->isSolidForSideAndTop()) {
                continue;
            }
            const QRectF sr = s->collider()->worldBounds();
            if (r.intersects(sr)) {
                if (m_vx > 0.0) {
                    setX(x() - (r.right() - sr.left()));
                } else {
                    setX(x() + (sr.right() - r.left()));
                }
                m_vx = -m_vx;
                r = collider()->worldBounds();
            }
        }

        // Gravity & ground landing / star bouncing
        m_vy = std::min<qreal>(m_vy + kGravity * 0.75 * dt, 780.0);
        moveBy(0.0, m_vy * dt);
        r = collider()->worldBounds();
        for (const QPointer<WorldBlock> &s : solids) {
            if (!s || !s->isEntityActive() || !s->isSolidForSideAndTop()) {
                continue;
            }
            const QRectF sr = s->collider()->worldBounds();
            if (r.intersects(sr)) {
                if (m_vy >= 0.0) {
                    setY(y() - (r.bottom() - sr.top()));
                    m_vy = (m_type == Type::Star) ? -480.0 : 0.0;
                } else {
                    setY(y() + (sr.bottom() - r.top()));
                    m_vy = 0.0;
                }
                r = collider()->worldBounds();
            }
        }

        if (y() > kWorldHeight + 80.0 && gameScene()) {
            gameScene()->destroyItem(this);
        }
    }

private:
    Type m_type;
    qreal m_targetY;
    bool m_emerging = true;
    qreal m_vx = 0.0;
    qreal m_vy = 0.0;
};

// ============================================================================
// Enemy Entities (Goomba & Koopa Troopa with Shell Kick!)
// ============================================================================
class EnemyItem : public GameGraphicsItem
{
public:
    enum class Kind { Goomba, Koopa };
    enum class State { Dormant, Walking, ShellIdle, ShellSliding, Squished, FlippedOut };

    EnemyItem(Kind kind, const QPointF &pos)
        : m_kind(kind)
    {
        auto &rm = ResourceManager::instance();
        setPos(pos);
        setZValue(7);

        if (kind == Kind::Goomba) {
            setSharedFrames({rm.pixmap(QStringLiteral("goomba_1")),
                             rm.pixmap(QStringLiteral("goomba_2"))});
            setAnimTime(190);
            setRectCollider(QRectF(4, 6, kTile - 8, kTile - 6));
        } else {
            setSharedFrames({rm.pixmap(QStringLiteral("koopa_walk1_l")),
                             rm.pixmap(QStringLiteral("koopa_walk2_l"))});
            setAnimTime(180);
            setRectCollider(QRectF(4, 24, kTile - 8, 48));
        }
        collider()->setLayer(LayerEnemy);
        collider()->setMask(LayerPlayer | LayerFireball | LayerEnemy);
        setTag(QStringLiteral("enemy"));
    }

    Kind enemyKind() const { return m_kind; }
    State enemyState() const { return m_state; }
    bool isDead() const { return m_state == State::Squished || m_state == State::FlippedOut; }

    void wakeIfNear(qreal cameraRight)
    {
        if (m_state == State::Dormant && x() <= cameraRight + 140.0) {
            m_state = State::Walking;
            m_vx = -95.0;
            start();
        }
    }

    void stompFromAbove(qreal playerCenterX)
    {
        auto &rm = ResourceManager::instance();
        if (m_kind == Kind::Goomba) {
            m_state = State::Squished;
            m_vx = 0.0;
            stop();
            setSharedPixmap(rm.pixmap(QStringLiteral("goomba_squish")));
            collider()->setEnabled(false);
            m_despawnTimer = 0.45;
            return;
        }

        // Koopa Troopa: Walking -> ShellIdle -> ShellSliding (kicked!)
        if (m_state == State::Walking || m_state == State::ShellSliding) {
            const qreal prevBottom = y() + pixmap().height();
            m_state = State::ShellIdle;
            m_vx = 0.0;
            stop();
            setSharedPixmap(rm.pixmap(QStringLiteral("koopa_shell")));
            setY(prevBottom - pixmap().height());
            setRectCollider(QRectF(4, 4, pixmap().width() - 8, pixmap().height() - 4));
        } else if (m_state == State::ShellIdle) {
            kickShell(playerCenterX);
        }
    }

    void kickShell(qreal kickerCenterX)
    {
        if (m_kind != Kind::Koopa || m_state != State::ShellIdle) {
            return;
        }
        m_state = State::ShellSliding;
        m_vx = (kickerCenterX < x() + pixmap().width() * 0.5) ? 480.0 : -480.0;
        m_shellCombo = 0;
    }

    int nextShellComboScore()
    {
        static constexpr int kTable[] = {200, 400, 800, 1000, 2000};
        const int idx = std::min(m_shellCombo, 4);
        ++m_shellCombo;
        return kTable[idx];
    }

    void knockOutFlipped(qreal dirX = 1.0)
    {
        if (isDead()) {
            return;
        }
        m_state = State::FlippedOut;
        stop();
        m_vx = (dirX >= 0.0 ? 120.0 : -120.0);
        m_vy = -420.0;
        setTransformOriginPoint(pixmap().width() * 0.5, pixmap().height() * 0.5);
        setRotation(180.0);
        collider()->setEnabled(false);
    }

    void stepWithSolids(double dt, const QVector<QPointer<WorldBlock>> &solids)
    {
        if (m_state == State::Dormant) {
            return;
        }
        if (m_state == State::Squished) {
            m_despawnTimer -= dt;
            if (m_despawnTimer <= 0.0 && gameScene()) {
                gameScene()->destroyItem(this);
            }
            return;
        }
        if (m_state == State::FlippedOut) {
            m_vy += kGravity * 0.9 * dt;
            moveBy(m_vx * dt, m_vy * dt);
            if (y() > kWorldHeight + 120.0 && gameScene()) {
                gameScene()->destroyItem(this);
            }
            return;
        }

        // Horizontal motion & wall bounce
        moveBy(m_vx * dt, 0.0);
        QRectF r = collider()->worldBounds();
        for (const QPointer<WorldBlock> &s : solids) {
            if (!s || !s->isEntityActive() || !s->isSolidForSideAndTop()) {
                continue;
            }
            const QRectF sr = s->collider()->worldBounds();
            if (r.intersects(sr)) {
                if (m_vx > 0.0) {
                    setX(x() - (r.right() - sr.left()));
                } else if (m_vx < 0.0) {
                    setX(x() + (sr.right() - r.left()));
                }
                m_vx = -m_vx;
                updateKoopaFacing();
                r = collider()->worldBounds();
            }
        }

        // Gravity & floor landing
        m_vy = std::min<qreal>(m_vy + kGravity * 0.85 * dt, 820.0);
        moveBy(0.0, m_vy * dt);
        r = collider()->worldBounds();
        for (const QPointer<WorldBlock> &s : solids) {
            if (!s || !s->isEntityActive() || !s->isSolidForSideAndTop()) {
                continue;
            }
            const QRectF sr = s->collider()->worldBounds();
            if (r.intersects(sr)) {
                if (m_vy >= 0.0) {
                    setY(y() - (r.bottom() - sr.top()));
                    m_vy = 0.0;
                } else {
                    setY(y() + (sr.bottom() - r.top()));
                    m_vy = 0.0;
                }
                r = collider()->worldBounds();
            }
        }

        if (y() > kWorldHeight + 100.0 && gameScene()) {
            gameScene()->destroyItem(this);
        }
    }

    void reverseDirection()
    {
        if (m_state == State::Walking) {
            m_vx = -m_vx;
            updateKoopaFacing();
        }
    }

private:
    void updateKoopaFacing()
    {
        if (m_kind != Kind::Koopa || m_state != State::Walking) {
            return;
        }
        auto &rm = ResourceManager::instance();
        if (m_vx > 0.0) {
            setSharedFrames({rm.pixmap(QStringLiteral("koopa_walk1_r")),
                             rm.pixmap(QStringLiteral("koopa_walk2_r"))});
        } else {
            setSharedFrames({rm.pixmap(QStringLiteral("koopa_walk1_l")),
                             rm.pixmap(QStringLiteral("koopa_walk2_l"))});
        }
        start();
    }

    Kind m_kind;
    State m_state = State::Dormant;
    qreal m_vx = 0.0;
    qreal m_vy = 0.0;
    double m_despawnTimer = 0.0;
    int m_shellCombo = 0;
};

// ============================================================================
// Pooled Bouncing Fireball (ObjectPool<FireballItem> showcase!)
// ============================================================================
class FireballItem : public GameGraphicsItem
{
public:
    FireballItem()
    {
        auto &rm = ResourceManager::instance();
        m_flyFrames = {rm.pixmap(QStringLiteral("fire_0")),
                       rm.pixmap(QStringLiteral("fire_1")),
                       rm.pixmap(QStringLiteral("fire_2")),
                       rm.pixmap(QStringLiteral("fire_3"))};
        m_boomFrames = {rm.pixmap(QStringLiteral("fire_boom_0")),
                        rm.pixmap(QStringLiteral("fire_boom_1")),
                        rm.pixmap(QStringLiteral("fire_boom_2"))};
        setSharedFrames(m_flyFrames);
        setAnimTime(60);
        setCircleCollider(11.0, QPointF(12.0, 12.0));
        collider()->setLayer(LayerFireball);
        collider()->setMask(LayerEnemy);
        setTag(QStringLiteral("fireball"));
        setZValue(9);
        setVisible(false);
        setEntityActive(false);
    }

    void launch(const QPointF &startPos, bool facingRight, std::function<void(FireballItem *)> onRelease)
    {
        m_exploding = false;
        m_vx = facingRight ? 540.0 : -540.0;
        m_vy = 120.0;
        m_life = 2.2;
        m_onRelease = std::move(onRelease);
        setSharedFrames(m_flyFrames);
        setAnimTime(60);
        setPos(startPos);
        collider()->setEnabled(true);
        setVisible(true);
        setEntityActive(true);
        start();
    }

    void explode()
    {
        if (m_exploding || !isEntityActive()) {
            return;
        }
        m_exploding = true;
        m_boomTimer = 0.16;
        m_vx = 0.0;
        m_vy = 0.0;
        collider()->setEnabled(false);
        setSharedFrames(m_boomFrames);
        setAnimTime(50);
        start();
    }

    void stepWithSolids(double dt, const QVector<QPointer<WorldBlock>> &solids)
    {
        if (!isEntityActive()) {
            return;
        }
        if (m_exploding) {
            m_boomTimer -= dt;
            if (m_boomTimer <= 0.0) {
                finishAndRecycle();
            }
            return;
        }

        m_life -= dt;
        if (m_life <= 0.0 || y() > kWorldHeight + 60.0) {
            finishAndRecycle();
            return;
        }

        // Horizontal move -> wall explode
        moveBy(m_vx * dt, 0.0);
        QRectF r = collider()->worldBounds();
        for (const QPointer<WorldBlock> &s : solids) {
            if (!s || !s->isEntityActive() || !s->isSolidForSideAndTop()) {
                continue;
            }
            if (r.intersects(s->collider()->worldBounds())) {
                explode();
                return;
            }
        }

        // Vertical move -> floor bounce!
        m_vy = std::min<qreal>(m_vy + kGravity * 0.9 * dt, 780.0);
        moveBy(0.0, m_vy * dt);
        r = collider()->worldBounds();
        for (const QPointer<WorldBlock> &s : solids) {
            if (!s || !s->isEntityActive() || !s->isSolidForSideAndTop()) {
                continue;
            }
            const QRectF sr = s->collider()->worldBounds();
            if (r.intersects(sr)) {
                if (m_vy >= 0.0) {
                    setY(y() - (r.bottom() - sr.top()));
                    m_vy = -420.0; // classic Mario fireball bounce!
                } else {
                    explode();
                    return;
                }
                r = collider()->worldBounds();
            }
        }
    }

    void finishAndRecycle()
    {
        stop();
        setVisible(false);
        setEntityActive(false);
        collider()->setEnabled(false);
        if (m_onRelease) {
            auto cb = std::move(m_onRelease);
            cb(this);
        }
    }

private:
    QVector<SharedPixmap> m_flyFrames;
    QVector<SharedPixmap> m_boomFrames;
    qreal m_vx = 0.0;
    qreal m_vy = 0.0;
    double m_life = 0.0;
    bool m_exploding = false;
    double m_boomTimer = 0.0;
    std::function<void(FireballItem *)> m_onRelease;
};

// ============================================================================
// Mario Player (Small / Super / Fire + Star Power + Flagpole Slide + Death)
// ============================================================================
class MarioPlayer : public GameGraphicsItem
{
public:
    enum class PowerState { Small, Super, Fire };
    enum class ActionState { Normal, Growing, PoweringFire, Shrinking, FlagSlide, WalkToCastle, Dead };

    explicit MarioPlayer(const QPointF &spawnBottomLeft)
        : m_spawnBottomLeft(spawnBottomLeft)
    {
        setTag(QStringLiteral("player"));
        setZValue(10);
        collider()->setLayer(LayerPlayer);
        collider()->setMask(LayerEnemy | LayerPowerup | LayerGoal);
        resetToSmall();
    }

    void resetToSmall()
    {
        m_power = PowerState::Small;
        m_action = ActionState::Normal;
        m_vx = 0.0;
        m_vy = 0.0;
        m_onGround = false;
        m_facingRight = true;
        m_crouching = false;
        m_coyoteTimer = 0.0;
        m_fireCooldown = 0.0;
        m_hurtInvincible = 0.0;
        m_starTimer = 0.0;
        m_transitionTimer = 0.0;
        m_currentSpriteKey.clear();
        setOpacity(1.0);
        applySprite(QStringLiteral("mario_small_idle_r"), false);
        setPos(m_spawnBottomLeft.x(), m_spawnBottomLeft.y() - pixmap().height());
        updateColliderForCurrentPose();
    }

    PowerState powerState() const { return m_power; }
    ActionState actionState() const { return m_action; }
    bool isTransitioning() const
    {
        return m_action == ActionState::Growing
            || m_action == ActionState::PoweringFire
            || m_action == ActionState::Shrinking;
    }
    bool isBigOrFire() const { return m_power != PowerState::Small; }
    bool hasFirePower() const { return m_power == PowerState::Fire; }
    bool isStarInvincible() const { return m_starTimer > 0.0; }
    bool isHurtInvincible() const { return m_hurtInvincible > 0.0; }

    qreal vx() const { return m_vx; }
    qreal vy() const { return m_vy; }
    void setVx(qreal v) { m_vx = v; }
    void setVy(qreal v) { m_vy = v; }
    bool isOnGround() const { return m_onGround; }
    void setOnGround(bool g) { m_onGround = g; }
    bool isFacingRight() const { return m_facingRight; }

    bool canShootFireball() const { return m_action == ActionState::Normal && m_power == PowerState::Fire && m_fireCooldown <= 0.0; }
    void triggerFireCooldown() { m_fireCooldown = 0.25; }

    void upgradeToSuper()
    {
        if (m_power == PowerState::Small) {
            m_power = PowerState::Super;
            m_action = ActionState::Growing;
            m_transitionTimer = 0.64;
            m_transitionFootY = y() + pixmap().height();
            m_vx = 0.0;
            m_vy = 0.0;
        }
    }

    void upgradeToFire()
    {
        m_power = PowerState::Fire;
        m_action = ActionState::PoweringFire;
        m_transitionTimer = 0.54;
        m_transitionFootY = y() + pixmap().height();
        m_vx = 0.0;
        m_vy = 0.0;
    }

    void activateStar(double seconds = 10.0)
    {
        m_starTimer = seconds;
    }

    // Returns true if Mario died (was Small), false if shrinking from Big/Fire -> Small
    bool takeDamage()
    {
        if (isBigOrFire()) {
            m_power = PowerState::Small;
            m_action = ActionState::Shrinking;
            m_transitionTimer = 0.64;
            m_transitionFootY = y() + pixmap().height();
            m_hurtInvincible = 2.2;
            m_vx = 0.0;
            m_vy = 0.0;
            return false;
        }
        startDeath();
        return true;
    }

    void startDeath()
    {
        m_action = ActionState::Dead;
        m_vx = 0.0;
        m_vy = -680.0;
        collider()->setEnabled(false);
        applySprite(QStringLiteral("mario_small_dead"), false);
    }

    void startFlagSlide(qreal poleX)
    {
        m_action = ActionState::FlagSlide;
        m_vx = 0.0;
        m_vy = 240.0;
        m_facingRight = true;
        m_crouching = false;
        setX(poleX - pixmap().width() + 18.0);
        applySprite(prefix() + QStringLiteral("_flag1_r"), true);
    }

    void startWalkToCastle()
    {
        m_action = ActionState::WalkToCastle;
        m_vx = 140.0;
        m_vy = 0.0;
        m_facingRight = true;
        m_onGround = true;
    }

    void updateTimersAndInput(double dt, GameView *view, const QVector<QPointer<WorldBlock>> &solids)
    {
        if (m_fireCooldown > 0.0) {
            m_fireCooldown -= dt;
        }
        if (m_starTimer > 0.0) {
            m_starTimer -= dt;
        }

        // Classic NES bottom-anchored grow / fire / shrink transition animations!
        if (m_action == ActionState::Growing) {
            m_transitionTimer -= dt;
            static const char *kGrowSeq[] = {
                "mario_small_idle_", "mario_mid_", "mario_small_idle_",
                "mario_mid_", "mario_big_idle_", "mario_mid_", "mario_big_idle_"
            };
            const int idx = MathCustom::clamp(static_cast<int>((0.64 - m_transitionTimer) / 0.09), 0, 6);
            applySpriteAnchoredToFoot(QLatin1String(kGrowSeq[idx]) + dirSuffix(), m_transitionFootY);
            if (m_transitionTimer <= 0.0) {
                m_action = ActionState::Normal;
                applySpriteAnchoredToFoot(QStringLiteral("mario_big_idle_") + dirSuffix(), m_transitionFootY);
                updateColliderForCurrentPose();
            }
            return;
        }

        if (m_action == ActionState::PoweringFire) {
            m_transitionTimer -= dt;
            const bool fireFrame = (static_cast<int>(m_transitionTimer * 18.0) % 2) == 0;
            const QString key = (fireFrame ? QStringLiteral("mario_fire_idle_") : QStringLiteral("mario_big_idle_")) + dirSuffix();
            applySpriteAnchoredToFoot(key, m_transitionFootY);
            if (m_transitionTimer <= 0.0) {
                m_action = ActionState::Normal;
                applySpriteAnchoredToFoot(QStringLiteral("mario_fire_idle_") + dirSuffix(), m_transitionFootY);
                updateColliderForCurrentPose();
            }
            return;
        }

        if (m_action == ActionState::Shrinking) {
            m_transitionTimer -= dt;
            static const char *kShrinkSeq[] = {
                "mario_big_idle_", "mario_mid_", "mario_small_idle_",
                "mario_mid_", "mario_small_idle_", "mario_mid_", "mario_small_idle_"
            };
            const int idx = MathCustom::clamp(static_cast<int>((0.64 - m_transitionTimer) / 0.09), 0, 6);
            applySpriteAnchoredToFoot(QLatin1String(kShrinkSeq[idx]) + dirSuffix(), m_transitionFootY);
            setOpacity((idx % 2 == 0) ? 0.55 : 1.0);
            if (m_transitionTimer <= 0.0) {
                m_action = ActionState::Normal;
                applySpriteAnchoredToFoot(QStringLiteral("mario_small_idle_") + dirSuffix(), m_transitionFootY);
                updateColliderForCurrentPose();
            }
            return;
        }

        if (m_hurtInvincible > 0.0) {
            m_hurtInvincible -= dt;
            setOpacity(static_cast<int>(m_hurtInvincible * 18.0) % 2 == 0 ? 0.35 : 1.0);
        } else {
            setOpacity(1.0);
        }

        if (m_action == ActionState::Dead) {
            m_vy += kGravity * 0.8 * dt;
            moveBy(0.0, m_vy * dt);
            return;
        }
        if (m_action == ActionState::FlagSlide) {
            m_animAcc += dt;
            const int f = (static_cast<int>(m_animAcc * 8.0) % 2) + 1;
            applySprite(prefix() + QStringLiteral("_flag%1_r").arg(f), false);
            return;
        }
        if (m_action == ActionState::WalkToCastle) {
            m_animAcc += dt;
            const int f = (static_cast<int>(m_animAcc * 10.0) % 3) + 1;
            applySprite(prefix() + QStringLiteral("_walk%1_r").arg(f), true);
            return;
        }

        const bool left  = view && (view->isKeyPressed(Qt::Key_A) || view->isKeyPressed(Qt::Key_Left));
        const bool right = view && (view->isKeyPressed(Qt::Key_D) || view->isKeyPressed(Qt::Key_Right));
        const bool down  = view && (view->isKeyPressed(Qt::Key_S) || view->isKeyPressed(Qt::Key_Down));
        const bool sprint = view && (view->isKeyPressed(Qt::Key_Shift) || view->isKeyPressed(Qt::Key_J) || view->isKeyPressed(Qt::Key_F));
        const bool jump  = view && (view->isKeyPressed(Qt::Key_W)
                                    || view->isKeyPressed(Qt::Key_Up)
                                    || view->isKeyPressed(Qt::Key_Space));

        const bool wantCrouch = down && m_onGround && isBigOrFire();
        if (wantCrouch != m_crouching) {
            bool canSwitch = true;
            if (!wantCrouch && m_crouching) {
                // Verify standing head clearance before uncrouching under a 1-tile ceiling!
                const qreal footY = y() + pixmap().height();
                const QRectF standBox(x() + 8.0, footY - 88.0, 32.0, 88.0);
                for (const QPointer<WorldBlock> &s : solids) {
                    if (s && s->isEntityActive() && s->isSolidForSideAndTop()
                        && standBox.intersects(s->collider()->worldBounds())) {
                        canSwitch = false;
                        break;
                    }
                }
            }
            if (canSwitch) {
                const qreal footY = y() + pixmap().height();
                m_crouching = wantCrouch;
                updateNormalSprite(0.0, false);
                setY(footY - pixmap().height());
                updateColliderForCurrentPose();
            }
        }

        const qreal maxSpeed = sprint ? 420.0 : 300.0;
        const qreal accel = m_onGround ? 1850.0 : 1250.0;
        const qreal friction = m_onGround ? 2100.0 : 350.0;

        bool skidding = false;
        if (!m_crouching && left && !right) {
            if (m_vx > 60.0 && m_onGround) {
                skidding = true;
            }
            m_vx = std::max(-maxSpeed, m_vx - accel * dt);
            m_facingRight = false;
        } else if (!m_crouching && right && !left) {
            if (m_vx < -60.0 && m_onGround) {
                skidding = true;
            }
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
            m_coyoteTimer = 0.09;
        } else if (m_coyoteTimer > 0.0) {
            m_coyoteTimer -= dt;
        }

        if (jump && !m_jumpHeld && m_coyoteTimer > 0.0) {
            // Authentic NES jump height: ~4.4 tiles standing (clears 4-tile pipes), ~5.3 tiles sprinting
            const qreal speedBoost = std::min<qreal>(std::abs(m_vx) * 0.24, 100.0);
            m_vy = -(940.0 + speedBoost);
            m_onGround = false;
            m_coyoteTimer = 0.0;
        }
        m_jumpHeld = jump;

        // Variable jump height (release jump early for classic Mario short hop)
        if (!jump && m_vy < -340.0) {
            m_vy += kGravity * 1.15 * dt;
        }

        m_vy = std::min<qreal>(m_vy + kGravity * dt, 980.0);

        updateNormalSprite(dt, skidding);
    }

private:
    QString prefix() const
    {
        if (m_starTimer > 0.0) {
            const bool flashFire = (static_cast<int>(m_starTimer * 16.0) % 2) == 0;
            if (m_power == PowerState::Small) {
                return QStringLiteral("mario_small");
            }
            return flashFire ? QStringLiteral("mario_fire") : QStringLiteral("mario_big");
        }
        switch (m_power) {
        case PowerState::Small: return QStringLiteral("mario_small");
        case PowerState::Super: return QStringLiteral("mario_big");
        case PowerState::Fire:  return QStringLiteral("mario_fire");
        }
        return QStringLiteral("mario_small");
    }

    QString dirSuffix() const { return m_facingRight ? QStringLiteral("r") : QStringLiteral("l"); }

    void applySprite(const QString &key, bool preserveBottom)
    {
        if (key == m_currentSpriteKey) {
            return;
        }
        auto pix = ResourceManager::instance().pixmap(key);
        if (!pix || pix->isNull()) {
            return;
        }
        const bool hadPixmap = !pixmap().isNull();
        const qreal oldBottom = y() + pixmap().height();
        m_currentSpriteKey = key;
        setSharedPixmap(pix);
        if (preserveBottom && hadPixmap) {
            setY(oldBottom - pix->height());
        }
    }

    void applySpriteAnchoredToFoot(const QString &key, qreal footY)
    {
        if (key != m_currentSpriteKey) {
            auto pix = ResourceManager::instance().pixmap(key);
            if (!pix || pix->isNull()) {
                return;
            }
            m_currentSpriteKey = key;
            setSharedPixmap(pix);
        }
        setY(footY - pixmap().height());
    }

    void updateColliderForCurrentPose()
    {
        // Fixed horizontal width (32px centered inside 48px sprite) so walking NEVER jitters!
        if (!isBigOrFire()) {
            setRectCollider(QRectF(8.0, 6.0, 32.0, 42.0));
        } else if (m_crouching) {
            setRectCollider(QRectF(8.0, 6.0, 32.0, 60.0));
        } else {
            setRectCollider(QRectF(8.0, 8.0, 32.0, 88.0));
        }
    }

    void updateNormalSprite(double dt, bool skidding)
    {
        const QString p = prefix();
        const QString d = dirSuffix();
        if (m_crouching && isBigOrFire()) {
            applySprite(p + QStringLiteral("_crouch_") + d, true);
        } else if (!m_onGround) {
            applySprite(p + QStringLiteral("_jump_") + d, true);
        } else if (skidding) {
            applySprite(p + QStringLiteral("_skid_") + d, true);
        } else if (std::abs(m_vx) > 15.0) {
            m_animAcc += dt * (std::abs(m_vx) / 220.0);
            const int f = (static_cast<int>(m_animAcc * 10.0) % 3) + 1;
            applySprite(p + QStringLiteral("_walk%1_%2").arg(f).arg(d), true);
        } else {
            m_animAcc = 0.0;
            applySprite(p + QStringLiteral("_idle_") + d, true);
        }
    }

    QPointF m_spawnBottomLeft;
    PowerState m_power = PowerState::Small;
    ActionState m_action = ActionState::Normal;
    QString m_currentSpriteKey;
    qreal m_vx = 0.0;
    qreal m_vy = 0.0;
    bool m_onGround = false;
    bool m_facingRight = true;
    bool m_crouching = false;
    bool m_jumpHeld = false;
    double m_coyoteTimer = 0.0;
    double m_animAcc = 0.0;
    double m_fireCooldown = 0.0;
    double m_hurtInvincible = 0.0;
    double m_starTimer = 0.0;
    double m_transitionTimer = 0.0;
    qreal m_transitionFootY = 0.0;
};

// ============================================================================
// World 1-1 GameScene: Authentic Super Mario Bros. Level 1-1
// ============================================================================
class World11Scene : public GameScene
{
    Q_OBJECT
public:
    explicit World11Scene(GameView *view, QObject *parent = nullptr)
        : GameScene(parent)
        , m_view(view)
        , m_levelTimer(new TimeTool(this))
        , m_fireballPool(
              [this]() {
                  auto *fb = new FireballItem();
                  spawnItem(fb);
                  m_fireballs.append(fb);
                  return fb;
              },
              nullptr,
              [](FireballItem *fb) {
                  fb->stop();
                  fb->setVisible(false);
                  fb->setEntityActive(false);
              },
              10)
    {
        setSceneRect(0, 0, kWorldWidth, kWorldHeight);
        setBackgroundBrush(QColor(107, 140, 255)); // Classic NES World 1-1 Sky Blue
        setDynamicSceneOptimization(true); // NoIndex for fast moving entities
        setMaxDeltaTime(0.033);

        m_worldBg = ResourceManager::instance().pixmap(QStringLiteral("world_1_1_bg"));

        connect(m_levelTimer, &TimeTool::timeEnd, this, [this]() {
            if (!m_courseClear && !m_gameOver && m_player && m_player->actionState() == MarioPlayer::ActionState::Normal) {
                m_player->startDeath();
                m_deathDelay = 1.6;
            }
        });

        collisionSystem().setOnCollisionEnter([this](GameGraphicsItem *a, GameGraphicsItem *b) {
            handleCollision(a, b);
        });

        buildWorld11();
    }

    bool isCourseClear() const { return m_courseClear; }
    bool isGameOver() const { return m_gameOver; }
    int score() const { return m_score; }
    int coins() const { return m_coins; }
    int lives() const { return m_lives; }
    MarioPlayer *player() const { return m_player; }
    const QVector<QPointer<WorldBlock>> &solids() const { return m_solids; }
    const QVector<QPointer<EnemyItem>> &enemies() const { return m_enemies; }

    void panCameraTowards(qreal targetX, qreal maxDelta)
    {
        if (!m_view) {
            return;
        }
        const qreal clamped = MathCustom::clamp(targetX, 0.0, static_cast<qreal>(kWorldWidth - kViewWidth));
        if (clamped > m_cameraX) {
            m_cameraX = std::floor(std::min(clamped, m_cameraX + maxDelta));
            m_view->setSceneRect(m_cameraX, 0.0, kViewWidth, kViewHeight);
        }
    }

    void restartGame()
    {
        m_score = 0;
        m_coins = 0;
        m_lives = 3;
        m_courseClear = false;
        m_gameOver = false;
        m_respawnScheduled = false;
        m_cameraX = 0.0;
        m_deathDelay = 0.0;
        setPaused(false);
        rebuildLevelEntities();
    }

    void respawnAfterDeath()
    {
        m_respawnScheduled = false;
        --m_lives;
        if (m_lives <= 0) {
            m_gameOver = true;
            m_levelTimer->stop();
            return;
        }
        m_cameraX = 0.0;
        m_deathDelay = 0.0;
        rebuildLevelEntities();
    }

protected:
    void onBeforeUpdate(double dt) override
    {
        const bool rPressed = m_view && m_view->isKeyPressed(Qt::Key_R);
        if (rPressed && !m_restartHeld) {
            m_restartHeld = true;
            QTimer::singleShot(0, this, &World11Scene::restartGame);
            return;
        }
        if (!rPressed) {
            m_restartHeld = false;
        }

        if (m_gameOver || m_courseClear || !m_player) {
            return;
        }

        // Fireball shooting via ObjectPool<FireballItem> (when Fire Mario!)
        const bool firePressed = m_view && (m_view->isKeyPressed(Qt::Key_J) || m_view->isKeyPressed(Qt::Key_F));
        if (firePressed && !m_fireHeld && m_player->canShootFireball()) {
            if (auto *fb = m_fireballPool.acquire()) {
                const QPointF muzzle = m_player->pos()
                    + QPointF(m_player->isFacingRight() ? m_player->pixmap().width() - 6.0 : -18.0, 26.0);
                fb->launch(muzzle, m_player->isFacingRight(), [this](FireballItem *done) {
                    m_fireballPool.release(done);
                });
                m_player->triggerFireCooldown();
            }
        }
        m_fireHeld = firePressed;

        m_player->updateTimersAndInput(dt, m_view.data(), m_solids);
    }

    void onAfterUpdate(double dt) override
    {
        if (m_gameOver || !m_player) {
            return;
        }

        // Freeze world while Mario plays classic grow / fire / shrink transition!
        if (m_player->isTransitioning()) {
            return;
        }

        // Handle death sequence
        if (m_player->actionState() == MarioPlayer::ActionState::Dead) {
            m_deathDelay -= dt;
            if (m_deathDelay <= 0.0 && !m_respawnScheduled) {
                m_respawnScheduled = true;
                QTimer::singleShot(0, this, &World11Scene::respawnAfterDeath);
            }
            return;
        }

        // Handle flagpole slide & castle walk finale
        if (m_player->actionState() == MarioPlayer::ActionState::FlagSlide) {
            panCameraTowards(kWorldWidth - kViewWidth, 240.0 * dt);
            const qreal targetY = tileY(1) - m_player->pixmap().height();
            m_player->setY(std::min(targetY, m_player->y() + 260.0 * dt));
            if (m_goalFlag) {
                const qreal flagBottom = tileY(1) - kTile;
                m_goalFlag->setY(std::min(flagBottom, m_goalFlag->y() + 260.0 * dt));
            }
            if (m_player->y() >= targetY - 1.0) {
                m_player->setX(tileX(198) + kTile + 4.0);
                m_player->setY(kGroundY - m_player->pixmap().height());
                m_player->startWalkToCastle();
            }
            return;
        }

        if (m_player->actionState() == MarioPlayer::ActionState::WalkToCastle) {
            panCameraTowards(kWorldWidth - kViewWidth, 240.0 * dt);
            if (m_goalFlag) {
                const qreal flagBottom = tileY(1) - kTile;
                m_goalFlag->setY(std::min(flagBottom, m_goalFlag->y() + 260.0 * dt));
            }
            const qreal castleDoorX = tileX(204) + 8.0;
            m_player->moveBy(145.0 * dt, 0.0);
            if (m_player->x() >= castleDoorX) {
                m_player->setVisible(false);
                m_courseClear = true;
                const int timeBonus = std::max(0, m_levelTimer->getTime()) * 10;
                m_score += timeBonus;
                m_levelTimer->stop();
            }
            return;
        }

        // Normal gameplay physics
        resolvePlayerSolids(dt);

        // Wake & update enemies, powerups, pooled fireballs
        const qreal cameraRight = m_cameraX + kViewWidth;
        for (const QPointer<EnemyItem> &e : std::as_const(m_enemies)) {
            if (e && e->isEntityActive()) {
                e->wakeIfNear(cameraRight);
                e->stepWithSolids(dt, m_solids);
            }
        }
        for (const QPointer<PowerupItem> &p : std::as_const(m_powerups)) {
            if (p && p->isEntityActive()) {
                p->stepWithSolids(dt, m_solids);
            }
        }
        for (const QPointer<FireballItem> &fb : std::as_const(m_fireballs)) {
            if (fb && fb->isEntityActive()) {
                fb->stepWithSolids(dt, m_solids);
            }
        }

        // Pit death check
        if (m_player->y() > kWorldHeight + 40.0) {
            m_player->startDeath();
            m_deathDelay = 1.2;
            return;
        }

        // Flicker-free integer camera: setSceneRect avoids QGraphicsView::centerOn() scrollbar blitting!
        if (m_view) {
            const qreal desiredCamX = MathCustom::clamp(
                std::floor(m_player->x() - kViewWidth * 0.40),
                0.0,
                static_cast<qreal>(kWorldWidth - kViewWidth));
            if (desiredCamX > m_cameraX) {
                m_cameraX = desiredCamX;
                m_view->setSceneRect(m_cameraX, 0.0, kViewWidth, kViewHeight);
            }
            // Prevent Mario from walking off the left edge of the camera
            if (m_player->x() < m_cameraX) {
                m_player->setX(m_cameraX);
                if (m_player->vx() < 0.0) {
                    m_player->setVx(0.0);
                }
            }
        }
    }

    void drawBackground(QPainter *painter, const QRectF &rect) override
    {
        painter->fillRect(rect, QColor(107, 140, 255));
        if (m_worldBg && !m_worldBg->isNull()) {
            const QRect aligned = rect.toAlignedRect().intersected(m_worldBg->rect());
            if (!aligned.isEmpty()) {
                painter->drawPixmap(aligned, *m_worldBg, aligned);
            }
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

        // Retro NES-style top HUD
        const int vpW = m_view->viewport()->width();
        const int vpH = m_view->viewport()->height();
        painter->fillRect(0, 0, vpW, 54, QColor(0, 0, 0, 120));

        painter->setFont(retroMonoFont(12));
        painter->setPen(Qt::white);

        const QString powerLabel = !m_player ? QStringLiteral("SMALL")
            : (m_player->isStarInvincible() ? QStringLiteral("STAR!")
            : (m_player->powerState() == MarioPlayer::PowerState::Fire ? QStringLiteral("FIRE")
            : (m_player->powerState() == MarioPlayer::PowerState::Super ? QStringLiteral("SUPER")
                                                                        : QStringLiteral("SMALL"))));

        painter->drawText(24,  22, QStringLiteral("MARIO"));
        painter->drawText(24,  42, QStringLiteral("%1").arg(m_score, 6, 10, QLatin1Char('0')));

        painter->drawText(170, 22, QStringLiteral("COINS"));
        painter->drawText(170, 42, QStringLiteral("x%1").arg(m_coins, 2, 10, QLatin1Char('0')));

        painter->drawText(300, 22, QStringLiteral("WORLD"));
        painter->drawText(300, 42, QStringLiteral("1-1"));

        painter->drawText(430, 22, QStringLiteral("TIME"));
        painter->drawText(430, 42, QStringLiteral("%1").arg(std::max(0, m_levelTimer->getTime()), 3, 10, QLatin1Char('0')));

        painter->drawText(550, 22, QStringLiteral("LIVES"));
        painter->drawText(550, 42, QStringLiteral("x%1").arg(m_lives));

        painter->drawText(665, 22, QStringLiteral("POWER"));
        painter->drawText(665, 42, powerLabel);

        painter->drawText(795, 22, QStringLiteral("FPS / POOL"));
        painter->drawText(795, 42, QStringLiteral("%1 / %2/%3")
                                       .arg(static_cast<int>(m_view->currentFps()))
                                       .arg(m_fireballPool.activeCount())
                                       .arg(m_fireballPool.totalCount()));

        // Subtle controls strip at bottom
        painter->fillRect(0, vpH - 26, vpW, 26, QColor(0, 0, 0, 115));
        painter->setFont(QFont(QStringLiteral("Sans"), 10));
        painter->setPen(QColor(255, 255, 255, 230));
        painter->drawText(16, vpH - 8,
                          QStringLiteral("Move: A/D or Arrows | Jump: Space/W/Up | Sprint/Fire: Shift/J/F | Restart: R   [World 1-1 Secrets: Hidden 1-UP @ Tile 64, Star @ Tile 101]"));

        if (m_courseClear || m_gameOver) {
            const QRect vp = m_view->viewport()->rect();
            painter->fillRect(vp, QColor(0, 0, 0, 145));
            painter->setFont(retroMonoFont(32));
            painter->setPen(m_courseClear ? QColor(255, 226, 66) : QColor(255, 88, 88));
            painter->drawText(vp.adjusted(0, -48, 0, -48), Qt::AlignCenter,
                              m_courseClear ? QStringLiteral("WORLD 1-1 CLEAR!") : QStringLiteral("GAME OVER"));
            painter->setFont(retroMonoFont(15));
            painter->setPen(Qt::white);
            painter->drawText(vp.adjusted(0, 18, 0, 18), Qt::AlignCenter,
                              QStringLiteral("FINAL SCORE: %1   |   COINS: %2   |   PRESS R TO PLAY AGAIN")
                                  .arg(m_score)
                                  .arg(m_coins));
        }

        painter->restore();
    }

private:
    void rebuildLevelEntities()
    {
        m_fireballPool.releaseAll();
        const auto all = entities();
        for (GameGraphicsItem *item : all) {
            const bool isPooledFireball = (item && item->tag() == QStringLiteral("fireball"));
            destroyItem(item, !isPooledFireball);
        }
        collisionSystem().clear();
        m_solids.clear();
        m_enemies.clear();
        m_powerups.clear();
        m_fireballs.clear();
        m_goalFlag = nullptr;
        m_player = nullptr;
        m_fireballPool.clear();
        buildWorld11();
        if (m_view) {
            m_view->setSceneRect(0.0, 0.0, kViewWidth, kViewHeight);
        }
    }

    void addSolidRect(qreal x, qreal y, qreal w, qreal h)
    {
        auto *b = WorldBlock::makeSolidRect(QRectF(x, y, w, h));
        spawnItem(b);
        m_solids.append(b);
    }

    void addBlock(int col, int rowsAboveGround, WorldBlock::Kind kind,
                  WorldBlock::Content content = WorldBlock::Content::None)
    {
        auto *b = new WorldBlock(kind, content, QPointF(tileX(col), tileY(rowsAboveGround)));
        spawnItem(b);
        m_solids.append(b);
    }

    void addEnemy(EnemyItem::Kind kind, double col, int rowsAboveGround = 1)
    {
        const qreal height = (kind == EnemyItem::Kind::Koopa) ? 72.0 : static_cast<qreal>(kTile);
        const qreal y = kGroundY - (rowsAboveGround - 1) * kTile - height;
        auto *e = new EnemyItem(kind, QPointF(tileX(col), y));
        spawnItem(e);
        m_enemies.append(e);
    }

    void buildWorld11()
    {
        // 1. Ground segments (4 sections separated by the 3 authentic World 1-1 pits)
        addSolidRect(tileX(0),   kGroundY, tileX(69),      72.0);
        addSolidRect(tileX(71),  kGroundY, tileX(86 - 71), 72.0);
        addSolidRect(tileX(89),  kGroundY, tileX(153 - 89), 72.0);
        addSolidRect(tileX(155), kGroundY, tileX(212 - 155), 72.0);

        // 2. All 6 iconic World 1-1 Warp Pipes (exact alignment with level_1.png!)
        addSolidRect(tileX(28),  tileY(2), kTile * 2, kTile * 2);
        addSolidRect(tileX(38),  tileY(3), kTile * 2, kTile * 3);
        addSolidRect(tileX(46),  tileY(4), kTile * 2, kTile * 4);
        addSolidRect(tileX(57),  tileY(4), kTile * 2, kTile * 4);
        addSolidRect(tileX(163), tileY(2), kTile * 2, kTile * 2);
        addSolidRect(tileX(179), tileY(2), kTile * 2, kTile * 2);

        // 3. All 5 iconic World 1-1 Staircases + Flagpole base block
        for (int i = 0; i < 4; ++i) {
            addSolidRect(tileX(134 + i), tileY(i + 1), kTile, kTile * (i + 1));
            addSolidRect(tileX(140 + i), tileY(4 - i), kTile, kTile * (4 - i));
        }
        for (int i = 0; i < 4; ++i) {
            addSolidRect(tileX(148 + i), tileY(i + 1), kTile, kTile * (i + 1));
        }
        addSolidRect(tileX(152), tileY(4), kTile, kTile * 4);
        for (int i = 0; i < 4; ++i) {
            addSolidRect(tileX(155 + i), tileY(4 - i), kTile, kTile * (4 - i));
        }
        for (int i = 0; i < 8; ++i) {
            addSolidRect(tileX(181 + i), tileY(i + 1), kTile, kTile * (i + 1));
        }
        addSolidRect(tileX(189), tileY(8), kTile, kTile * 8);
        addSolidRect(tileX(198), tileY(1), kTile, kTile); // Flagpole base block

        // 4. All 12 Question Blocks + 1 Secret Hidden 1-UP Block + All 31 Bricks (World 1-1 exact!)
        addBlock(16, 4, WorldBlock::Kind::Question, WorldBlock::Content::Coin);

        addBlock(20, 4, WorldBlock::Kind::Brick);
        addBlock(21, 4, WorldBlock::Kind::Question, WorldBlock::Content::Powerup);
        addBlock(22, 4, WorldBlock::Kind::Brick);
        addBlock(23, 4, WorldBlock::Kind::Question, WorldBlock::Content::Coin);
        addBlock(24, 4, WorldBlock::Kind::Brick);
        addBlock(22, 8, WorldBlock::Kind::Question, WorldBlock::Content::Coin);

        // Classic World 1-1 Hidden 1-UP Block!
        addBlock(64, 5, WorldBlock::Kind::HiddenOneUp, WorldBlock::Content::OneUp);

        addBlock(77, 4, WorldBlock::Kind::Brick);
        addBlock(78, 4, WorldBlock::Kind::Question, WorldBlock::Content::Powerup);
        addBlock(79, 4, WorldBlock::Kind::Brick);
        for (int c = 80; c <= 87; ++c) {
            addBlock(c, 8, WorldBlock::Kind::Brick);
        }

        for (int c = 91; c <= 93; ++c) {
            addBlock(c, 8, WorldBlock::Kind::Brick);
        }
        addBlock(94, 8, WorldBlock::Kind::Question, WorldBlock::Content::Coin);
        addBlock(94, 4, WorldBlock::Kind::Brick,    WorldBlock::Content::MultiCoin);

        addBlock(100, 4, WorldBlock::Kind::Brick);
        addBlock(101, 4, WorldBlock::Kind::Brick,    WorldBlock::Content::Star);

        addBlock(106, 4, WorldBlock::Kind::Question, WorldBlock::Content::Coin);
        addBlock(109, 4, WorldBlock::Kind::Question, WorldBlock::Content::Coin);
        addBlock(112, 4, WorldBlock::Kind::Question, WorldBlock::Content::Coin);
        addBlock(109, 8, WorldBlock::Kind::Question, WorldBlock::Content::Powerup);

        addBlock(118, 4, WorldBlock::Kind::Brick);
        for (int c = 121; c <= 123; ++c) {
            addBlock(c, 8, WorldBlock::Kind::Brick);
        }

        addBlock(128, 8, WorldBlock::Kind::Brick);
        addBlock(129, 8, WorldBlock::Kind::Question, WorldBlock::Content::Coin);
        addBlock(130, 8, WorldBlock::Kind::Question, WorldBlock::Content::Coin);
        addBlock(131, 8, WorldBlock::Kind::Brick);
        addBlock(129, 4, WorldBlock::Kind::Brick);
        addBlock(130, 4, WorldBlock::Kind::Brick);

        addBlock(168, 4, WorldBlock::Kind::Brick);
        addBlock(169, 4, WorldBlock::Kind::Brick);
        addBlock(170, 4, WorldBlock::Kind::Question, WorldBlock::Content::Coin);
        addBlock(171, 4, WorldBlock::Kind::Brick);

        // 5. Authentic World 1-1 Flagpole, Finial, and Descending Flag at tile 198
        auto &rm = ResourceManager::instance();
        const qreal poleX = tileX(198) + 21.0;
        for (int r = 2; r <= 10; ++r) {
            auto *seg = new GameGraphicsItem();
            seg->setSharedPixmap(rm.pixmap(QStringLiteral("pole_seg")));
            seg->setPos(poleX, tileY(r));
            seg->setZValue(3);
            spawnItem(seg);
        }
        auto *finial = new GameGraphicsItem();
        finial->setSharedPixmap(rm.pixmap(QStringLiteral("pole_finial")));
        finial->setPos(poleX - 9.0, tileY(10) - 24.0);
        finial->setZValue(4);
        spawnItem(finial);

        m_goalFlag = new GameGraphicsItem();
        m_goalFlag->setSharedPixmap(rm.pixmap(QStringLiteral("goal_flag")));
        m_goalFlag->setPos(poleX - 42.0, tileY(10) + 6.0);
        m_goalFlag->setZValue(4);
        spawnItem(m_goalFlag);

        auto *goalTrigger = new GameGraphicsItem();
        goalTrigger->setPos(poleX - 6.0, tileY(10));
        goalTrigger->setRectCollider(QRectF(0.0, 0.0, 18.0, kTile * 9));
        goalTrigger->collider()->setLayer(LayerGoal);
        goalTrigger->collider()->setMask(LayerPlayer);
        goalTrigger->collider()->setTrigger(true);
        goalTrigger->setTag(QStringLiteral("goal"));
        spawnItem(goalTrigger);

        // 6. All 16 Goombas + 1 Green Koopa Troopa at authentic World 1-1 spots
        addEnemy(EnemyItem::Kind::Goomba, 22.0);
        addEnemy(EnemyItem::Kind::Goomba, 40.0);
        addEnemy(EnemyItem::Kind::Goomba, 51.0);
        addEnemy(EnemyItem::Kind::Goomba, 52.5);
        addEnemy(EnemyItem::Kind::Goomba, 80.0, 9); // On top of the high brick bridge!
        addEnemy(EnemyItem::Kind::Goomba, 82.0, 9);
        addEnemy(EnemyItem::Kind::Goomba, 97.0);
        addEnemy(EnemyItem::Kind::Goomba, 98.5);
        addEnemy(EnemyItem::Kind::Koopa,  107.0);
        addEnemy(EnemyItem::Kind::Goomba, 114.0);
        addEnemy(EnemyItem::Kind::Goomba, 115.5);
        addEnemy(EnemyItem::Kind::Goomba, 124.0);
        addEnemy(EnemyItem::Kind::Goomba, 125.5);
        addEnemy(EnemyItem::Kind::Goomba, 128.0);
        addEnemy(EnemyItem::Kind::Goomba, 129.5);
        addEnemy(EnemyItem::Kind::Goomba, 174.0);
        addEnemy(EnemyItem::Kind::Goomba, 175.5);

        // 7. Prewarm Fireball ObjectPool
        m_fireballPool.prewarm(6);

        // 8. Spawn Mario at authentic start position (tile 2.5 on ground)
        m_player = new MarioPlayer(QPointF(tileX(2.5), kGroundY));
        spawnItem(m_player);

        // 9. Start classic 400-second World 1-1 countdown
        m_levelTimer->timeStart(400);
    }

    void spawnScorePopup(const QString &text, const QPointF &pos, const QColor &color = Qt::white)
    {
        spawnItem(new FloatingScoreItem(text, pos, color));
    }

    void knockEnemiesAboveBlock(WorldBlock *block)
    {
        const QRectF above = block->collider()->worldBounds().adjusted(-4, -22, 4, -40);
        for (const QPointer<EnemyItem> &e : std::as_const(m_enemies)) {
            if (e && e->isEntityActive() && !e->isDead() && e->collider()->worldBounds().intersects(above)) {
                e->knockOutFlipped(e->x() >= block->x() ? 1.0 : -1.0);
                m_score += 100;
                spawnScorePopup(QStringLiteral("100"), e->pos());
            }
        }
    }

    void handleBlockHit(WorldBlock *block)
    {
        knockEnemiesAboveBlock(block);

        bool shattered = false;
        const WorldBlock::Content spawned = block->hitFromBelow(m_player->isBigOrFire(), shattered);

        if (shattered) {
            m_score += 50;
            const QPointF p = block->pos();
            spawnItem(new BrickDebrisItem(p + QPointF(4,  4), -160.0, -560.0));
            spawnItem(new BrickDebrisItem(p + QPointF(24, 4),  160.0, -560.0));
            spawnItem(new BrickDebrisItem(p + QPointF(4, 24), -120.0, -380.0));
            spawnItem(new BrickDebrisItem(p + QPointF(24,24),  120.0, -380.0));
            block->setEntityActive(false);
            block->setVisible(false);
            destroyItem(block);
            return;
        }

        if (spawned == WorldBlock::Content::Coin) {
            ++m_coins;
            m_score += 200;
            if (m_coins >= 100) {
                m_coins -= 100;
                ++m_lives;
                spawnScorePopup(QStringLiteral("1UP!"), block->pos() + QPointF(0, -32), QColor(120, 255, 120));
            } else {
                spawnScorePopup(QStringLiteral("200"), block->pos() + QPointF(0, -24));
            }
            spawnItem(new PopCoinItem(block->pos() + QPointF(0, -kTile)));
        } else if (spawned == WorldBlock::Content::Powerup) {
            const auto pType = m_player->isBigOrFire()
                ? PowerupItem::Type::FireFlower
                : PowerupItem::Type::SuperMushroom;
            auto *pu = new PowerupItem(pType, block->pos());
            spawnItem(pu);
            m_powerups.append(pu);
        } else if (spawned == WorldBlock::Content::Star) {
            auto *pu = new PowerupItem(PowerupItem::Type::Star, block->pos());
            spawnItem(pu);
            m_powerups.append(pu);
        } else if (spawned == WorldBlock::Content::OneUp) {
            auto *pu = new PowerupItem(PowerupItem::Type::OneUpMushroom, block->pos());
            spawnItem(pu);
            m_powerups.append(pu);
        }
    }

    void resolvePlayerSolids(double dt)
    {
        // Horizontal move & solid pushback
        m_player->setX(MathCustom::clamp(m_player->x() + m_player->vx() * dt,
                                         m_cameraX,
                                         static_cast<qreal>(kWorldWidth - kTile)));
        QRectF pRect = m_player->collider()->worldBounds();
        for (const QPointer<WorldBlock> &s : std::as_const(m_solids)) {
            if (!s || !s->isEntityActive() || !s->isSolidForSideAndTop()) {
                continue;
            }
            const QRectF sRect = s->collider()->worldBounds();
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

        // Vertical move & landing / head-bonk resolution
        m_player->setOnGround(false);
        m_player->setY(m_player->y() + m_player->vy() * dt);
        pRect = m_player->collider()->worldBounds();

        // Pick closest block centered above Mario when jumping into two adjacent blocks
        WorldBlock *hitBlock = nullptr;
        qreal bestCenterDist = 1e9;

        for (const QPointer<WorldBlock> &s : std::as_const(m_solids)) {
            if (!s || !s->isEntityActive()) {
                continue;
            }
            const bool isHidden = !s->isSolidForSideAndTop();
            if (isHidden && m_player->vy() >= 0.0) {
                continue; // Hidden 1-UP block only triggers when jumping UP into it!
            }
            const QRectF sRect = s->collider()->worldBounds();
            if (pRect.intersects(sRect)) {
                if (m_player->vy() >= 0.0) {
                    m_player->setY(m_player->y() - (pRect.bottom() - sRect.top()));
                    m_player->setVy(0.0);
                    m_player->setOnGround(true);
                    pRect = m_player->collider()->worldBounds();
                } else {
                    const qreal dist = std::abs(pRect.center().x() - sRect.center().x());
                    if (dist < bestCenterDist) {
                        bestCenterDist = dist;
                        hitBlock = s.data();
                    }
                }
            }
        }

        if (hitBlock) {
            const QRectF sRect = hitBlock->collider()->worldBounds();
            m_player->setY(m_player->y() + (sRect.bottom() - pRect.top()));
            m_player->setVy(0.0);
            handleBlockHit(hitBlock);
        }
    }

    void handleCollision(GameGraphicsItem *a, GameGraphicsItem *b)
    {
        if (!a || !b || m_gameOver || m_courseClear) {
            return;
        }

        auto match = [&](const QString &t1, const QString &t2,
                         GameGraphicsItem *&out1, GameGraphicsItem *&out2) {
            if (a->tag() == t1 && b->tag() == t2) {
                out1 = a; out2 = b; return true;
            }
            if (a->tag() == t2 && b->tag() == t1) {
                out1 = b; out2 = a; return true;
            }
            return false;
        };

        GameGraphicsItem *first = nullptr;
        GameGraphicsItem *second = nullptr;

        // Player collects power-up
        if (match(QStringLiteral("player"), QStringLiteral("powerup"), first, second)) {
            auto *pu = static_cast<PowerupItem *>(second);
            switch (pu->powerupType()) {
            case PowerupItem::Type::SuperMushroom:
                m_player->upgradeToSuper();
                m_score += 1000;
                spawnScorePopup(QStringLiteral("1000"), pu->pos(), QColor(255, 230, 90));
                break;
            case PowerupItem::Type::FireFlower:
                m_player->upgradeToFire();
                m_score += 1000;
                spawnScorePopup(QStringLiteral("1000"), pu->pos(), QColor(255, 160, 60));
                break;
            case PowerupItem::Type::Star:
                m_player->activateStar(10.0);
                m_score += 1000;
                spawnScorePopup(QStringLiteral("STAR!"), pu->pos(), QColor(255, 255, 120));
                break;
            case PowerupItem::Type::OneUpMushroom:
                ++m_lives;
                spawnScorePopup(QStringLiteral("1UP!"), pu->pos(), QColor(120, 255, 120));
                break;
            }
            pu->setEntityActive(false);
            destroyItem(pu);
            return;
        }

        // Player grabs Goal Flagpole!
        if (match(QStringLiteral("player"), QStringLiteral("goal"), first, second)) {
            if (m_player->actionState() == MarioPlayer::ActionState::Normal) {
                const qreal heightRatio = MathCustom::clamp(
                    (tileY(1) - m_player->y()) / (kTile * 9.0), 0.0, 1.0);
                const int flagBonus = (heightRatio > 0.85) ? 5000
                                    : (heightRatio > 0.60) ? 2000
                                    : (heightRatio > 0.35) ? 800
                                                           : 400;
                m_score += flagBonus;
                spawnScorePopup(QString::number(flagBonus), m_player->pos() + QPointF(30, -10), QColor(255, 236, 96));
                m_player->startFlagSlide(tileX(198) + 21.0);
            }
            return;
        }

        // Player vs Enemy
        if (match(QStringLiteral("player"), QStringLiteral("enemy"), first, second)) {
            auto *enemy = static_cast<EnemyItem *>(second);
            if (enemy->isDead() || m_player->actionState() != MarioPlayer::ActionState::Normal) {
                return;
            }
            if (m_player->isStarInvincible()) {
                enemy->knockOutFlipped(m_player->isFacingRight() ? 1.0 : -1.0);
                m_score += 200;
                spawnScorePopup(QStringLiteral("200"), enemy->pos());
                return;
            }
            if (enemy->enemyState() == EnemyItem::State::ShellIdle) {
                enemy->kickShell(m_player->collider()->worldBounds().center().x());
                m_score += 400;
                spawnScorePopup(QStringLiteral("400"), enemy->pos());
                return;
            }

            const QRectF pRect = m_player->collider()->worldBounds();
            const QRectF eRect = enemy->collider()->worldBounds();
            const bool stomping = m_player->vy() > 0.0
                && (pRect.bottom() - eRect.top() <= 36.0 || pRect.center().y() < eRect.center().y());
            if (stomping) {
                enemy->stompFromAbove(pRect.center().x());
                m_player->setVy(-460.0);
                m_score += 100;
                spawnScorePopup(QStringLiteral("100"), enemy->pos());
            } else if (!m_player->isHurtInvincible()) {
                if (m_player->takeDamage()) {
                    m_deathDelay = 1.6;
                }
            }
            return;
        }

        // Fireball vs Enemy
        if (match(QStringLiteral("fireball"), QStringLiteral("enemy"), first, second)) {
            auto *fb = static_cast<FireballItem *>(first);
            auto *enemy = static_cast<EnemyItem *>(second);
            if (!enemy->isDead()) {
                fb->explode();
                enemy->knockOutFlipped(fb->x() < enemy->x() ? 1.0 : -1.0);
                m_score += 200;
                spawnScorePopup(QStringLiteral("200"), enemy->pos());
            }
            return;
        }

        // Enemy vs Enemy (sliding Koopa shell bowls over Goombas; walking enemies bounce off each other)
        if (a->tag() == QStringLiteral("enemy") && b->tag() == QStringLiteral("enemy")) {
            auto *e1 = static_cast<EnemyItem *>(a);
            auto *e2 = static_cast<EnemyItem *>(b);
            if (e1->isDead() || e2->isDead()) {
                return;
            }
            if (e1->enemyState() == EnemyItem::State::ShellSliding && e2->enemyState() != EnemyItem::State::ShellSliding) {
                e2->knockOutFlipped(e1->x() < e2->x() ? 1.0 : -1.0);
                const int pts = e1->nextShellComboScore();
                m_score += pts;
                spawnScorePopup(QString::number(pts), e2->pos(), QColor(255, 224, 96));
            } else if (e2->enemyState() == EnemyItem::State::ShellSliding && e1->enemyState() != EnemyItem::State::ShellSliding) {
                e1->knockOutFlipped(e2->x() < e1->x() ? 1.0 : -1.0);
                const int pts = e2->nextShellComboScore();
                m_score += pts;
                spawnScorePopup(QString::number(pts), e1->pos(), QColor(255, 224, 96));
            } else {
                e1->reverseDirection();
                e2->reverseDirection();
            }
        }
    }

    QPointer<GameView> m_view;
    TimeTool *m_levelTimer = nullptr;
    MarioPlayer *m_player = nullptr;
    GameGraphicsItem *m_goalFlag = nullptr;
    SharedPixmap m_worldBg;

    QVector<QPointer<WorldBlock>> m_solids;
    QVector<QPointer<EnemyItem>> m_enemies;
    QVector<QPointer<PowerupItem>> m_powerups;
    QVector<QPointer<FireballItem>> m_fireballs;
    ObjectPool<FireballItem> m_fireballPool;

    qreal m_cameraX = 0.0;
    int m_score = 0;
    int m_coins = 0;
    int m_lives = 3;
    bool m_courseClear = false;
    bool m_gameOver = false;
    bool m_respawnScheduled = false;
    bool m_restartHeld = false;
    bool m_fireHeld = false;
    double m_deathDelay = 0.0;
};

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    loadWorld11Assets();

    GameView view;
    view.setWindowTitle(QStringLiteral("Super Mario Bros. World 1-1 — QtGameGraphicsItem"));
    view.setFixedSize(kViewWidth, kViewHeight);
    view.applyPerformancePreset(GameView::PerformancePreset::DynamicAction);
    view.setRenderHint(QPainter::SmoothPixmapTransform, false); // Razor-sharp NES pixel art!
    view.setAlignment(Qt::AlignLeft | Qt::AlignTop);
    view.viewport()->setAttribute(Qt::WA_OpaquePaintEvent, true); // DrawBackground always paints full viewport; avoids erase-flash!

    World11Scene scene(&view);
    view.setScene(&scene);
    view.setSceneRect(0.0, 0.0, kViewWidth, kViewHeight);

    const QStringList args = app.arguments();

    // Optional --autoplay-verify [screenshot_dir] mode: plays World 1-1 using ONLY real QKeyEvents
    // to verify the level is 100% beatable from tile 2.5 to World 1-1 Clear!
    const int autoIdx = args.indexOf(QStringLiteral("--autoplay-verify"));
    if (autoIdx >= 0) {
        const QString shotDir = (autoIdx + 1 < args.size() && !args.at(autoIdx + 1).startsWith(QLatin1Char('-')))
            ? args.at(autoIdx + 1)
            : QString();
        view.show();

        auto setKey = [&view](int key, bool pressed) {
            if (view.isKeyPressed(key) == pressed) {
                return;
            }
            QKeyEvent evt(pressed ? QEvent::KeyPress : QEvent::KeyRelease, key, Qt::NoModifier);
            QCoreApplication::sendEvent(&view, &evt);
        };

        auto saveFrame = [&](const QString &name) {
            if (shotDir.isEmpty()) {
                return;
            }
            QImage img(kViewWidth, kViewHeight, QImage::Format_ARGB32);
            QPainter p(&img);
            view.render(&p);
            p.end();
            img.save(shotDir + QLatin1Char('/') + name);
        };

        bool tookGrowShot = false;
        bool tookFlagShot = false;
        int jumpHoldFrames = 0;
        int prevLives = scene.lives();
        int pauseAfterBonkFrames = 0;

        setKey(Qt::Key_D, true);
        setKey(Qt::Key_Shift, true);

        constexpr double dt = 1.0 / 60.0;
        for (int frame = 0; frame < 60 * 60; ++frame) { // up to 60 simulated seconds
            auto *mario = scene.player();
            if (!mario) {
                break;
            }
            if (scene.lives() != prevLives) {
                qInfo("  [frame %d] life lost -> lives=%d", frame, scene.lives());
                prevLives = scene.lives();
                jumpHoldFrames = 0;
                setKey(Qt::Key_Space, false);
            }
            if (mario->actionState() == MarioPlayer::ActionState::Dead) {
                static int lastDeadLog = -1000;
                if (frame - lastDeadLog > 90) {
                    qInfo("  [frame %d] Mario died at tile %.1f (y=%.1f)", frame, mario->x() / kTile, mario->y());
                    lastDeadLog = frame;
                }
            }

            if (mario->actionState() == MarioPlayer::ActionState::Growing && !tookGrowShot) {
                tookGrowShot = true;
                qInfo("  [frame %d] Mario GROWING at tile %.1f!", frame, mario->x() / kTile);
                saveFrame(QStringLiteral("autoplay_growing.png"));
            }
            if (mario->actionState() == MarioPlayer::ActionState::FlagSlide && !tookFlagShot) {
                tookFlagShot = true;
                qInfo("  [frame %d] Mario GRABBED FLAGPOLE at tile %.1f!", frame, mario->x() / kTile);
                saveFrame(QStringLiteral("autoplay_flagpole.png"));
            }

            // Release Space as soon as Mario begins descending so he can re-jump immediately on landing!
            if (mario->vy() >= 0.0 && jumpHoldFrames > 0) {
                jumpHoldFrames = 0;
                setKey(Qt::Key_Space, false);
            }

            // Pause briefly after bonking the tile 21 Super Mushroom block so we actually catch the mushroom!
            if (pauseAfterBonkFrames > 0) {
                --pauseAfterBonkFrames;
                setKey(Qt::Key_D, false);
            } else {
                setKey(Qt::Key_D, true);
            }

            // Simple reactive platformer bot (purely inspects visible obstacles/enemies/pits ahead!)
            bool needJump = false;
            if (mario->actionState() == MarioPlayer::ActionState::Normal && !view.isKeyPressed(Qt::Key_Space)) {
                const QRectF pRect = mario->collider()->worldBounds();
                const qreal footY = pRect.bottom();
                const qreal frontX = pRect.right();

                // 1. Check for solid wall/pipe/stair directly ahead
                if (mario->isOnGround()) {
                    const QRectF wallProbe(frontX + 2.0, footY - 40.0, 88.0, 34.0);
                    for (const auto &s : scene.solids()) {
                        if (s && s->isEntityActive() && s->isSolidForSideAndTop()
                            && s->collider()->worldBounds().intersects(wallProbe)) {
                            needJump = true;
                            jumpHoldFrames = 30;
                            break;
                        }
                    }
                }

                // 2. Check for pit ahead (no ground directly below frontX + 12..44)
                if (!needJump && mario->isOnGround()) {
                    const QRectF floorProbe(frontX + 12.0, footY + 4.0, 36.0, 32.0);
                    bool hasFloor = false;
                    for (const auto &s : scene.solids()) {
                        if (s && s->isEntityActive() && s->isSolidForSideAndTop()
                            && s->collider()->worldBounds().intersects(floorProbe)) {
                            hasFloor = true;
                            break;
                        }
                    }
                    if (!hasFloor) {
                        needJump = true;
                        jumpHoldFrames = 18;
                    }
                }

                // 3. Check for active enemy ahead
                if (!needJump && mario->isOnGround()) {
                    const QRectF enemyProbe(frontX - 4.0, footY - 84.0, 145.0, 84.0);
                    bool enemyAhead = false;
                    for (const auto &e : scene.enemies()) {
                        if (e && e->isEntityActive() && !e->isDead()
                            && e->collider()->worldBounds().intersects(enemyProbe)) {
                            enemyAhead = true;
                            break;
                        }
                    }
                    if (enemyAhead) {
                        // If a low brick ceiling is directly above us, wait a moment for the enemy to clear it
                        const QRectF ceilProbe(pRect.left() - 6.0, pRect.top() - 150.0, pRect.width() + 52.0, 140.0);
                        bool lowCeiling = false;
                        for (const auto &s : scene.solids()) {
                            if (s && s->isEntityActive() && s->isSolidForSideAndTop()
                                && s->collider()->worldBounds().intersects(ceilProbe)) {
                                lowCeiling = true;
                                break;
                            }
                        }
                        if (lowCeiling) {
                            // Step back / wait briefly so we don't bonk into the brick above the enemy!
                            setKey(Qt::Key_D, false);
                            const QRectF closeEnemy(frontX - 8.0, footY - 64.0, 68.0, 64.0);
                            for (const auto &e : scene.enemies()) {
                                if (e && e->isEntityActive() && !e->isDead()
                                    && e->collider()->worldBounds().intersects(closeEnemy)) {
                                    needJump = true;
                                    jumpHoldFrames = 14;
                                    break;
                                }
                            }
                        } else {
                            needJump = true;
                            jumpHoldFrames = 20;
                        }
                    }
                }

                // 4. Hit the Super Mushroom ? block at tile 78 (or 21) if still Small!
                if (!needJump && mario->isOnGround() && mario->powerState() == MarioPlayer::PowerState::Small
                    && !tookGrowShot
                    && ((pRect.center().x() >= tileX(20.8) && pRect.center().x() <= tileX(21.4))
                        || (pRect.center().x() >= tileX(77.8) && pRect.center().x() <= tileX(78.4)))) {
                    needJump = true;
                    jumpHoldFrames = 14;
                    pauseAfterBonkFrames = 46;
                }

                // 5. Leap off the finale 8-step staircase (tile 189) toward the flagpole!
                if (!needJump && mario->isOnGround() && pRect.center().x() >= tileX(188.6)) {
                    needJump = true;
                    jumpHoldFrames = 30;
                }
            }

            // If in mid-air and descending right onto an enemy's side, brake slightly to land cleanly on top
            if (mario->actionState() == MarioPlayer::ActionState::Normal && !mario->isOnGround() && mario->vy() > 0.0) {
                const QRectF pRect = mario->collider()->worldBounds();
                const QRectF landingProbe(pRect.right(), pRect.bottom() - 20.0, 48.0, 64.0);
                for (const auto &e : scene.enemies()) {
                    if (e && e->isEntityActive() && !e->isDead()
                        && e->collider()->worldBounds().intersects(landingProbe)) {
                        setKey(Qt::Key_D, false);
                        break;
                    }
                }
            }

            if (needJump) {
                setKey(Qt::Key_Space, true);
            } else if (jumpHoldFrames > 0) {
                --jumpHoldFrames;
                if (jumpHoldFrames == 0) {
                    setKey(Qt::Key_Space, false);
                }
            } else {
                setKey(Qt::Key_Space, false);
            }

            scene.step(dt);
            QCoreApplication::processEvents();

            if (scene.isCourseClear()) {
                saveFrame(QStringLiteral("autoplay_clear.png"));
                qInfo("AUTOPLAY PASSED: WORLD 1-1 CLEARED in %.2fs! score=%d coins=%d lives=%d",
                      frame * dt, scene.score(), scene.coins(), scene.lives());
                return 0;
            }
            if (scene.isGameOver()) {
                qWarning("AUTOPLAY FAILED: Game Over at frame=%d x=%.1f (tile %.1f)",
                         frame, mario ? mario->x() : -1.0, mario ? mario->x() / kTile : -1.0);
                return 1;
            }
        }
        auto *mario = scene.player();
        qWarning("AUTOPLAY TIMEOUT at x=%.1f (tile %.1f) y=%.1f lives=%d",
                 mario ? mario->x() : -1.0, mario ? mario->x() / kTile : -1.0,
                 mario ? mario->y() : -1.0, scene.lives());
        return 1;
    }

    // Optional --screenshot <path> mode for automated visual verification
    const int shotIdx = args.indexOf(QStringLiteral("--screenshot"));
    if (shotIdx >= 0 && shotIdx + 1 < args.size()) {
        const QString outPath = args.at(shotIdx + 1);
        view.show();
        for (int i = 0; i < 8; ++i) {
            scene.step(1.0 / 60.0);
        }
        QImage img(kViewWidth, kViewHeight, QImage::Format_ARGB32);
        QPainter p(&img);
        view.render(&p);
        p.end();
        img.save(outPath);
        return 0;
    }

    view.show();
    scene.startLoop(60);

    return app.exec();
}

#include "main.moc"
