#include "timetool.h"

#include <QEventLoop>

TimeTool::TimeTool(QObject *parent)
    : QObject(parent)
    , timer(new QTimer(this))
{
    connect(timer, &QTimer::timeout, this, &TimeTool::StressFunc);
}

void TimeTool::sleep(int msec)
{
    if (msec <= 0) {
        return;
    }

    QEventLoop loop;
    QTimer::singleShot(msec, &loop, &QEventLoop::quit);
    loop.exec();
}

void TimeTool::int2QString(double num)
{
    timeStr = QString::number(num);
}

void TimeTool::timeStart(int sec)
{
    time = sec;
    timeStr = secToTime(time);
    timer->start(1000);
}

void TimeTool::reset(int sec)
{
    timer->stop();
    time = sec;
    timeStr = secToTime(time);
}

void TimeTool::setTime(int value)
{
    time = value;
}

int TimeTool::getTime() const
{
    return time;
}

QString TimeTool::getTimeStr() const
{
    return timeStr;
}

void TimeTool::setTimeStr(const QString &value)
{
    timeStr = value;
}

QString TimeTool::secToTime(int sec, bool showHours)
{
    if (sec < 0) {
        return showHours ? QStringLiteral("00:00:00") : QStringLiteral("00:00");
    }

    const int seconds = sec % 60;
    const int minutes = (sec / 60) % 60;
    const int hours = sec / 3600;

    if (showHours || hours > 0) {
        return numToStr(hours) + QLatin1Char(':') + numToStr(minutes) + QLatin1Char(':') + numToStr(seconds);
    }
    return numToStr(minutes) + QLatin1Char(':') + numToStr(seconds);
}

QString TimeTool::numToStr(int num)
{
    if (num >= 0 && num < 10) {
        return QLatin1Char('0') + QString::number(num);
    }
    return QString::number(num);
}

void TimeTool::stop()
{
    if (timer) {
        timer->stop();
    }
}

void TimeTool::start(int msec)
{
    if (timer) {
        timer->start(msec > 0 ? msec : 1000);
    }
}

bool TimeTool::isRunning() const
{
    return timer && timer->isActive();
}

void TimeTool::StressFunc()
{
    --time;
    emit timeSec();
    if (time >= 0) {
        timeStr = secToTime(time);
        emit timeSec(time);
    } else {
        timeStr = secToTime(0);
        emit timeEnd();
        timer->stop();
    }
}
