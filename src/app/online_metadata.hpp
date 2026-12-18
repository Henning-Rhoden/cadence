#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QVariantList>

class QNetworkReply;

namespace cadence {

/// MusicBrainz release search + Cover Art Archive front image download.
class OnlineMetadata : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString error READ error NOTIFY resultsChanged)

  public:
    explicit OnlineMetadata(QObject* parent = nullptr);
    ~OnlineMetadata() override;

    QVariantList results() const { return results_; }
    bool loading() const { return loading_; }
    QString error() const { return error_; }

    Q_INVOKABLE void search(const QString& artist, const QString& album);
    Q_INVOKABLE void downloadCover(const QString& releaseId);
    Q_INVOKABLE void clear();

    /// Escapes a value for a MusicBrainz Lucene query term (backslash and quote).
    static QString escapeQueryTerm(const QString& value);

  signals:
    void resultsChanged();
    void loadingChanged();
    void coverReady(const QString& localFile);
    void failed(const QString& message);

  private:
    void setLoading(bool on);

    QNetworkAccessManager net_;
    QNetworkReply* searchReply_ = nullptr;
    QNetworkReply* coverReply_ = nullptr;
    QVariantList results_;
    QString error_;
    bool loading_ = false;
    quint64 generation_ = 0;
    QString lastCoverFile_;
};

} // namespace cadence
