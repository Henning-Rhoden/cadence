#include "sleep_timer.hpp"

#include <algorithm>

namespace cadence {

SleepTimer::SleepTimer(QObject* parent) : QObject(parent) {
    timer_.setInterval(1000);
    connect(&timer_, &QTimer::timeout, this, [this] {
        if (minutes_ <= 0)
            return;
        if (elapsed_.elapsed() < durationMs_) {
            emit changed(); // the visible countdown must follow every tick
            return;
        }
        minutes_ = 0;
        durationMs_ = 0;
        timer_.stop();
        emit changed();
        emit expired();
    });
}

void SleepTimer::setMinutes(int minutes) {
    minutes = std::clamp(minutes, 0, 24 * 60);
    if (minutes <= 0) {
        if (minutes_ == 0)
            return;
        minutes_ = 0;
        durationMs_ = 0;
        timer_.stop();
        emit changed();
        return;
    }
    // Choosing the same duration again restarts the countdown.
    minutes_ = minutes;
    durationMs_ = qint64(minutes) * 60 * 1000;
    elapsed_.restart();
    timer_.start();
    emit changed();
}

int SleepTimer::remainingSeconds() const {
    if (minutes_ <= 0)
        return 0;
    return static_cast<int>(std::max<qint64>(0, durationMs_ - elapsed_.elapsed()) / 1000);
}

} // namespace cadence
