#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QString>

class QNetworkReply;
class QNetworkRequest;

namespace cadence {

/// Minimal ListenBrainz client: "playing now" and one completed listen per track.
/// The token is optional; without it the client stays completely offline.
class Scrobbler : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY settingsChanged)
    Q_PROPERTY(QString token READ token WRITE setToken NOTIFY settingsChanged)
    Q_PROPERTY(bool configured READ configured NOTIFY settingsChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)

  public:
    explicit Scrobbler(QObject* parent = nullptr);

    bool enabled() const { return enabled_; }
    void setEnabled(bool on);
    QString token() const { return token_; }
    void setToken(const QString& token);
    bool configured() const { return enabled_ && !token_.isEmpty(); }
    QString status() const { return status_; }

    void setTrack(const QString& title, const QString& artist, const QString& album);
    void submitListen(const QString& title, const QString& artist, const QString& album, qint64 durationMs);
    Q_INVOKABLE void validateToken();

  signals:
    void settingsChanged();
    void statusChanged();
    void notify(const QString& message);

  private:
    void submit(const QString& type, const QString& title, const QString& artist, const QString& album,
                qint64 durationMs);
    QNetworkRequest request() const;

    QNetworkAccessManager net_;
    bool enabled_ = false;
    QString token_;
    QString status_;
    QString title_, artist_, album_;
};

} // namespace cadence
