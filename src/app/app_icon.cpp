#include "app_icon.hpp"

#include <algorithm>

namespace cadence {

namespace {
int normalized(int index) {
    return std::clamp(index, 0, kAppIconCount - 1);
}
} // namespace

QString appIconResource(int index) {
    const int i = normalized(index);
    if (i == 0)
        return QStringLiteral("qrc:/qt/qml/Cadence/icons/cadence.svg");
    return QStringLiteral("qrc:/qt/qml/Cadence/icons/cadence-%1.svg").arg(i + 1);
}

QStringList appIconResources() {
    QStringList out;
    out.reserve(kAppIconCount);
    for (int i = 0; i < kAppIconCount; ++i)
        out << appIconResource(i);
    return out;
}

QIcon loadAppIcon(int index) {
    const int i = normalized(index);
    if (i == 0) {
        const QIcon themed = QIcon::fromTheme(QStringLiteral("cadence"));
        if (!themed.isNull())
            return themed;
    }
    // QML needs the qrc:/ URL form; QIcon resolves the classic :/ resource path.
    QString path = appIconResource(i);
    if (path.startsWith(QStringLiteral("qrc:/")))
        path.remove(0, 3);
    return QIcon(path);
}

} // namespace cadence
