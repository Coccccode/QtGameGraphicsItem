#ifndef OBJECTPOOL_H
#define OBJECTPOOL_H

#include <QSet>
#include <QVector>

#include <functional>
#include <memory>

// Reusable object pool to prevent frequent heap allocations and scene add/remove churn
// for short-lived game entities such as bullets, particles, and enemies.
template<typename T>
class ObjectPool
{
public:
    using FactoryFn = std::function<T *()>;
    using LifecycleFn = std::function<void(T *)>;

    explicit ObjectPool(FactoryFn factory = nullptr,
                        LifecycleFn onAcquire = nullptr,
                        LifecycleFn onRelease = nullptr,
                        int maxCapacity = 0)
        : m_factory(std::move(factory))
        , m_onAcquire(std::move(onAcquire))
        , m_onRelease(std::move(onRelease))
        , m_maxCapacity(maxCapacity)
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
    void setMaxCapacity(int maxCapacity) { m_maxCapacity = maxCapacity > 0 ? maxCapacity : 0; }
    int maxCapacity() const { return m_maxCapacity; }

    void prewarm(int count)
    {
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
            m_available.push_back(obj);
        }
    }

    T *acquire()
    {
        T *obj = nullptr;
        if (!m_available.isEmpty()) {
            obj = m_available.takeLast();
        } else {
            if (m_maxCapacity > 0 && totalCount() >= m_maxCapacity) {
                return nullptr;
            }
            obj = m_factory();
        }

        if (!obj) {
            return nullptr;
        }

        m_inUse.insert(obj);
        if (m_onAcquire) {
            m_onAcquire(obj);
        }
        return obj;
    }

    bool release(T *obj)
    {
        if (!obj || !m_inUse.remove(obj)) {
            return false;
        }

        if (m_onRelease) {
            m_onRelease(obj);
        }

        if (m_maxCapacity > 0 && (m_available.size() + m_inUse.size()) >= m_maxCapacity) {
            delete obj;
        } else {
            m_available.push_back(obj);
        }
        return true;
    }

    void releaseAll()
    {
        const auto activeList = m_inUse.values();
        for (T *obj : activeList) {
            release(obj);
        }
    }

    void clear()
    {
        for (T *obj : m_available) {
            delete obj;
        }
        m_available.clear();

        for (T *obj : m_inUse) {
            delete obj;
        }
        m_inUse.clear();
    }

    int availableCount() const { return m_available.size(); }
    int activeCount() const { return m_inUse.size(); }
    int totalCount() const { return m_available.size() + m_inUse.size(); }

private:
    FactoryFn m_factory;
    LifecycleFn m_onAcquire;
    LifecycleFn m_onRelease;
    int m_maxCapacity = 0;
    QVector<T *> m_available;
    QSet<T *> m_inUse;
};

#endif // OBJECTPOOL_H
