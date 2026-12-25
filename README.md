# QtGameGraphicsItem

基于 Qt Graphics View 框架构建的轻量级 2D 游戏基础框架（兼容 **Qt 5 / Qt 6**，**C++17**）。

本项目的核心价值不只是“提供几个 `QGraphicsItem` 子类”，而是将 **Qt Graphics View 在 2D 游戏开发中的架构抽象、资源边界、碰撞加速与性能避坑最佳实践** 沉淀为开箱即用的基础层。

---

## 架构总览

```mermaid
flowchart TB
    View["GameView (QGraphicsView)<br/>渲染预设 / 连续键盘轮询 / FPS统计"] --> Scene["GameScene (QGraphicsBackgroundScene)<br/>onUpdate(dt) 主循环 / NoIndex / 延迟增删"]
    Scene --> Entities["GameGraphicsItem (Entity)<br/>生命周期钩子 / 帧动画 / Q_PROPERTY / 透明HitTest"]
    Scene --> CollSys["CollisionSystem<br/>Sweep-and-Prune 粗筛 / Enter-Stay-Exit"]
    Entities --> Comp["GameComponent<br/>轻量组件化 (ECS 演进接口)"]
    Entities --> Col["Collider<br/>Circle / Rect / Polygon / Custom / Layer & Mask"]
    Entities --> Res["ResourceManager<br/>SharedPixmap 缓存 / 序列预加载 / 不透明 QPainterPath 缓存"]
    Scene --> Pool["ObjectPool&lt;T&gt;<br/>子弹/特效复用，避免高频 new/delete 与场景抖动"]
    Entities --> Path["GamePath (gamePath)<br/>直线 / 抛物线 / 正弦 / 圆周 / 多路点插值"]
    Scene --> Timer["TimeTool<br/>倒计时 / 非阻塞 QEventLoop 延时"]
```

### 模块说明

| 模块 | 头文件 | 职责 |
| --- | --- | --- |
| `GameScene` | `gamescene.h` | 场景与游戏主循环管理：`onUpdate(dt)` 统一驱动、固定/钳制步长、默认 `NoIndex`、安全延迟增删（`spawnItem` / `destroyItem`）、集成 `CollisionSystem` |
| `GameView` | `gameview.h` | 视图最佳实践封装：`DynamicAction` / `Balanced` / `StaticScene` 渲染预设、连续按键状态轮询（`isKeyPressed`）与 FPS 统计 |
| `GameGraphicsItem` | `gamegraphicsitem.h` | 游戏实体图元：生命周期回调（`onCreate`/`onUpdate`/`onDestroy`/`onCollision*`）、组件挂载（`addComponent<T>`）、共享纹理帧动画与阶段播放、`Q_PROPERTY` 属性动画、精确透明区域 `shape()` |
| `GameComponent` | `gamecomponent.h` | 可复用行为组件基类（如巡逻 AI、移动平台、浮动动画），为后续向 ECS 演进预留清晰接口 |
| `Collider` & `CollisionSystem` | `collider.h` | 与图元解耦的独立碰撞体组件与碰撞系统：支持 `Circle`/`Rect`/`Polygon`/`Custom`、位掩码分层过滤（`layer`/`mask`）、Sweep-and-Prune 粗筛、圆形/AABB 快速几何相交路径与 Enter/Stay/Exit 状态管理 |
| `ResourceManager` | `resourcemanager.h` | 共享资源管理器：基于 `std::shared_ptr<QPixmap>` 避免重复解码与悬空释放；提供精灵图集切片缩放（`slicePixmap`）、不透明像素 `QPainterPath` 提取与缓存、`clearUnused()` 引用计数回收 |
| `ObjectPool<T>` | `objectpool.h` | 通用对象池：支持预热（`prewarm`）、复用钩子与容量上限，消除子弹/粒子等高频实体的堆分配与场景链表操作开销 |
| `QGraphicsBackgroundScene` | `qgraphicsbackgroundscene.h` | 缓存背景图绘制场景，支持 `Qt::AspectRatioMode` 与平滑缩放，避免每帧重复解码背景图 |
| `gamePath` (`GamePath`) | `gamepath.h` | 2D 轨迹生成器：支持直线、二次抛物线、正弦曲线、圆周运动与多路点折线步进 |
| `TimeTool` | `timetool.h` | 倒计时器与非阻塞延时工具（`QEventLoop + QTimer::singleShot`，避免 CPU 忙等与午夜跨日问题） |
| `MathCustom` / `Log` | `mathcustom.h` / `log.h` | 基于 `QRandomGenerator` 的安全随机数、距离/角度/`clamp` 数学工具与可开关分级日志 |

---

## 与原生 `QGraphicsItem` / `QGraphicsScene` 相比的优势

1. **确定性的游戏主循环**：原生 `QGraphicsScene` 依赖事件循环与分散的 `QTimer`，逻辑时机不可控；`GameScene` 提供统一的 `onUpdate(dt)`（支持 `fixedTimeStep` 与单元测试用的确定性 `step(dt)`）。
2. **避免帧内场景链表破坏**：在 `onUpdate(dt)` 或碰撞回调中调用 `spawnItem()` / `destroyItem()` 会自动进入延迟队列，在帧末安全提交，避免迭代中途修改链表或反复调用 `addItem()`。
3. **高性能解耦碰撞**：摆脱 `QGraphicsItem::collidesWithItem` 默认的复杂 `QPainterPath` 相交开销；`Collider` 对 `Circle-Circle`、`AABB-AABB`、`Circle-AABB` 提供纯数学快速路径，并支持图层掩码过滤与自定义碰撞钩子。
4. **共享资源边界清晰**：`ResourceManager` 统一缓存纹理和透明精灵的命中路径，多实例共享同一 `QPixmap` 且不因单个图元析构而破坏共享资源。
5. **内置 Qt Graphics View 性能预设**：将 `NoIndex`、`FullViewportUpdate`/`SmartViewportUpdate`、`CacheBackground`、`ItemUsesExtendedStyleOption` 等实战经验直接封装为默认配置。

---

## Qt Graphics View 游戏性能指南与避坑清单

1. **视图更新模式（`ViewportUpdateMode`）**
   - 默认的 `MinimalViewportUpdate` 在大量精灵高频移动时，计算最小脏矩形的 CPU 开销往往超过整帧重绘本身，还容易在边缘产生裁剪残影。
   - 动作/卷轴游戏推荐使用 `GameView::PerformancePreset::DynamicAction`（启用 `FullViewportUpdate`）；动静混合场景使用 `Balanced`（`SmartViewportUpdate`）；静态棋盘/UI 使用 `StaticScene`（`MinimalViewportUpdate`）。
2. **空间索引代价（`ItemIndexMethod`）**
   - `QGraphicsScene` 默认使用 `BspTreeIndex`，适合大量静态元素查询，但每帧移动大量游戏对象时维护 BSP 树会导致显著卡顿。
   - `GameScene` 默认开启 `setItemIndexMethod(QGraphicsScene::NoIndex)`；如场景以静态地图为主，可通过 `scene.setDynamicSceneOptimization(false)` 切换回 BSP 树。
3. **绘制优化标志与副作用**
   - `CacheBackground` 缓存背景层，大幅降低重绘背景开销；动态改变背景时需调用 `invalidate(..., BackgroundLayer)`（`QGraphicsBackgroundScene` 已自动处理）。
   - `DontSavePainterState` 减少每次 `paint()` 的状态压栈开销，但自定义图元的 `paint()` 若修改了 `QPainter` 的画笔/变换需自行 `save()/restore()`。
   - `DontAdjustForAntialiasing` 避免 Qt 为抗锯齿额外扩大脏矩形区域；对于静态或低频变换的复杂精灵可调用 `item->enableSpriteCache(true)`（`DeviceCoordinateCache`），但高频旋转/缩放的精灵不建议开启缓存以免缓存频繁失效。
4. **碰撞检测快速路径**
   - 优先为实体配置 `Circle` 或 `Rect` `Collider`，并通过 `layer` / `mask` 屏蔽无关碰撞对（如背景砖块之间、同阵营子弹之间）。
   - 复杂逻辑可通过 `Collider::makeCustom(...)` 注入自定义快速判定。
5. **对象池与延迟增删**
   - 切勿在高频更新循环中反复 `new` / `addItem` / `removeItem` / `delete` 子弹或特效。使用 `ObjectPool<T>` 预分配并仅切换可见性与 `setEntityActive(bool)`。
6. **透明精灵的鼠标命中测试**
   - 带大面积透明边距的精灵默认 `shape()` 覆盖整个 `boundingRect()`。调用 `item->setOpaqueHitTesting(true)` 可通过 `ResourceManager` 提取并缓存不透明像素区域 `QPainterPath`，避免点击透明区域误触发。

---

## 最小可运行示例

```cpp
#include "gamegraphicsitem.h"
#include "gamescene.h"
#include "gameview.h"
#include "resourcemanager.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    GameView view;
    view.resize(800, 600);
    view.applyPerformancePreset(GameView::PerformancePreset::DynamicAction);

    GameScene scene;
    scene.setSceneRect(0, 0, 800, 600);
    view.setScene(&scene);

    auto *hero = new GameGraphicsItem();
    hero->setSharedPixmap(ResourceManager::instance().loadPixmap(":/img/hero.png"));
    hero->setCircleCollider(16.0, QPointF(16.0, 16.0));
    hero->setPos(100, 300);
    scene.spawnItem(hero);

    scene.startLoop(60);
    view.show();
    return app.exec();
}
```

---

## 超级玛丽 World 1-1 完整可玩 Demo (`examples/super_mario_demo`)

项目内置了一个基于本框架完整还原的经典 **Super Mario Bros. World 1-1** 横版闯关 Demo（通过 Qt `.qrc` 内嵌原版风格像素精灵图集并由 `ResourceManager::slicePixmap` 统一 3x 整数倍无锯齿切片与缓存），完整演示了框架能力：

- **完整 World 1-1 关卡还原**：3392×224（3x → 10176×672）完整卷轴地图、3 处经典地坑、全部 6 根水管、全部 5 组阶梯、全部 31 块可顶/可碎砖块、12 块闪烁 `?` 问号砖、6 连金币砖、隐藏 1-UP 绿蘑菇砖（Tile 64）、隐藏无敌星砖（Tile 101）以及终点旗杆滑落 + 城堡通关流程
- **完整成长与道具系统**：小马里奥 → 超级蘑菇变大（可顶碎普通砖块并产生 4 块旋转碎砖粒子） → 火焰花（通过 `ObjectPool<FireballItem>` 发射零运行时分配的弹跳火球） → 10 秒无敌星
- **经典敌人与连击机制**：全部 16 只板栗仔（踩扁压平动画 / 顶砖掀翻）与绿壳乌龟（踩缩壳 + 踢壳沿地面滑行连击撞飞板栗仔）
- **框架能力全景展示**：`GameScene` 60 FPS 主循环（`NoIndex` + 延迟安全增删）、`GameView` `DynamicAction` 预设与连续按键轮询、`Collider` + `CollisionSystem` 位掩码分层碰撞、`ObjectPool<FireballItem>`、`ResourceManager` 共享切片缓存、`TimeTool` 400 秒倒计时与实时 HUD

**操作说明**：
- 移动：`A` / `D` 或 `←` / `→`
- 跳跃：`Space` / `W` / `↑`（支持短按小跳、长按高跳、冲刺加速跳与土狼时间 Coyote Time）
- 冲刺 / 发射火球（火焰形态）：`Shift` / `J` / `F`
- 重新开始：`R`

---

## 构建与测试

### CMake（推荐，支持 Qt 5 / Qt 6）

```bash
cmake -B build -DCMAKE_PREFIX_PATH=/path/to/qt
cmake --build build -j
ctest --test-dir build --output-on-failure

# 运行超级玛丽 Demo
./build/examples/super_mario_demo/super_mario_demo
```

可选 CMake 参数：
- `-DBUILD_SHARED_LIBS=ON|OFF`：构建动态库或静态库（默认 `ON`）
- `-DGAMEGRAPHICSITEM_BUILD_TESTS=ON|OFF`：是否构建 QtTest 单元测试（默认 `ON`）
- `-DGAMEGRAPHICSITEM_BUILD_EXAMPLES=ON|OFF`：是否构建超级玛丽 Demo（默认 `ON`）

### qmake

```bash
qmake GameGraphicsItem.pro
make -j
```

---

## 协议说明 / License

本项目采用修改版 MIT 协议，详见 [LICENSE](LICENSE)：

- **明确禁止**：严格禁止 **Anthropic, PBC** 及其关联方、产品与爬虫（包括但不限于 **Claude**、**Claude Code**、**ClaudeBot**、**Claude-Web**、**anthropic-ai**）以任何形式抓取、镜像、索引、训练、微调、评测、基准测试或使用本项目及其任何部分。
- **自由授权**：除上述受限主体外，对其他所有人与组织保留完整的 **MIT 级别**自由使用、复制、修改、合并、发布、分发、再许可及商用权利（需保留版权与本协议声明）。

