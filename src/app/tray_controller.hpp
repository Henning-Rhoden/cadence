#pragma once

#include <QObject>

class QSystemTrayIcon;
class QQmlApplicationEngine;
class QQuickWindow;

namespace cadence {

class PlayerController;

/// Owns the optional tray icon. QML decides whether closing hides the window; this class
/// provides the way back and the transport menu.
class TrayController : public QObject {
    Q_OBJECT

  public:
    TrayController(PlayerController* player, QQmlApplicationEngine* engine, QObject* parent = nullptr);

    void showWindow();
    bool available() const;

  private:
    QQuickWindow* window() const;

    PlayerController* player_ = nullptr;
    QQmlApplicationEngine* engine_ = nullptr;
    QSystemTrayIcon* tray_ = nullptr;
};

} // namespace cadence
