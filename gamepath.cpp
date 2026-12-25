#include "gamepath.h"
#include "mathcustom.h"

#include <QtMath>

#include <cmath>

gamePath::gamePath() = default;

gamePath::gamePath(const QString &lineType)
    : m_pathType(parseType(lineType))
    , lineType(lineType)
{
}

gamePath::PathType gamePath::parseType(const QString &type)
{
    if (type.compare(QStringLiteral("quadratic"), Qt::CaseInsensitive) == 0) {
        return PathType::Quadratic;
    }
    if (type.compare(QStringLiteral("sine"), Qt::CaseInsensitive) == 0) {
        return PathType::Sine;
    }
    if (type.compare(QStringLiteral("circle"), Qt::CaseInsensitive) == 0) {
        return PathType::Circle;
    }
    if (type.compare(QStringLiteral("waypoints"), Qt::CaseInsensitive) == 0) {
        return PathType::Waypoints;
    }
    return PathType::Linear;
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
    m_pathType = parseType(type);
}

gamePath::PathType gamePath::pathType() const
{
    return m_pathType;
}

void gamePath::setLinearParams(double slope, double intercept)
{
    lineType = QStringLiteral("linear");
    m_pathType = PathType::Linear;
    k = slope;
    b = intercept;
}

void gamePath::setQuadraticParams(double aCoeff, double bCoeff, double cCoeff)
{
    lineType = QStringLiteral("quadratic");
    m_pathType = PathType::Quadratic;
    a = aCoeff;
    k = bCoeff;
    b = cCoeff;
}

void gamePath::setSineParams(double amplitude, double frequency, double offset)
{
    lineType = QStringLiteral("sine");
    m_pathType = PathType::Sine;
    k = amplitude;
    m_frequency = frequency;
    b = offset;
}

void gamePath::setCircleParams(const QPointF &center, double radius, double startAngleRad)
{
    lineType = QStringLiteral("circle");
    m_pathType = PathType::Circle;
    m_centerX = center.x();
    m_centerY = center.y();
    m_radius = radius;
    m_startAngle = startAngleRad;
    m_angle = startAngleRad;
    x = m_centerX + m_radius * std::cos(m_angle);
    y = m_centerY + m_radius * std::sin(m_angle);
}

void gamePath::setWaypoints(const QVector<QPointF> &points)
{
    lineType = QStringLiteral("waypoints");
    m_pathType = PathType::Waypoints;
    m_waypoints = points;
    m_waypointIndex = 0;
    if (!m_waypoints.isEmpty()) {
        x = m_waypoints.first().x();
        y = m_waypoints.first().y();
    }
}

QPointF gamePath::evaluate(double parameter) const
{
    switch (m_pathType) {
    case PathType::Quadratic:
        return QPointF(parameter, a * parameter * parameter + k * parameter + b);
    case PathType::Sine:
        return QPointF(parameter, k * std::sin(m_frequency * parameter) + b);
    case PathType::Circle:
        return QPointF(m_centerX + m_radius * std::cos(parameter),
                       m_centerY + m_radius * std::sin(parameter));
    case PathType::Waypoints: {
        if (m_waypoints.isEmpty()) {
            return QPointF(x, y);
        }
        if (m_waypoints.size() == 1 || parameter <= 0.0) {
            return m_waypoints.first();
        }
        if (parameter >= 1.0) {
            return m_waypoints.last();
        }
        double totalLength = 0.0;
        for (int i = 0; i + 1 < m_waypoints.size(); ++i) {
            totalLength += MathCustom::distance(m_waypoints.at(i), m_waypoints.at(i + 1));
        }
        if (qFuzzyIsNull(totalLength)) {
            return m_waypoints.first();
        }
        double targetDist = MathCustom::clamp(parameter, 0.0, 1.0) * totalLength;
        for (int i = 0; i + 1 < m_waypoints.size(); ++i) {
            const QPointF &p1 = m_waypoints.at(i);
            const QPointF &p2 = m_waypoints.at(i + 1);
            const double segLen = MathCustom::distance(p1, p2);
            if (targetDist <= segLen || i + 2 == m_waypoints.size()) {
                const double ratio = qFuzzyIsNull(segLen) ? 0.0 : (targetDist / segLen);
                return p1 + (p2 - p1) * ratio;
            }
            targetDist -= segLen;
        }
        return m_waypoints.last();
    }
    case PathType::Linear:
    default:
        return QPointF(parameter, k * parameter + b);
    }
}

QPointF gamePath::advance(double step)
{
    if (m_pathType == PathType::Circle) {
        m_angle += step;
        const QPointF pt = evaluate(m_angle);
        x = pt.x();
        y = pt.y();
        return pt;
    }

    if (m_pathType == PathType::Waypoints) {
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
    m_waypointIndex = 0;
    if (m_pathType == PathType::Circle) {
        m_angle = m_startAngle;
        const QPointF pt = evaluate(m_angle);
        x = pt.x();
        y = pt.y();
    } else if (m_pathType == PathType::Waypoints) {
        if (!m_waypoints.isEmpty()) {
            x = m_waypoints.first().x();
            y = m_waypoints.first().y();
        } else {
            x = 0.0;
            y = 0.0;
        }
    } else {
        x = 0.0;
        y = evaluate(0.0).y();
    }
}
