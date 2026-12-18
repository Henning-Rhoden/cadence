#include "device_manager.hpp"

#include "audio_engine.hpp"

#include <algorithm>
#include <utility>

namespace cadence {

DeviceManager::DeviceManager(AudioEngine& engine, QObject* parent) : QObject(parent), engine_(engine) {
    timer_.setInterval(1000);
    connect(&timer_, &QTimer::timeout, this, &DeviceManager::sync);
    timer_.start();
    sync();
}

void DeviceManager::sync() {
    QStringList names;
    std::vector<int> indices;
    names << tr("Systemstandard");
    indices.push_back(-1);
    const auto list = engine_.devices();
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i].isDefault)
            continue; // reachable through "Systemstandard", avoids duplicates
        names << QString::fromStdString(list[i].name);
        indices.push_back(static_cast<int>(i));
    }
    if (names == deviceNames_ && indices == deviceEngineIndices_)
        return;

    const QString selected = deviceIndex_ > 0 ? deviceNames_.value(deviceIndex_) : QString();
    const int previousMapped =
        (deviceIndex_ >= 0 && deviceIndex_ < static_cast<int>(deviceEngineIndices_.size()))
            ? deviceEngineIndices_[static_cast<std::size_t>(deviceIndex_)]
            : -1;
    deviceNames_ = names;
    deviceEngineIndices_ = std::move(indices);
    int idx = 0;
    if (!selected.isEmpty()) {
        const auto found = deviceNames_.indexOf(selected);
        if (found > 0)
            idx = static_cast<int>(found);
    }
    const int mapped = (idx >= 0 && idx < static_cast<int>(deviceEngineIndices_.size()))
                           ? deviceEngineIndices_[static_cast<std::size_t>(idx)]
                           : -1;
    const bool indexChanged = idx != deviceIndex_;
    if (indexChanged)
        deviceIndex_ = idx;
    // Never silently fall back to the system default while the chosen device still exists.
    if (mapped != previousMapped || indexChanged)
        engine_.setDevice(mapped);
    if (indexChanged)
        emit deviceIndexChanged();
    emit devicesChanged();
}

void DeviceManager::refresh() {
    engine_.refreshDevices();
    sync();
}

void DeviceManager::setDeviceIndex(int index) {
    if (index == deviceIndex_ || index < 0 || index >= deviceNames_.size())
        return;
    deviceIndex_ = index;
    engine_.setDevice(index < static_cast<int>(deviceEngineIndices_.size())
                          ? deviceEngineIndices_[static_cast<std::size_t>(index)]
                          : -1);
    emit deviceIndexChanged();
    emit notify(tr("Ausgabe: %1").arg(deviceNames_.value(index)));
}

} // namespace cadence
