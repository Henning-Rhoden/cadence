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
        const QStringList clickParts = qEnvironmentVariable("CADENCE_SMOKE_CLICK").split(',');
        bool okX = false;
        bool okY = false;
        const qreal clickX = clickParts.value(0).trimmed().toDouble(&okX);
        const qreal clickY = clickParts.value(1).trimmed().toDouble(&okY);
        if (clickParts.size() == 2 && okX && okY) {
            QTimer::singleShot(std::max(100, delay / 2), &app, [&engine, clickX, clickY] {
                if (engine.rootObjects().isEmpty())
                    return;
                auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
                if (!window)
                    return;
                const QPointF local(clickX, clickY);
                const QPointF global = window->mapToGlobal(local);
                QMouseEvent press(QEvent::MouseButtonPress, local, global, Qt::LeftButton, Qt::LeftButton,
                                  Qt::NoModifier);
                QCoreApplication::sendEvent(window, &press);
                QMouseEvent release(QEvent::MouseButtonRelease, local, global, Qt::LeftButton, Qt::NoButton,
                                    Qt::NoModifier);
                QCoreApplication::sendEvent(window, &release);
            });
        }
        // Deterministic keyboard input for the QML smoke test: a comma-separated list of key
        // names (Tab, Space, Return, Enter, Up, Down, Escape), sent one step after the other.
        const QStringList keyTokens =
            qEnvironmentVariable("CADENCE_SMOKE_KEYS").split(',', Qt::SkipEmptyParts);
        if (!keyTokens.isEmpty()) {
            int at = std::max(100, delay / 4);
            for (const QString& rawToken : keyTokens) {
                const QString token = rawToken.trimmed();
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
                if (key == 0)
                    continue;
                QTimer::singleShot(at, &app, [&engine, key] {
                    if (engine.rootObjects().isEmpty())
                        return;
                    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
                    if (!window)
                        return;
                    QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier);
                    QCoreApplication::sendEvent(window, &press);
                    QKeyEvent release(QEvent::KeyRelease, key, Qt::NoModifier);
                    QCoreApplication::sendEvent(window, &release);
                });
                at += 60;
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
