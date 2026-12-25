#include "gamepath.h"

#include <QtMath>

#include <cmath>

gamePath::gamePath() = default;

gamePath::gamePath(const QString &lineType)
    : lineType(lineType)
{
}

QPoint gamePath::getPos() const
{
    return QPoint(qRound(x), qRound(y));
}

QPointF gamePath::getPosF() const
{
    return QPointF(x, y);
}

void gamePath::setPos(double xPos, double yPos)
{
    x = xPos;
    y = yPos;
}

void gamePath::setPos(const QPointF &pos)
{
    x = pos.x();
    y = pos.y();
}

QString gamePath::getLineType() const
{
    return lineType;
}

void gamePath::setLineType(const QString &type)
{
    lineType = type;
}

void gamePath::setLinearParams(double slope, double intercept)
{
    lineType = QStringLiteral("linear");
    k = slope;
    b = intercept;
}

void gamePath::setQuadraticParams(double aCoeff, double bCoeff, double cCoeff)
{
    lineType = QStringLiteral("quadratic");
    a = aCoeff;
    k = bCoeff;
    b = cCoeff;
}

void gamePath::setSineParams(double amplitude, double frequency, double offset)
{
    lineType = QStringLiteral("sine");
    k = amplitude;
    m_frequency = frequency;
    b = offset;
}

void gamePath::setCircleParams(const QPointF &center, double radius, double startAngleRad)
{
    lineType = QStringLiteral("circle");
    m_centerX = center.x();
    m_centerY = center.y();
    m_radius = radius;
    m_angle = startAngleRad;
    x = m_centerX + m_radius * std::cos(m_angle);
    y = m_centerY + m_radius * std::sin(m_angle);
}

void gamePath::setWaypoints(const QVector<QPointF> &points)
{
    lineType = QStringLiteral("waypoints");
    m_waypoints = points;
    m_waypointIndex = 0;
    if (!m_waypoints.isEmpty()) {
        x = m_waypoints.first().x();
        y = m_waypoints.first().y();
    }
}

QPointF gamePath::evaluate(double parameter) const
{
    if (lineType.compare(QStringLiteral("quadratic"), Qt::CaseInsensitive) == 0) {
        return QPointF(parameter, a * parameter * parameter + k * parameter + b);
    }
    if (lineType.compare(QStringLiteral("sine"), Qt::CaseInsensitive) == 0) {
        return QPointF(parameter, k * std::sin(m_frequency * parameter) + b);
    }
    if (lineType.compare(QStringLiteral("circle"), Qt::CaseInsensitive) == 0) {
        return QPointF(m_centerX + m_radius * std::cos(parameter),
                       m_centerY + m_radius * std::sin(parameter));
    }
    // Default: linear y = k * x + b
    return QPointF(parameter, k * parameter + b);
}

QPointF gamePath::advance(double step)
{
    if (lineType.compare(QStringLiteral("circle"), Qt::CaseInsensitive) == 0) {
        m_angle += step;
        const QPointF pt = evaluate(m_angle);
        x = pt.x();
        y = pt.y();
        return pt;
    }

    if (lineType.compare(QStringLiteral("waypoints"), Qt::CaseInsensitive) == 0) {
        if (m_waypoints.isEmpty()) {
            return QPointF(x, y);
        }
        if (step <= 0.0 || m_waypointIndex + 1 >= m_waypoints.size()) {
            return QPointF(x, y);
        }

        double remaining = step;
        while (remaining > 0.0 && m_waypointIndex + 1 < m_waypoints.size()) {
            const QPointF target = m_waypoints.at(m_waypointIndex + 1);
            const double dx = target.x() - x;
            const double dy = target.y() - y;
            const double dist = std::hypot(dx, dy);
            if (dist <= remaining || qFuzzyIsNull(dist)) {
                x = target.x();
                y = target.y();
                remaining -= dist;
                ++m_waypointIndex;
            } else {
                const double ratio = remaining / dist;
                x += dx * ratio;
                y += dy * ratio;
                remaining = 0.0;
            }
        }
        return QPointF(x, y);
    }

    x += step;
    const QPointF pt = evaluate(x);
    y = pt.y();
    return pt;
}

void gamePath::reset()
{
    x = 0.0;
    y = 0.0;
    m_angle = 0.0;
    m_waypointIndex = 0;
    if (lineType.compare(QStringLiteral("circle"), Qt::CaseInsensitive) == 0) {
        x = m_centerX + m_radius;
        y = m_centerY;
    } else if (lineType.compare(QStringLiteral("waypoints"), Qt::CaseInsensitive) == 0
               && !m_waypoints.isEmpty()) {
        x = m_waypoints.first().x();
        y = m_waypoints.first().y();
    }
}
