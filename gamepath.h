#ifndef GAMEPATH_H
#define GAMEPATH_H

#include "gamegraphicsitem_global.h"

#include <QPoint>
#include <QPointF>
#include <QString>
#include <QVector>

class GAMEGRAPHICSITEMSHARED_EXPORT gamePath
{
public:
    enum class PathType
    {
        Linear,
        Quadratic,
        Sine,
        Circle,
        Waypoints
    };

    gamePath();
    explicit gamePath(const QString &lineType);

    QPoint getPos() const;
    QPointF getPosF() const;
    void setPos(double xPos, double yPos);
    void setPos(const QPointF &pos);

    QString getLineType() const;
    void setLineType(const QString &type);
    PathType pathType() const;

    void setLinearParams(double slope, double intercept);
    void setQuadraticParams(double aCoeff, double bCoeff, double cCoeff);
    void setSineParams(double amplitude, double frequency, double offset = 0.0);
    void setCircleParams(const QPointF &center, double radius, double startAngleRad = 0.0);
    void setWaypoints(const QVector<QPointF> &points);

    // Evaluates path at parameter: x for linear/quadratic/sine, angle (rad) for circle,
    // or normalized progress t in [0, 1] for waypoints.
    QPointF evaluate(double parameter) const;
    QPointF advance(double step);
    void reset();

private:
    static PathType parseType(const QString &type);

    double x = 0.0;
    double y = 0.0;
    double a = 0.0;
    double k = 0.0;
    double b = 0.0;
    double m_centerX = 0.0;
    double m_centerY = 0.0;
    double m_radius = 0.0;
    double m_startAngle = 0.0;
    double m_angle = 0.0;
    double m_frequency = 1.0;
    QVector<QPointF> m_waypoints;
    int m_waypointIndex = 0;
    PathType m_pathType = PathType::Linear;
    QString lineType;
};

using GamePath = gamePath;

#endif // GAMEPATH_H
