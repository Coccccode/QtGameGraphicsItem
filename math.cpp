#include "mathcustom.h"

#include <QtMath>

#include <cmath>
#include <utility>

MathCustom::MathCustom() = default;

int MathCustom::random(int min, int max)
{
    if (min == max) {
        return min;
    }
    if (min > max) {
        std::swap(min, max);
    }
    return QRandomGenerator::global()->bounded(min, max);
}

int MathCustom::randomA(int min, int max)
{
    return random(min, max);
}

double MathCustom::randomDouble(double min, double max)
{
    if (qFuzzyIsNull(max - min)) {
        return min;
    }
    if (min > max) {
        std::swap(min, max);
    }
    return min + QRandomGenerator::global()->generateDouble() * (max - min);
}

QString MathCustom::number(int i)
{
    if (i >= 0 && i < 10) {
        return QLatin1Char('0') + QString::number(i);
    }
    return QString::number(i);
}

double MathCustom::distance(const QPointF &a, const QPointF &b)
{
    const double dx = b.x() - a.x();
    const double dy = b.y() - a.y();
    return std::hypot(dx, dy);
}

double MathCustom::angleDegrees(const QPointF &from, const QPointF &to)
{
    const double dx = to.x() - from.x();
    const double dy = to.y() - from.y();
    if (qFuzzyIsNull(dx) && qFuzzyIsNull(dy)) {
        return 0.0;
    }
    return qRadiansToDegrees(std::atan2(dx, -dy));
}
