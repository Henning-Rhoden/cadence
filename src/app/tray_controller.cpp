#include "tray_controller.hpp"

#include "player_controller.hpp"

#include "app_icon.hpp"

#include <QApplication>
#include <QMenu>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QSystemTrayIcon>

namespace cadence {

TrayController::TrayController(PlayerController* player, QQmlApplicationEngine* engine, QObject* parent)
    : QObject(parent), player_(player), engine_(engine) {
    if (!QSystemTrayIcon::isSystemTrayAvailable())
        return;
    tray_ = new QSystemTrayIcon(this);
    tray_->setIcon(loadAppIcon(player_->appIcon()));
    tray_->setToolTip(QStringLiteral("Cadence"));
    connect(player_, &PlayerController::appIconChanged, this,
            [this] { tray_->setIcon(loadAppIcon(player_->appIcon())); });

    menu_ = new QMenu;
    menu_->addAction(tr("Fenster anzeigen"), this, &TrayController::showWindow);
    menu_->addSeparator();
    menu_->addAction(tr("Wiedergabe / Pause"), this, [this] { player_->togglePlay(); });
    menu_->addAction(tr("Nächster Titel"), this, [this] { player_->next(); });
    menu_->addAction(tr("Vorheriger Titel"), this, [this] { player_->previous(); });
    menu_->addSeparator();
    menu_->addAction(tr("Beenden"), qApp, &QApplication::quit);
    tray_->setContextMenu(menu_);
    connect(tray_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
            showWindow();
    });
    connect(player_, &PlayerController::trackChanged, this, [this] {
        if (!tray_ || !player_->notificationsEnabled() || !player_->hasTrack())
            return;
        tray_->showMessage(player_->title(), player_->artist(), QSystemTrayIcon::Information, 3500);
    });
    tray_->show();
}

TrayController::~TrayController() {
    if (tray_)
        tray_->setContextMenu(nullptr);
    delete menu_;
    menu_ = nullptr;
}

bool TrayController::available() const {
    return tray_ != nullptr && tray_->isVisible();
}

QQuickWindow* TrayController::window() const {
    if (!engine_ || engine_->rootObjects().isEmpty())
        return nullptr;
    return qobject_cast<QQuickWindow*>(engine_->rootObjects().constFirst());
}

void TrayController::showWindow() {
    if (auto* w = window()) {
        w->show();
        w->raise();
        w->requestActivate();
    }
}

} // namespace cadence
