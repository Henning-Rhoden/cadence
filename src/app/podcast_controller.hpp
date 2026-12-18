#pragma once

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>

class QNetworkReply;

namespace cadence {

/// Podcast discovery through the public iTunes search API, subscriptions in QSettings and
/// episode lists parsed from the publisher's RSS feed. Also remembers the playback position and
/// the "heard" flag of every episode (keyed by its audio URL).
class PodcastController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(QVariantList subscriptions READ subscriptions NOTIFY subscriptionsChanged)
    Q_PROPERTY(QVariantList episodes READ episodes NOTIFY episodesChanged)
    Q_PROPERTY(QString currentTitle READ currentTitle NOTIFY episodesChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString error READ error NOTIFY resultsChanged)

  public:
    explicit PodcastController(QObject* parent = nullptr);

    QVariantList results() const { return results_; }
    QVariantList subscriptions() const { return subscriptions_; }
    QVariantList episodes() const { return episodes_; }
    QString currentTitle() const { return currentTitle_; }
    bool loading() const { return loading_; }
    QString error() const { return error_; }

    Q_INVOKABLE void search(const QString& query);
    Q_INVOKABLE bool isSubscribed(const QVariantMap& podcast) const;
    Q_INVOKABLE void toggleSubscription(const QVariantMap& podcast);
    Q_INVOKABLE void openFeed(const QVariantMap& podcast);
    Q_INVOKABLE void openFeedUrl(const QString& feedUrl, const QString& title);
    Q_INVOKABLE void clear();

    /// Saved position in ms for an episode. 0 means start from the beginning (new, done, or
    /// practically finished).
    Q_INVOKABLE qint64 resumePositionFor(const QString& url) const;
    Q_INVOKABLE bool isEpisodeDone(const QString& url) const;
    Q_INVOKABLE void setEpisodeDone(const QString& url, bool done);
    Q_INVOKABLE void clearEpisodeProgress(const QString& url);

    /// Called by the player while a podcast URL is playing. Stores the position and marks the
    /// episode as done once 95 % were heard.
    void recordProgress(const QString& url, qint64 positionMs, qint64 durationMs);

    /// Parses an RSS 2.0 or Atom feed into episodes. Public for unit tests.
    void parseFeed(const QByteArray& data);

  signals:
    void resultsChanged();
    void subscriptionsChanged();
    void episodesChanged();
    void loadingChanged();
    void failed(const QString& message);

  private:
    struct Progress {
        qint64 positionMs = 0;
        qint64 durationMs = 0;
        bool done = false;
        qint64 updatedAtMs = 0;
    };

    void loadSubscriptions();
    void saveSubscriptions();
    void loadProgress();
    void saveProgress() const;
    void pruneProgress();
    void updateEpisodeInList(const QString& url);
    void enrichEpisodes();
    void setLoading(bool on);

    QNetworkAccessManager net_;
    QNetworkReply* searchReply_ = nullptr;
    QNetworkReply* feedReply_ = nullptr;
    QVariantList results_;
    QVariantList subscriptions_;
    QVariantList episodes_;
    QHash<QString, Progress> progress_;
    QString currentTitle_;
    QString error_;
    bool loading_ = false;
    quint64 generation_ = 0;
};

} // namespace cadence
