#include "radio_controller.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>
#include <QVariantMap>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <random>

using namespace cadence;

namespace {
QCoreApplication* ensureApp() {
    QCoreApplication::setOrganizationName(QStringLiteral("CadenceTest"));
    QCoreApplication::setApplicationName(QStringLiteral("CadenceTests"));
    if (QCoreApplication::instance())
        return QCoreApplication::instance();
    static int argc = 1;
    static char arg0[] = "cadence_tests";
    static char* argv[] = {arg0, nullptr};
    std::random_device rd;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto dir = QStringLiteral("/tmp/cadence-radio-%1-%2").arg(stamp).arg(rd());
    QDir().mkpath(dir);
    qputenv("XDG_CONFIG_HOME", dir.toUtf8());
    return new QCoreApplication(argc, argv);
}

struct CleanRadioFavorites {
    CleanRadioFavorites() {
        QSettings s;
        s.remove(QStringLiteral("radio/favorites"));
        s.sync();
    }
    ~CleanRadioFavorites() {
        QSettings s;
        s.remove(QStringLiteral("radio/favorites"));
        s.sync();
    }
};

QVariantMap station(const char* url, const char* name) {
    return QVariantMap{{QStringLiteral("url"), QString::fromLatin1(url)},
                       {QStringLiteral("name"), QString::fromLatin1(name)}};
}
} // namespace

TEST_CASE("RadioController favourites toggle, persist and reload") {
    ensureApp();
    const CleanRadioFavorites clean;
    const QVariantMap a = station("https://example.org/a", "Alpha");
    const QVariantMap b = station("https://example.org/b", "Beta");

    RadioController c;
    REQUIRE(c.favorites().isEmpty());
    REQUIRE_FALSE(c.isFavorite(a));
    c.toggleFavorite(a);
    REQUIRE(c.isFavorite(a));
    REQUIRE(c.favorites().size() == 1);
    c.toggleFavorite(b);
    REQUIRE(c.favorites().size() == 2);

    // A second controller reads the saved list in the same order.
    RadioController reloaded;
    REQUIRE(reloaded.favorites().size() == 2);
    REQUIRE(reloaded.isFavorite(a));
    REQUIRE(reloaded.isFavorite(b));
    REQUIRE(reloaded.favorites().first().toMap().value(QStringLiteral("name")).toString() ==
            QStringLiteral("Alpha"));

    // Toggling an existing station removes it and persists the removal.
    reloaded.toggleFavorite(a);
    REQUIRE_FALSE(reloaded.isFavorite(a));
    REQUIRE(reloaded.favorites().size() == 1);
    RadioController afterRemove;
    REQUIRE(afterRemove.favorites().size() == 1);
    REQUIRE_FALSE(afterRemove.isFavorite(a));
    REQUIRE(afterRemove.isFavorite(b));
}

TEST_CASE("RadioController ignores favourites without a stream URL") {
    ensureApp();
    const CleanRadioFavorites clean;
    RadioController c;
    c.toggleFavorite(QVariantMap{});
    c.toggleFavorite(QVariantMap{{QStringLiteral("name"), QStringLiteral("No URL")}});
    c.toggleFavorite(station("", "Empty URL"));
    REQUIRE(c.favorites().isEmpty());
    REQUIRE_FALSE(c.isFavorite(QVariantMap{}));
}
