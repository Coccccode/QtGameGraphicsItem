#ifndef LOG_H
#define LOG_H

#include "gamegraphicsitem_global.h"

#include <QDebug>

#include <atomic>

class GAMEGRAPHICSITEMSHARED_EXPORT Log
{
public:
    Log();

    static void setEnabled(bool enabled);
    static bool isEnabled();

    template<typename T>
    static void log(const T &var)
    {
        if (isEnabled()) {
            qDebug() << var;
        }
    }

    template<typename T>
    static void info(const T &var)
    {
        if (isEnabled()) {
            qInfo() << var;
        }
    }

    template<typename T>
    static void warning(const T &var)
    {
        if (isEnabled()) {
            qWarning() << var;
        }
    }

    template<typename T>
    static void error(const T &var)
    {
        if (isEnabled()) {
            qCritical() << var;
        }
    }

private:
    static std::atomic<bool> s_enabled;
};

#endif // LOG_H
