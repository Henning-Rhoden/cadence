#include "online_metadata.hpp"

#include "net_util.hpp"
#include "types.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringList>
#include <QUrlQuery>
#include <QVariantMap>

namespace cadence {

namespace {
QNetworkRequest mbRequest(const QUrl& url) {
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(kUserAgent));
    req.setRawHeader("Accept", "application/json");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(15000);
    return req;
}
} // namespace

OnlineMetadata::OnlineMetadata(QObject* parent) : QObject(parent) {}

OnlineMetadata::~OnlineMetadata() {
    if (!lastCoverFile_.isEmpty())
        QFile::remove(lastCoverFile_);
}

QString OnlineMetadata::escapeQueryTerm(const QString& value) {
    QString out;
    out.reserve(value.size() + 8);
    for (const QChar c : value) {
        // Lucene query syntax characters must be escaped inside a quoted phrase too.
        if (QStringLiteral("+-!(){}[]^\"~*?:\\/").contains(c))
            out += u'\\';
        out += c;
    }
    return out;
}

void OnlineMetadata::setLoading(bool on) {
    if (loading_ == on)
        return;
    loading_ = on;
    emit loadingChanged();
}

void OnlineMetadata::clear() {
    if (auto* stale = searchReply_) {
        searchReply_ = nullptr;
        disconnect(stale, nullptr, this, nullptr);
        stale->abort();
        stale->deleteLater();
    }
    ++generation_;
    results_.clear();
    error_.clear();
    setLoading(false);
    emit resultsChanged();
}

void OnlineMetadata::search(const QString& artist, const QString& album) {
    if (album.trimmed().isEmpty() && artist.trimmed().isEmpty())
        return;
    clear();
    setLoading(true);
    QUrl url(QStringLiteral("https://musicbrainz.org/ws/2/release"));
    QUrlQuery q;
    QStringList terms;
    if (!album.trimmed().isEmpty())
        terms << QStringLiteral("release:\"%1\"").arg(escapeQueryTerm(album.trimmed()));
    if (!artist.trimmed().isEmpty())
        terms << QStringLiteral("artist:\"%1\"").arg(escapeQueryTerm(artist.trimmed()));
    const QString query = terms.join(QStringLiteral(" AND "));
    q.addQueryItem(QStringLiteral("query"), query);
    q.addQueryItem(QStringLiteral("fmt"), QStringLiteral("json"));
    q.addQueryItem(QStringLiteral("limit"), QStringLiteral("10"));
    url.setQuery(q);
    const quint64 gen = generation_;
    auto* requestReply = net_.get(mbRequest(url));
    searchReply_ = requestReply;
    connect(requestReply, &QNetworkReply::finished, this, [this, requestReply, gen] {
        if (searchReply_ != requestReply)
            return; // a newer request owns the member, leave this stale reply to its aborter
        searchReply_ = nullptr;
        requestReply->deleteLater();
        if (gen != generation_)
            return;
        setLoading(false);
        if (requestReply->error() != QNetworkReply::NoError) {
            error_ = tr("MusicBrainz nicht erreichbar");
            emit resultsChanged();
            return;
        }
        const auto body = readBounded(requestReply, kMaxJsonBytes);
        if (!body) {
            error_ = tr("Antwort von MusicBrainz ist zu groß");
            emit resultsChanged();
            return;
        }
        const auto doc = QJsonDocument::fromJson(*body);
        const auto releases = doc.object().value(QStringLiteral("releases")).toArray();
        results_.clear();
        for (const auto& value : releases) {
            const auto obj = value.toObject();
            QString credit;
            const auto credits = obj.value(QStringLiteral("artist-credit")).toArray();
            for (const auto& c : credits)
                credit += c.toObject().value(QStringLiteral("name")).toString();
            QVariantMap m;
            m.insert(QStringLiteral("id"), obj.value(QStringLiteral("id")).toString());
            m.insert(QStringLiteral("title"), obj.value(QStringLiteral("title")).toString());
            m.insert(QStringLiteral("artist"), credit);
            m.insert(QStringLiteral("date"), obj.value(QStringLiteral("date")).toString());
            m.insert(QStringLiteral("country"), obj.value(QStringLiteral("country")).toString());
            m.insert(QStringLiteral("trackCount"), obj.value(QStringLiteral("track-count")).toInt());
            results_.append(m);
        }
        if (results_.isEmpty())
            error_ = tr("Keine Treffer");
        emit resultsChanged();
    });
}

void OnlineMetadata::downloadCover(const QString& releaseId) {
    static const QRegularExpression kReleaseId(
        QStringLiteral("^[0-9A-Fa-f]{8}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{12}$"));
    if (!kReleaseId.match(releaseId).hasMatch()) {
        emit failed(tr("Ungültige Release-ID"));
        return;
    }
    if (auto* stale = coverReply_) {
        coverReply_ = nullptr;
        disconnect(stale, nullptr, this, nullptr);
        stale->abort();
        stale->deleteLater();
    }
    const QUrl url(QStringLiteral("https://coverartarchive.org/release/%1/front-500").arg(releaseId));
    auto* requestReply = net_.get(mbRequest(url));
    coverReply_ = requestReply;
    connect(requestReply, &QNetworkReply::finished, this, [this, requestReply, releaseId] {
        if (coverReply_ != requestReply)
            return; // a newer cover request owns the member
        coverReply_ = nullptr;
        requestReply->deleteLater();
        if (requestReply->error() != QNetworkReply::NoError) {
            emit failed(tr("Kein Cover gefunden"));
            return;
        }
        if (!declaredSizeWithin(requestReply, kMaxCoverBytes)) {
            emit failed(tr("Cover ist zu groß"));
            return;
        }
        const auto coverData = readBounded(requestReply, kMaxCoverBytes);
        if (!coverData) {
            emit failed(tr("Cover ist zu groß"));
            return;
        }
        // Keep downloaded covers in Cadence's per-user cache, never in the shared temp
        // directory where a predictable name could be pre-created as a symlink.
        QString base = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        if (base.isEmpty())
            base = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
        const QString dir = QDir(base).filePath(QStringLiteral("covers"));
        QString safeId = releaseId;
        safeId.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9-]")), QStringLiteral("_"));
        const QString file = QDir(dir).filePath(QStringLiteral("cadence-cover-%1.jpg").arg(safeId));
        if (dir.isEmpty() || !QDir().mkpath(dir)) {
            emit failed(tr("Cover konnte nicht gespeichert werden"));
            return;
        }
        QSaveFile f(file);
        if (!f.open(QIODevice::WriteOnly) || f.write(*coverData) != coverData->size() || !f.commit()) {
            f.cancelWriting();
            emit failed(tr("Cover konnte nicht gespeichert werden"));
            return;
        }
        if (!lastCoverFile_.isEmpty() && lastCoverFile_ != file)
            QFile::remove(lastCoverFile_);
        lastCoverFile_ = file;
        emit coverReady(file);
    });
}

} // namespace cadence
