#ifndef TIMETOOL_H
#define TIMETOOL_H

#include "gamegraphicsitem_global.h"

#include <QObject>
#include <QString>
#include <QTimer>

class GAMEGRAPHICSITEMSHARED_EXPORT TimeTool : public QObject
{
    Q_OBJECT
public:
    explicit TimeTool(QObject *parent = nullptr);
    ~TimeTool() override = default;

    static void sleep(int msec);
    static QString secToTime(int sec, bool showHours = false);
    static QString numToStr(int num);

    void int2QString(double num);
    void timeStart(int sec);
    void reset(int sec);
    void stop();
    void start(int msec = 1000);
    bool isRunning() const;

    int getTime() const;
    void setTime(int value);

    QString getTimeStr() const;
    void setTimeStr(const QString &value);

    QTimer *timer = nullptr;
    int time = 10000;
    QString timeStr;

public slots:
    void StressFunc();

signals:
    void timeEnd();
    void timeSec(int sec);
    void timeSec();
};

#endif // TIMETOOL_H
