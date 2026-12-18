#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <vector>

namespace cadence {

class AudioEngine;

/// Owns the output-device list and the periodic hot-plug poll.
/// PlayerController forwards the QML properties so the UI surface stays unchanged.
class DeviceManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(int deviceIndex READ deviceIndex WRITE setDeviceIndex NOTIFY deviceIndexChanged)

  public:
    explicit DeviceManager(AudioEngine& engine, QObject* parent = nullptr);

    QStringList devices() const { return deviceNames_; }
    int deviceIndex() const { return deviceIndex_; }
    void setDeviceIndex(int index);
    Q_INVOKABLE void refresh();

  signals:
    void devicesChanged();
    void deviceIndexChanged();
    void notify(const QString& message);

  private:
    void sync();

    AudioEngine& engine_;
    QTimer timer_;
    QStringList deviceNames_;
    std::vector<int> deviceEngineIndices_; // combo index -> engine device index (-1 = system default)
    QString preferredDevice_;
    bool missingNotified_ = false;
    int deviceIndex_ = 0;
};

} // namespace cadence
