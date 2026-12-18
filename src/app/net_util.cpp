#include "net_util.hpp"

#include <QIODevice>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QVariant>

namespace cadence {

std::optional<QByteArray> readBounded(QIODevice* device, qint64 maxBytes) {
    if (!device || maxBytes < 0)
        return std::nullopt;
    QByteArray out;
    while (true) {
        const qint64 remaining = maxBytes - out.size();
        const QByteArray data = device->read(remaining + 1);
        if (data.isEmpty())
            break;
        out += data;
        if (out.size() > maxBytes)
            return std::nullopt;
    }
    if (device->isOpen() && device->bytesAvailable() > 0)
        return std::nullopt;
    return out;
}

bool declaredSizeWithin(QNetworkReply* reply, qint64 maxBytes) {
    if (!reply)
        return false;
    const QVariant header = reply->header(QNetworkRequest::ContentLengthHeader);
    if (!header.isValid())
        return true;
    bool ok = false;
    const qint64 declared = header.toLongLong(&ok);
    return !ok || declared < 0 || declared <= maxBytes;
}

} // namespace cadence
