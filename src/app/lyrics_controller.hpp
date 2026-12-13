#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QVariantList>

class QNetworkReply;

namespace cadence {

/// Loads synchronized lyrics from a local .lrc/.txt file or LRCLIB. Network failures are
/// non-fatal: the playback UI simply shows "keine Lyrics".
class LyricsController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList lines READ lines NOTIFY lyricsChanged)
    Q_PROPERTY(QString plainText READ plainText NOTIFY lyricsChanged)
    Q_PROPERTY(QString source READ source NOTIFY lyricsChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY lyricsChanged)
    Q_PROPERTY(bool hasLyrics READ hasLyrics NOTIFY lyricsChanged)
    Q_PROPERTY(QString trackTitle READ trackTitle NOTIFY lyricsChanged)

  public:
    explicit LyricsController(QObject* parent = nullptr);

    QVariantList lines() const { return lines_; }
    QString plainText() const { return plainText_; }
    QString source() const { return source_; }
    bool loading() const { return loading_; }
    bool hasLyrics() const { return !lines_.isEmpty() || !plainText_.isEmpty(); }
    QString trackTitle() const { return trackTitle_; }

    void setTrack(const QString& title, const QString& artist, const QString& album, qint64 durationMs,
                  const QString& path);

  signals:
    void lyricsChanged();
    void notify(const QString& message);

  private:
    void clear();
    void loadLocal(const QString& path);
    void fetchOnline();
    void applyPayload(const QString& payload, const QString& source, bool syncedOnly);
    void parse(const QString& payload, bool preferSynced, const QString& source);
    void finishLoading();

    QNetworkAccessManager net_;
    QNetworkReply* reply_ = nullptr;
    QVariantList lines_;
    QString plainText_;
    QString source_;
    QString trackTitle_;
    QString title_, artist_, album_, path_;
    qint64 durationMs_ = 0;
    bool loading_ = false;
    quint64 generation_ = 0;
};

} // namespace cadence
