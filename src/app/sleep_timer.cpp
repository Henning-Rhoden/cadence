#include "sleep_timer.hpp"

#include <QDateTime>

#include <algorithm>

namespace cadence {

SleepTimer::SleepTimer(QObject* parent) : QObject(parent) {
    timer_.setInterval(1000);
    connect(&timer_, &QTimer::timeout, this, [this] {
        if (minutes_ <= 0 || QDateTime::currentMSecsSinceEpoch() < deadlineMs_)
            return;
        minutes_ = 0;
        deadlineMs_ = 0;
        timer_.stop();
        emit changed();
        emit expired();
    });
}

void SleepTimer::setMinutes(int minutes) {
    minutes = std::clamp(minutes, 0, 24 * 60);
    if (minutes == minutes_)
        return;
    minutes_ = minutes;
    if (minutes <= 0) {
        timer_.stop();
        deadlineMs_ = 0;
    } else {
        deadlineMs_ = QDateTime::currentMSecsSinceEpoch() + qint64(minutes) * 60 * 1000;
        timer_.start();
    }
    emit changed();
}

int SleepTimer::remainingSeconds() const {
    if (minutes_ <= 0)
        return 0;
    return static_cast<int>(std::max<qint64>(0, deadlineMs_ - QDateTime::currentMSecsSinceEpoch()) / 1000);
}

} // namespace cadence
