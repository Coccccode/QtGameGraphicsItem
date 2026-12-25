#include "resourcemanager.h"
#include "mathcustom.h"

#include <QBitmap>
#include <QImage>
#include <QRegion>

ResourceManager &ResourceManager::instance()
{
    static ResourceManager s_instance;
    return s_instance;
}

SharedPixmap ResourceManager::loadPixmap(const QString &path)
{
    if (path.isEmpty()) {
        return nullptr;
    }

    const auto it = m_pixmaps.constFind(path);
    if (it != m_pixmaps.constEnd()) {
        return it.value();
    }

    auto loaded = std::make_shared<QPixmap>();
    if (!loaded->load(path)) {
        return nullptr;
    }

    m_pixmaps.insert(path, loaded);
    return loaded;
}

SharedPixmap ResourceManager::registerPixmap(const QString &key, const QPixmap &pixmap)
{
    if (key.isEmpty() || pixmap.isNull()) {
        return nullptr;
    }

    auto shared = std::make_shared<QPixmap>(pixmap);
    m_pixmaps.insert(key, shared);
    return shared;
}

SharedPixmap ResourceManager::pixmap(const QString &key) const
{
    return m_pixmaps.value(key, nullptr);
}

bool ResourceManager::hasPixmap(const QString &key) const
{
    return m_pixmaps.contains(key);
}

void ResourceManager::releasePixmap(const QString &key)
{
    m_pixmaps.remove(key);
}

QVector<SharedPixmap> ResourceManager::preloadSpriteSequence(const QString &prefix,
                                                             int count,
                                                             int startIndex,
                                                             const QString &suffix,
                                                             bool zeroPad)
{
    QVector<SharedPixmap> frames;
    if (prefix.isEmpty() || count <= 0) {
        return frames;
    }

    frames.reserve(count);
    for (int i = 0; i < count; ++i) {
        const int num = i + startIndex;
        const QString numStr = zeroPad ? MathCustom::number(num) : QString::number(num);
        const QString path = prefix + numStr + suffix;
        frames.append(loadPixmap(path));
    }
    return frames;
}

SharedPainterPath ResourceManager::registerShape(const QString &key, const QPainterPath &shape)
{
    if (key.isEmpty()) {
        return nullptr;
    }

    auto shared = std::make_shared<QPainterPath>(shape);
    m_shapes.insert(key, shared);
    return shared;
}

SharedPainterPath ResourceManager::shape(const QString &key) const
{
    return m_shapes.value(key, nullptr);
}

bool ResourceManager::hasShape(const QString &key) const
{
    return m_shapes.contains(key);
}

void ResourceManager::releaseShape(const QString &key)
{
    m_shapes.remove(key);
}

SharedPainterPath ResourceManager::opaqueShapeForPixmap(const QString &key,
                                                        const QPixmap &pixmap,
                                                        int alphaThreshold)
{
    if (!key.isEmpty()) {
        const auto it = m_shapes.constFind(key);
        if (it != m_shapes.constEnd()) {
            return it.value();
        }
    }

    auto path = std::make_shared<QPainterPath>();
    if (pixmap.isNull()) {
        return path;
    }

    const QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
    const int width = image.width();
    const int height = image.height();
    const int threshold = MathCustom::clamp(alphaThreshold, 1, 255);

    QRegion opaqueRegion;
    for (int y = 0; y < height; ++y) {
        const auto *scanLine = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        int runStart = -1;
        for (int x = 0; x < width; ++x) {
            const bool opaque = qAlpha(scanLine[x]) >= threshold;
            if (opaque && runStart < 0) {
                runStart = x;
            } else if (!opaque && runStart >= 0) {
                opaqueRegion += QRect(runStart, y, x - runStart, 1);
                runStart = -1;
            }
        }
        if (runStart >= 0) {
            opaqueRegion += QRect(runStart, y, width - runStart, 1);
        }
    }

    if (!opaqueRegion.isEmpty()) {
        path->addRegion(opaqueRegion);
    }

    if (!key.isEmpty()) {
        m_shapes.insert(key, path);
    }
    return path;
}

int ResourceManager::pixmapCount() const
{
    return m_pixmaps.size();
}

int ResourceManager::shapeCount() const
{
    return m_shapes.size();
}

int ResourceManager::clearUnused()
{
    int removed = 0;
    for (auto it = m_pixmaps.begin(); it != m_pixmaps.end();) {
        if (it.value().use_count() <= 1) {
            it = m_pixmaps.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    for (auto it = m_shapes.begin(); it != m_shapes.end();) {
        if (it.value().use_count() <= 1) {
            it = m_shapes.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    return removed;
}

void ResourceManager::clearAll()
{
    m_pixmaps.clear();
    m_shapes.clear();
}
