#pragma once

#include <QNetworkAccessManager>
#include <QObject>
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
    Q_PROPERTY(QString error READ error NOTIFY stationsChanged)

  public:
    explicit RadioController(QObject* parent = nullptr);

    QVariantList stations() const { return stations_; }
    QVariantList favorites() const { return favorites_; }
    bool loading() const { return loading_; }
    QString error() const { return error_; }

    Q_INVOKABLE void search(const QString& query, const QString& tag = {});
    Q_INVOKABLE void toggleFavorite(const QVariantMap& station);
    Q_INVOKABLE bool isFavorite(const QVariantMap& station) const;
    Q_INVOKABLE void clear();

  signals:
    void stationsChanged();
    void favoritesChanged();
    void loadingChanged();
    void failed(const QString& message);

  private:
    void loadFavorites();
    void saveFavorites();
    void setLoading(bool on);

    QNetworkAccessManager net_;
    QNetworkReply* reply_ = nullptr;
    QVariantList stations_;
    QVariantList favorites_;
    QString error_;
    bool loading_ = false;
    quint64 generation_ = 0;
};

} // namespace cadence
