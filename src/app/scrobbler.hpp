#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QTimer>

class QNetworkReply;
class QNetworkRequest;

namespace cadence {

/// Minimal ListenBrainz client: "playing now" and one completed listen per track.
/// The token is optional; without it the client stays completely offline.
/// The token lives in the system keychain (QtKeychain); a legacy QSettings value is migrated
/// on first start, and QSettings is only used as a fallback when no keychain backend exists.
/// Failed listens (no connection, server error) are stored in QSettings as pending scrobbles
/// and sent later with listen_type "imported".
class Scrobbler : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY settingsChanged)
    Q_PROPERTY(QString token READ token WRITE setToken NOTIFY settingsChanged)
    Q_PROPERTY(bool configured READ configured NOTIFY settingsChanged)
    /// False when no keychain backend is available and the token falls back to QSettings.
    Q_PROPERTY(bool secureStorage READ secureStorage NOTIFY settingsChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(int pendingCount READ pendingCount NOTIFY statusChanged)

  public:
    /// Upper bound of queued listens; the oldest listens are dropped first.
    static constexpr int kMaxPending = 100;

    explicit Scrobbler(QObject* parent = nullptr);

    bool enabled() const { return enabled_; }
    void setEnabled(bool on);
    QString token() const { return token_; }
    void setToken(const QString& token);
    bool configured() const { return enabled_ && !token_.isEmpty(); }
    bool secureStorage() const { return secureStorage_; }
    QString status() const { return status_; }
    int pendingCount() const { return static_cast<int>(pending_.size()); }

    void setTrack(const QString& title, const QString& artist, const QString& album);
    void submitListen(const QString& title, const QString& artist, const QString& album, qint64 durationMs);
    Q_INVOKABLE void validateToken();

    /// Builds one listen entry. Public for unit tests.
    static QJsonObject buildListen(const QString& type, const QString& title, const QString& artist,
                                   const QString& album, qint64 durationMs, qint64 listenedAtSecs);
    /// Builds the JSON body for one ListenBrainz submission. Public for unit tests.
    static QJsonObject buildPayload(const QString& type, const QString& title, const QString& artist,
                                    const QString& album, qint64 durationMs, qint64 listenedAtSecs);
    /// Appends a listen and drops the oldest entries above `maxItems`.
    static QJsonArray appendPending(const QJsonArray& pending, const QJsonObject& listen, int maxItems);
    /// Removes only the listens that were part of an acknowledged flush batch. Listens added
    /// while the request was in flight stay queued, even when the cap already evicted old ones.
    static QJsonArray removeSentBatch(const QJsonArray& pending, const QJsonArray& sent);
    /// Builds the "imported" payload for queued listens.
    static QJsonObject buildPendingPayload(const QJsonArray& pending);
    /// Result of the ListenBrainz validate-token answer. Public for unit tests.
    struct TokenValidation {
        bool valid = false;
        QString userName;
    };
    /// Parses /1/validate-token JSON: HTTP 200 with {"valid": false} is still invalid.
    static TokenValidation parseTokenValidation(const QByteArray& body);

  signals:
    void settingsChanged();
    void statusChanged();
    void notify(const QString& message);

  private:
    void loadToken();
    void storeToken(const QString& token);
    void submit(const QString& type, const QString& title, const QString& artist, const QString& album,
                qint64 durationMs);
    void postListen(const QString& type, const QJsonObject& listen);
    void enqueuePending(const QJsonObject& listen);
    void flushPending();
    void scheduleFlush();
    void loadPending();
    void savePending() const;
    QNetworkRequest request() const;

    QNetworkAccessManager net_;
    QTimer retryTimer_;
    bool enabled_ = false;
    bool secureStorage_ = false;
    QString token_;
    QString status_;
    QString title_, artist_, album_;
    QJsonArray pending_;
    bool flushing_ = false;
};

} // namespace cadence
