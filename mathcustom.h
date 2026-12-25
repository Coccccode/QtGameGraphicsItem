#ifndef MATHCUSTOM_H
#define MATHCUSTOM_H

#include "gamegraphicsitem_global.h"

#include <QPointF>
#include <QRandomGenerator>
#include <QString>

class GAMEGRAPHICSITEMSHARED_EXPORT MathCustom
{
public:
    MathCustom();

    static int random(int min, int max);
    static int randomA(int min, int max);
    static double randomDouble(double min, double max);
    static QString number(int i);

    static double distance(const QPointF &a, const QPointF &b);
    static double angleDegrees(const QPointF &from, const QPointF &to);

    template<typename T>
    static T clamp(const T &value, const T &minVal, const T &maxVal)
    {
        if (value < minVal) {
            return minVal;
        }
        if (value > maxVal) {
            return maxVal;
        }
        return value;
    }
};

#endif // MATHCUSTOM_H
