#ifndef RESOURCEMANAGER_H
#define RESOURCEMANAGER_H

#include "gamegraphicsitem_global.h"

#include <QHash>
#include <QPainterPath>
#include <QPixmap>
#include <QRect>
#include <QString>
#include <QVector>

#include <memory>

using SharedPixmap = std::shared_ptr<QPixmap>;
using SharedPainterPath = std::shared_ptr<QPainterPath>;

class GAMEGRAPHICSITEMSHARED_EXPORT ResourceManager
{
public:
    ResourceManager() = default;
    ~ResourceManager() = default;

    // Singleton cache. Automatically registers a Qt post-routine to clear cached QPixmaps
    // before QGuiApplication shuts down. Avoid storing SharedPixmap handles in static/global variables.
    static ResourceManager &instance();

    SharedPixmap loadPixmap(const QString &path);
    SharedPixmap registerPixmap(const QString &key, const QPixmap &pixmap);
    SharedPixmap pixmap(const QString &key) const;
    bool hasPixmap(const QString &key) const;
    void releasePixmap(const QString &key);

    QVector<SharedPixmap> preloadSpriteSequence(const QString &prefix,
                                                int count,
                                                int startIndex = 1,
                                                const QString &suffix = QStringLiteral(".png"),
                                                bool zeroPad = false);

    // Extracts a sub-rectangle from an already loaded sprite sheet (nearest-neighbor pixel scaling)
    // and registers it under targetKey for shared reuse across entities.
    SharedPixmap slicePixmap(const QString &sheetKey,
                             const QString &targetKey,
                             const QRect &rect,
                             int scale = 1,
                             bool mirrorX = false);

    SharedPainterPath registerShape(const QString &key, const QPainterPath &shape);
    SharedPainterPath shape(const QString &key) const;
    bool hasShape(const QString &key) const;
    void releaseShape(const QString &key);

    // Extracts a cached QPainterPath covering non-transparent pixels (alpha >= alphaThreshold).
    // Greatly improves hit-testing accuracy for sprites with transparent padding.
    SharedPainterPath opaqueShapeForPixmap(const QString &key,
                                           const QPixmap &pixmap,
                                           int alphaThreshold = 16);

    int pixmapCount() const;
    int shapeCount() const;

    // Evicts entries whose only remaining reference is the manager's cache itself.
    int clearUnused();
    void clearAll();

private:
    QHash<QString, SharedPixmap> m_pixmaps;
    QHash<QString, SharedPainterPath> m_shapes;
};

#endif // RESOURCEMANAGER_H
