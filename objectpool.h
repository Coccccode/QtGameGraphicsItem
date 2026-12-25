#ifndef OBJECTPOOL_H
#define OBJECTPOOL_H

#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QVector>

#include <functional>
#include <type_traits>

// Reusable object pool to prevent frequent heap allocations and scene add/remove churn
// for short-lived game entities such as bullets, particles, and enemies.
// For QObject-derived types, QPointer tracking prevents double-free if a QGraphicsScene
// or parent QObject destroys pooled items before the pool itself is cleared.
template<typename T>
class ObjectPool
{
public:
    using FactoryFn = std::function<T *()>;
    using LifecycleFn = std::function<void(T *)>;
    using DeleterFn = std::function<void(T *)>;

    static constexpr bool kIsQObject = std::is_base_of<QObject, T>::value;
    using StoredPtr = typename std::conditional<kIsQObject, QPointer<T>, T *>::type;

    explicit ObjectPool(FactoryFn factory = nullptr,
                        LifecycleFn onAcquire = nullptr,
                        LifecycleFn onRelease = nullptr,
                        int maxCapacity = 0,
                        DeleterFn deleter = nullptr)
        : m_factory(std::move(factory))
        , m_onAcquire(std::move(onAcquire))
        , m_onRelease(std::move(onRelease))
        , m_deleter(std::move(deleter))
        , m_maxCapacity(maxCapacity > 0 ? maxCapacity : 0)
    {
        if (!m_factory) {
            m_factory = []() { return new T(); };
        }
    }

    ~ObjectPool()
    {
        clear();
    }

    ObjectPool(const ObjectPool &) = delete;
    ObjectPool &operator=(const ObjectPool &) = delete;

    void setFactory(FactoryFn factory) { m_factory = std::move(factory); }
    void setOnAcquire(LifecycleFn cb) { m_onAcquire = std::move(cb); }
    void setOnRelease(LifecycleFn cb) { m_onRelease = std::move(cb); }
    void setDeleter(DeleterFn deleter) { m_deleter = std::move(deleter); }
    void setMaxCapacity(int maxCapacity) { m_maxCapacity = maxCapacity > 0 ? maxCapacity : 0; }
    int maxCapacity() const { return m_maxCapacity; }

    void prewarm(int count)
    {
        pruneDestroyed();
        for (int i = 0; i < count; ++i) {
            if (m_maxCapacity > 0 && totalCount() >= m_maxCapacity) {
                break;
            }
            T *obj = m_factory();
            if (!obj) {
                break;
            }
            if (m_onRelease) {
                m_onRelease(obj);
            }
            m_available.push_back(StoredPtr(obj));
        }
    }

    T *acquire()
    {
        T *obj = nullptr;
        while (!m_available.isEmpty()) {
            StoredPtr candidate = m_available.takeLast();
            T *raw = toRaw(candidate);
            if (raw) {
                obj = raw;
                break;
            }
        }

        if (!obj) {
            pruneDestroyed();
            if (m_maxCapacity > 0 && totalCount() >= m_maxCapacity) {
                return nullptr;
            }
            obj = m_factory();
        }

        if (!obj) {
            return nullptr;
        }

        m_inUse.insert(obj, StoredPtr(obj));
        if (m_onAcquire) {
            m_onAcquire(obj);
        }
        return obj;
    }

    bool release(T *obj)
    {
        if (!obj) {
            return false;
        }
        const auto it = m_inUse.find(obj);
        if (it == m_inUse.end()) {
            return false;
        }
        StoredPtr tracked = it.value();
        m_inUse.erase(it);

        T *alive = toRaw(tracked);
        if (!alive) {
            return false;
        }

        if (m_onRelease) {
            m_onRelease(alive);
            if constexpr (kIsQObject) {
                if (tracked.isNull()) {
                    return true;
                }
            }
        }

        pruneDestroyed();
        if (m_maxCapacity > 0 && (m_available.size() + m_inUse.size()) >= m_maxCapacity) {
            destroyObject(alive, /*deferForQObject=*/true);
        } else {
            m_available.push_back(StoredPtr(alive));
        }
        return true;
    }

    void releaseAll()
    {
        QList<T *> activeList;
        activeList.reserve(m_inUse.size());
        for (auto it = m_inUse.keyBegin(); it != m_inUse.keyEnd(); ++it) {
            activeList.append(*it);
        }
        for (T *obj : activeList) {
            release(obj);
        }
    }

    void clear()
    {
        const auto avail = std::move(m_available);
        m_available.clear();
        for (const StoredPtr &entry : avail) {
            if (T *raw = toRaw(entry)) {
                destroyObject(raw, /*deferForQObject=*/false);
            }
        }

        const auto active = std::move(m_inUse);
        m_inUse.clear();
        for (auto it = active.cbegin(); it != active.cend(); ++it) {
            if (T *raw = toRaw(it.value())) {
                destroyObject(raw, /*deferForQObject=*/false);
            }
        }
    }

    int availableCount() const
    {
        if constexpr (kIsQObject) {
            int count = 0;
            for (const StoredPtr &entry : m_available) {
                if (!entry.isNull()) {
                    ++count;
                }
            }
            return count;
        } else {
            return m_available.size();
        }
    }

    int activeCount() const
    {
        if constexpr (kIsQObject) {
            int count = 0;
            for (auto it = m_inUse.cbegin(); it != m_inUse.cend(); ++it) {
                if (!it.value().isNull()) {
                    ++count;
                }
            }
            return count;
        } else {
            return m_inUse.size();
        }
    }

    int totalCount() const { return availableCount() + activeCount(); }

private:
    static T *toRaw(const StoredPtr &ptr)
    {
        if constexpr (kIsQObject) {
            return ptr.data();
        } else {
            return ptr;
        }
    }

    void pruneDestroyed()
    {
        if constexpr (kIsQObject) {
            for (auto it = m_available.begin(); it != m_available.end();) {
                if (it->isNull()) {
                    it = m_available.erase(it);
                } else {
                    ++it;
                }
            }
            for (auto it = m_inUse.begin(); it != m_inUse.end();) {
                if (it.value().isNull()) {
                    it = m_inUse.erase(it);
                } else {
                    ++it;
                }
            }
        }
    }

    void destroyObject(T *obj, bool deferForQObject)
    {
        if (!obj) {
            return;
        }
        if (m_deleter) {
            m_deleter(obj);
            return;
        }
        if constexpr (kIsQObject) {
            if (deferForQObject) {
                obj->deleteLater();
                return;
            }
        }
        delete obj;
    }

    FactoryFn m_factory;
    LifecycleFn m_onAcquire;
    LifecycleFn m_onRelease;
    DeleterFn m_deleter;
    int m_maxCapacity = 0;
    QVector<StoredPtr> m_available;
    QHash<T *, StoredPtr> m_inUse;
};

#endif // OBJECTPOOL_H
