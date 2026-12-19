#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

class QNetworkReply;

namespace cadence {

/// Radio-Browser directory search plus locally persisted favourites.
class RadioController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList stations READ stations NOTIFY stationsChanged)
    Q_PROPERTY(QVariantList favorites READ favorites NOTIFY favoritesChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

  public:
    explicit RadioController(QObject* parent = nullptr);

    QVariantList stations() const { return stations_; }
    QVariantList favorites() const { return favorites_; }
    bool loading() const { return loading_; }
    QString error() const { return error_; }

    Q_INVOKABLE void search(const QString& query, const QString& tag = {}, const QString& country = {});
    Q_INVOKABLE void toggleFavorite(const QVariantMap& station);
    Q_INVOKABLE bool isFavorite(const QVariantMap& station) const;
    Q_INVOKABLE void clear();

    /// API hosts in the order they are tried when one is unreachable.
    static QStringList searchHosts();
    /// Builds the search request. Tags are lower-cased because Radio-Browser stores them in
    /// lower case; a German country name is mapped to the station directory's country code.
    static QUrl buildSearchUrl(const QString& host, const QString& query, const QString& tag,
                               const QString& country);

  signals:
    void stationsChanged();
    void favoritesChanged();
    void loadingChanged();
    void errorChanged();
    void failed(const QString& message);

  private:
    void loadFavorites();
    void saveFavorites();
    void setLoading(bool on);
    void setError(const QString& message);
    void startRequest(quint64 generation, const QString& query, const QString& tag, const QString& country,
                      int hostIndex);

    QNetworkAccessManager net_;
    QNetworkReply* reply_ = nullptr;
    QVariantList stations_;
    QVariantList favorites_;
    QString error_;
    bool loading_ = false;
    quint64 generation_ = 0;
};

} // namespace cadence
