#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>

class QNetworkReply;

namespace cadence {

/// Podcast discovery through the public iTunes search API, subscriptions in QSettings and
/// episode lists parsed from the publisher's RSS feed.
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

    /// Parses an RSS 2.0 or Atom feed into episodes. Public for unit tests.
    void parseFeed(const QByteArray& data);

  signals:
    void resultsChanged();
    void subscriptionsChanged();
    void episodesChanged();
    void loadingChanged();
    void failed(const QString& message);

  private:
    void loadSubscriptions();
    void saveSubscriptions();
    void setLoading(bool on);

    QNetworkAccessManager net_;
    QNetworkReply* searchReply_ = nullptr;
    QNetworkReply* feedReply_ = nullptr;
    QVariantList results_;
    QVariantList subscriptions_;
    QVariantList episodes_;
    QString currentTitle_;
    QString error_;
    bool loading_ = false;
    quint64 generation_ = 0;
};

} // namespace cadence
