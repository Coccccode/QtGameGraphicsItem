#ifndef GAMEVIEW_H
#define GAMEVIEW_H

#include "gamegraphicsitem_global.h"

#include <QElapsedTimer>
#include <QGraphicsView>
#include <QSet>

class GAMEGRAPHICSITEMSHARED_EXPORT GameView : public QGraphicsView
{
    Q_OBJECT
public:
    enum class PerformancePreset
    {
        // Best for fast-moving action games: avoids costly dirty-region calculation and clipping artifacts.
        DynamicAction,
        // Balanced for mixed static + moving elements.
        Balanced,
        // Best for mostly static maps/UI where only small patches change.
        StaticScene
    };

    explicit GameView(QWidget *parent = nullptr);
    explicit GameView(QGraphicsScene *scene, QWidget *parent = nullptr);
    ~GameView() override = default;

    void applyPerformancePreset(PerformancePreset preset);
    PerformancePreset performancePreset() const;

    // When enabled (default in DynamicAction/Balanced), arrow/space/page keys are consumed
    // rather than forwarded to QAbstractScrollArea scrolling.
    void setConsumeNavigationKeys(bool consume);
    bool consumeNavigationKeys() const;

    // Continuous keyboard state polling for smooth frame-based movement inside onUpdate(dt).
    bool isKeyPressed(int key) const;
    QSet<int> pressedKeys() const;
    void clearPressedKeys();

    double currentFps() const;

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    static bool isNavigationKey(int key);

    PerformancePreset m_preset = PerformancePreset::DynamicAction;
    bool m_consumeNavKeys = true;
    QSet<int> m_pressedKeys;
    QElapsedTimer m_fpsTimer;
    int m_fpsFrameCount = 0;
    double m_currentFps = 0.0;
};

#endif // GAMEVIEW_H
