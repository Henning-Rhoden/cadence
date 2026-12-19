#include "app_icon.hpp"
#include "cover_provider.hpp"
#include "logging.hpp"
#include "player_controller.hpp"
#include "tray_controller.hpp"
#include "waveform.hpp"
#ifdef CADENCE_HAS_MPRIS
#include "mpris.hpp"
#endif

#include <QApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QKeyEvent>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLocale>
#include <QLockFile>
#include <QMouseEvent>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>
#include <QTranslator>
#include <QWindow>

#include <algorithm>
#include <cstdlib>
#include <memory>

namespace {
QUrl urlFromArg(const QString& arg) {
    if (arg.isEmpty())
        return {};
    // Existing paths win, even when their name happens to contain "://".
    if (QFileInfo::exists(arg))
        return QUrl::fromLocalFile(arg);
    static const QRegularExpression scheme(QStringLiteral("^[A-Za-z][A-Za-z0-9+.-]*://"));
    if (scheme.match(arg).hasMatch())
        return QUrl(arg);
    return QUrl::fromLocalFile(arg);
}
} // namespace

int main(int argc, char* argv[]) {
    if (qEnvironmentVariableIsSet("CADENCE_DEBUG"))
        cadence::setLogLevel(cadence::LogLevel::Debug);

    QApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("Cadence"));
    QGuiApplication::setOrganizationName(QStringLiteral("Cadence"));
    QGuiApplication::setDesktopFileName(QStringLiteral("cadence"));
    QGuiApplication::setApplicationVersion(QStringLiteral(CADENCE_VERSION));
    // Waveform peaks survive restarts in the user cache directory; the core stays Qt-free.
    cadence::setWaveformCacheDir(
        (QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/waveforms"))
            .toStdString());

    const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    const QString serverName =
        QStringLiteral("cadence-") +
        QString::fromLatin1(
            QCryptographicHash::hash((runtime + QDir::homePath()).toUtf8(), QCryptographicHash::Sha1)
                .toHex()
                .left(16));
#ifdef CADENCE_ENABLE_TEST_HOOKS
    const bool headlessCapture = qEnvironmentVariableIsSet("CADENCE_SCREENSHOT");
#else
    const bool headlessCapture = false;
#endif
    QScopedPointer<QLockFile> instanceLock;
    if (!headlessCapture) {
        // The lock elects one primary before either process probes or listens. Without it two
        // simultaneous launches could both fail the probe and one could unlink the live socket.
        const QString lockPath = QDir(runtime).filePath(serverName + QStringLiteral(".lock"));
        instanceLock.reset(new QLockFile(lockPath));
        instanceLock->setStaleLockTime(30000);
        if (!instanceLock->tryLock(100)) {
            // Another live Cadence owns the lock. Wait until its IPC server is listening.
            QLocalSocket probe;
            for (int attempt = 0; attempt < 30; ++attempt) {
                probe.connectToServer(serverName);
                if (probe.waitForConnected(100) && probe.state() == QLocalSocket::ConnectedState)
                    break;
                QThread::msleep(100);
            }
            if (probe.state() == QLocalSocket::ConnectedState) {
                QByteArray payload;
                for (int i = 1; i < argc; ++i)
                    payload += QByteArray(argv[i]).toBase64() + '\n';
                probe.write(payload);
                probe.waitForBytesWritten(1000);
                probe.disconnectFromServer();
                return 0;
            }
            // The lock looks live but no server answered; retry only after removing a stale lock.
            instanceLock->removeStaleLockFile();
            if (!instanceLock->tryLock(100))
                return 0;
        }
    }

    QQuickStyle::setStyle(QStringLiteral("Basic")); // fully custom look on top of the neutral Basic style
    QQmlApplicationEngine engine;
    cadence::PlayerController* player = nullptr;
    QList<QUrl> pendingIpc;
    bool pendingRaise = false;

    // Listen before loading QML: a second launch must find the first instance even while its
    // window is still being constructed. URLs that arrive before the Player singleton exists
    // are queued and handed over below.
    QScopedPointer<QLocalServer> ipcServer;
    if (!headlessCapture) {
        ipcServer.reset(new QLocalServer);
        if (!ipcServer->listen(serverName)) {
            // Usually a stale socket after a crash. Only unlink once listen failed, so a live
            // server is not removed just because the probe above was a moment too early.
            QLocalServer::removeServer(serverName);
            if (!ipcServer->listen(serverName))
                cadence::log(cadence::LogLevel::Warning, "single-instance server could not listen");
        }
        QObject::connect(ipcServer.data(), &QLocalServer::newConnection, &app,
                         [&engine, &player, &pendingIpc, &pendingRaise, ipcServer = ipcServer.data()] {
                             while (auto* socket = ipcServer->nextPendingConnection()) {
                                 auto buffer = std::make_shared<QByteArray>();
                                 QObject::connect(socket, &QLocalSocket::readyRead, socket,
                                                  [socket, buffer] { buffer->append(socket->readAll()); });
                                 QObject::connect(
                                     socket, &QLocalSocket::disconnected, socket,
                                     [socket, buffer, &engine, &player, &pendingIpc, &pendingRaise] {
                                         // A second launch writes all arguments and then disconnects. Wait
                                         // for the full payload: opening partial reads would split long
                                         // paths/URLs.
                                         buffer->append(socket->readAll());
                                         QList<QUrl> urls;
                                         for (const auto& line : buffer->split('\n')) {
                                             if (line.isEmpty())
                                                 continue;
                                             const QString arg =
                                                 QString::fromUtf8(QByteArray::fromBase64(line));
                                             if (arg.isEmpty())
                                                 continue;
                                             const QUrl url = urlFromArg(arg);
                                             if (url.isValid() && !url.isEmpty())
                                                 urls << url;
                                         }
                                         if (!urls.isEmpty()) {
                                             if (player)
                                                 player->openFiles(urls);
                                             else {
                                                 pendingIpc += urls;
                                                 pendingRaise = true;
                                             }
                                         }
                                         if (!engine.rootObjects().isEmpty())
                                             if (auto* w = qobject_cast<QQuickWindow*>(
                                                     engine.rootObjects().constFirst())) {
                                                 w->show();
                                                 w->raise();
                                                 w->requestActivate();
                                             }
                                         socket->deleteLater();
                                     });
                                 if (socket->bytesAvailable() > 0)
                                     buffer->append(socket->readAll());
                             }
                         });
    }

    // Source strings are German. A bundled catalog is only used when the system language is
    // something else, so German stays the reference language.
    QTranslator translator;
    if (QLocale::system().language() != QLocale::German &&
        translator.load(QStringLiteral(":/i18n/cadence_en")))
        QCoreApplication::installTranslator(&translator);

    engine.addImageProvider(QStringLiteral("cover"), new cadence::CoverProvider);
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(EXIT_FAILURE); }, Qt::QueuedConnection);
    engine.loadFromModule("Cadence", "Main");

    player = engine.singletonInstance<cadence::PlayerController*>("Cadence", "Player");
    if (!player) {
        cadence::log(cadence::LogLevel::Error, "QML singleton 'Player' could not be created");
        return EXIT_FAILURE;
    }

    const auto applyAppIcon = [](int index) {
        const QIcon icon = cadence::loadAppIcon(index);
        QGuiApplication::setWindowIcon(icon);
        for (QWindow* window : QGuiApplication::topLevelWindows())
            window->setIcon(icon);
    };
    applyAppIcon(player->appIcon());
    QObject::connect(player, &cadence::PlayerController::appIconChanged, &app,
                     [player, applyAppIcon] { applyAppIcon(player->appIcon()); });

    if (!pendingIpc.isEmpty()) {
        player->openFiles(pendingIpc);
        pendingIpc.clear();
    }

#ifdef CADENCE_HAS_MPRIS
    cadence::MprisService mpris(player);
    if (!mpris.registered())
        cadence::log(cadence::LogLevel::Warning, "MPRIS service not registered (no session bus?)");
#endif

    if (pendingRaise && !engine.rootObjects().isEmpty())
        if (auto* w = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
            w->show();
            w->raise();
            w->requestActivate();
        }

    cadence::TrayController tray(player, &engine);
    player->setTrayAvailable(tray.available());

    // files passed on the command line / "Open with"
    const auto args = app.arguments();
    if (args.size() > 1) {
        QList<QUrl> urls;
        for (int i = 1; i < args.size(); ++i) {
            const QUrl url = urlFromArg(args.at(i));
            if (url.isValid() && !url.isEmpty())
                urls << url;
        }
        player->openFiles(urls);
    }

#ifdef CADENCE_ENABLE_TEST_HOOKS
    // Deterministic screenshot hook for docs/CI: render the window, save it, quit.
    const QString shotPath = qEnvironmentVariable("CADENCE_SCREENSHOT");
    if (!shotPath.isEmpty()) {
        int delay = qEnvironmentVariableIntValue("CADENCE_SCREENSHOT_DELAY");
        if (delay <= 0)
            delay = 1600;
        // Some window managers (xcb under Xvfb) only deliver the release of a synthetic click
        // to the active window. Activate our window first so clicks and keys always arrive.
        QTimer::singleShot(std::max(50, delay / 8), &app, [&engine] {
            if (engine.rootObjects().isEmpty())
                return;
            if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
                window->raise();
                window->requestActivate();
            }
        });
        // Deterministic keyboard input for the QML smoke test: a comma-separated list of key
        // names (Tab, Space, Return, Enter, Up, Down, Escape), sent one step after the other.
        // "Pause" inserts a longer gap (for a popup that opens from a key and still needs focus).
        // Keys come after a click when both are set, so "open popup, then choose" works.
        const int keyStep = 80;
        const int keyPause = 400;
        struct KeyPress {
            int key = 0;
            int at = 0; // offset from the first key
        };
        const QStringList keyTokens =
            qEnvironmentVariable("CADENCE_SMOKE_KEYS").split(',', Qt::SkipEmptyParts);
        QList<KeyPress> keys;
        int keyAt = 0;
        for (const QString& rawToken : keyTokens) {
            const QString token = rawToken.trimmed();
            if (token.compare(QLatin1String("Pause"), Qt::CaseInsensitive) == 0) {
                keyAt += keyPause;
                continue;
            }
            int key = 0;
            if (token.compare(QLatin1String("Tab"), Qt::CaseInsensitive) == 0)
                key = Qt::Key_Tab;
            else if (token.compare(QLatin1String("Space"), Qt::CaseInsensitive) == 0)
                key = Qt::Key_Space;
            else if (token.compare(QLatin1String("Return"), Qt::CaseInsensitive) == 0)
                key = Qt::Key_Return;
            else if (token.compare(QLatin1String("Enter"), Qt::CaseInsensitive) == 0)
                key = Qt::Key_Enter;
            else if (token.compare(QLatin1String("Up"), Qt::CaseInsensitive) == 0)
                key = Qt::Key_Up;
            else if (token.compare(QLatin1String("Down"), Qt::CaseInsensitive) == 0)
                key = Qt::Key_Down;
            else if (token.compare(QLatin1String("Escape"), Qt::CaseInsensitive) == 0)
                key = Qt::Key_Escape;
            if (key != 0) {
                keys << KeyPress{key, keyAt};
                keyAt += keyStep;
            }
        }
        // One or more clicks, separated by ';': "x,y", "x,y;x,y" or "x,y,right" for a right click.
        struct Click {
            QPointF pos;
            Qt::MouseButton button = Qt::LeftButton;
        };
        QList<Click> clicks;
        for (const QString& chunk :
             qEnvironmentVariable("CADENCE_SMOKE_CLICK").split(';', Qt::SkipEmptyParts)) {
            const QStringList parts = chunk.split(',');
            bool okX = false;
            bool okY = false;
            const qreal x = parts.value(0).trimmed().toDouble(&okX);
            const qreal y = parts.value(1).trimmed().toDouble(&okY);
            const bool right = parts.size() == 3 && parts.at(2).trimmed().compare(QLatin1String("right"),
                                                                                  Qt::CaseInsensitive) == 0;
            if ((parts.size() == 2 || right) && okX && okY)
                clicks << Click{QPointF(x, y), right ? Qt::RightButton : Qt::LeftButton};
        }
        // Everything lands late in the delay: early input can hit a window that is still
        // settling (xcb under Xvfb). By default the screenshot keeps a 300 ms tail after the
        // last event; screenshots that need loaded covers can raise it with CADENCE_SMOKE_SETTLE.
        int settle = qEnvironmentVariableIntValue("CADENCE_SMOKE_SETTLE");
        if (settle <= 0)
            settle = 300;
        const int clickSpan = 150 * std::max(0, static_cast<int>(clicks.size()) - 1);
        const int eventStart = std::max(100, delay - settle - keyAt - clickSpan);
        const auto sendMouse = [&engine](QEvent::Type type, const QPointF& pos, Qt::MouseButton button,
                                         Qt::MouseButtons buttons) {
            if (engine.rootObjects().isEmpty())
                return;
            auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
            if (!window)
                return;
            QMouseEvent event(type, pos, window->mapToGlobal(pos), button, buttons, Qt::NoModifier);
            QCoreApplication::sendEvent(window, &event);
        };
        for (int i = 0; i < static_cast<int>(clicks.size()); ++i) {
            // Move, press and release are separate timer steps with a short gap: a synthetic
            // press+release in one callback gets lost on xcb under some window managers.
            const QPointF clickPos = clicks.at(i).pos;
            const Qt::MouseButton button = clicks.at(i).button;
            const int at = eventStart + i * 150;
            QTimer::singleShot(at, &app, [sendMouse, clickPos] {
                sendMouse(QEvent::MouseMove, clickPos, Qt::NoButton, Qt::NoButton);
            });
            QTimer::singleShot(at + 40, &app, [sendMouse, clickPos, button] {
                sendMouse(QEvent::MouseButtonPress, clickPos, button, button);
            });
            QTimer::singleShot(at + 80, &app, [sendMouse, clickPos, button] {
                sendMouse(QEvent::MouseButtonRelease, clickPos, button, Qt::NoButton);
            });
        }
        if (!keys.isEmpty()) {
            const int keyStart = clicks.isEmpty() ? eventStart : eventStart + clickSpan + 150;
            const auto sendKey = [&engine](QEvent::Type type, int key) {
                if (engine.rootObjects().isEmpty())
                    return;
                auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
                if (!window)
                    return;
                QKeyEvent event(type, key, Qt::NoModifier);
                QCoreApplication::sendEvent(window, &event);
            };
            for (const KeyPress& k : keys) {
                // Press and release are separate steps: key events sent back-to-back in one
                // callback can get lost while a popup takes focus.
                const int key = k.key;
                const int at = keyStart + k.at;
                QTimer::singleShot(at, &app, [sendKey, key] { sendKey(QEvent::KeyPress, key); });
                QTimer::singleShot(at + 30, &app, [sendKey, key] { sendKey(QEvent::KeyRelease, key); });
            }
        }
        QTimer::singleShot(delay, &app, [&app, &engine, shotPath] {
            if (engine.rootObjects().isEmpty()) {
                cadence::log(cadence::LogLevel::Error, "screenshot: no root window");
            } else if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
                const QImage image = window->grabWindow();
                if (image.isNull() || !image.save(shotPath))
                    cadence::log(cadence::LogLevel::Error, "screenshot could not be saved");
                else
                    cadence::logf(cadence::LogLevel::Info, "screenshot saved to {}", shotPath.toStdString());
            }
            app.quit();
        });
    }
#endif
    return app.exec();
}
