# QtGameGraphicsItem

基于 Qt Graphics View 框架（`QGraphicsPixmapItem` / `QGraphicsScene`）的轻量级 2D 游戏组件库，兼容 Qt 5 与 Qt 6（C++17）。

## 核心组件

| 类名 | 头文件 | 说明 |
| --- | --- | --- |
| `GameGraphicsItem` | `gamegraphicsitem.h` | 游戏精灵图元：支持帧序列动画（内置 `QPixmapCache` 缓存与自定义 `QVector<QPixmap>` 帧）、多阶段动画（`nextPhase` / `backPhase`）、多目标安全碰撞检测（`QPointer` 悬空指针保护）、方向朝向移动（`moveTo`）、属性动画（`Q_PROPERTY`：`pos`/`rotation`/`scale`/`opacity`）与点击信号 |
| `QGraphicsBackgroundScene` | `qgraphicsbackgroundscene.h` | 支持缓存背景图绘制的 `QGraphicsScene`，避免每帧重复解码图片，支持自定义填充比例与平滑缩放 |
| `TimeTool` | `timetool.h` | 倒计时器与非阻塞延时工具（基于 `QEventLoop` + `QTimer::singleShot`，避免忙等与午夜跨日问题），支持 `MM:SS` / `HH:MM:SS` 格式化 |
| `MathCustom` | `mathcustom.h` | 游戏数学工具：基于 `QRandomGenerator` 的安全随机数、补零格式化、距离、角度与区间裁剪（`clamp`） |
| `gamePath` (`GamePath`) | `gamepath.h` | 2D 运动轨迹生成器：支持直线、二次抛物线、正弦波、圆周运动与多路点折线插值 |
| `Log` | `log.h` | 轻量级日志工具（模板定义内联，支持开关与分级输出） |

## 构建方式

### CMake（推荐，支持 Qt 5 / Qt 6）

```bash
cmake -B build -DCMAKE_PREFIX_PATH=/path/to/qt
cmake --build build
ctest --test-dir build --output-on-failure
```

### qmake

```bash
qmake GameGraphicsItem.pro
make
```

## 快速示例

### 1. 创建精灵动画与碰撞检测

```cpp
#include "gamegraphicsitem.h"
#include "qgraphicsbackgroundscene.h"

auto *scene = new QGraphicsBackgroundScene(":/img/bg.png", parent);

// 帧动画图元（自动使用 QPixmapCache 缓存图片帧）
auto *player = new GameGraphicsItem(scene, ":/img/hero_", false, 60, 8, QPointF(100, 100));
auto *enemy = new GameGraphicsItem(scene, ":/img/enemy.png", QPointF(300, 100));

scene->addItem(player);
scene->addItem(enemy);

player->addCollideItem(enemy);
QObject::connect(player, &GameGraphicsItem::collidedWith, [](GameGraphicsItem *other) {
    Q_UNUSED(other);
    // 处理碰撞逻辑
});

// 朝目标点移动并自动旋转朝向
player->moveTo(200, 150, 0.0);
```

### 2. 使用轨迹生成器

```cpp
#include "gamepath.h"

GamePath path;
path.setWaypoints({QPointF(0, 0), QPointF(100, 0), QPointF(100, 100)});
QPointF next = path.advance(25.0); // (25, 0)
```

### 3. 倒计时工具

```cpp
#include "timetool.h"

auto *timer = new TimeTool(parent);
QObject::connect(timer, &TimeTool::timeSec, [](int remaining) {
    // TimeTool::secToTime(remaining) -> "00:59"
});
QObject::connect(timer, &TimeTool::timeEnd, []() {
    // 倒计时结束
});
timer->timeStart(60);
```
