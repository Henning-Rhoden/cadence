#pragma once
#include <QObject>

namespace cadence {
class PlayerController;

/// MPRIS 2 service (org.mpris.MediaPlayer2.cadence): makes Cadence controllable via media keys,
/// KDE/GNOME media widgets, lock-screen controls and `playerctl`.
class MprisService : public QObject {
    Q_OBJECT
  public:
    explicit MprisService(PlayerController* player, QObject* parent = nullptr);
    ~MprisService() override;
    bool registered() const { return registered_; }
    void notifyProperties(const QStringList& names);

  private:
    friend class MprisPlayerAdaptor;
    PlayerController* player_;
    bool registered_ = false;
};
} // namespace cadence
