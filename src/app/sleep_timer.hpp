#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

namespace cadence {

/// Countdown that stops playback after a chosen number of minutes.
/// PlayerController forwards the QML properties and connects `expired` to its stop().
class SleepTimer : public QObject {
    Q_OBJECT
    Q_PROPERTY(int minutes READ minutes WRITE setMinutes NOTIFY changed)
    Q_PROPERTY(int remainingSeconds READ remainingSeconds NOTIFY changed)

  public:
    explicit SleepTimer(QObject* parent = nullptr);

    int minutes() const { return minutes_; }
    void setMinutes(int minutes);
    int remainingSeconds() const;

  signals:
    void changed();
    void expired();

  private:
    QTimer timer_;
    QElapsedTimer elapsed_;
    int minutes_ = 0;
    qint64 durationMs_ = 0;
};

} // namespace cadence
