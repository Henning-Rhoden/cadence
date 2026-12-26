#include "radio_controller.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>
#include <QUrlQuery>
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

TEST_CASE("RadioController removes a favourite passed from its own list") {
    ensureApp();
    const CleanRadioFavorites clean;
    RadioController c;
    c.toggleFavorite(station("https://example.org/a", "Alpha"));
    REQUIRE(c.favorites().size() == 1);

    c.toggleFavorite(c.favorites().first().toMap());
    REQUIRE(c.favorites().isEmpty());
    RadioController reloaded;
    REQUIRE(reloaded.favorites().isEmpty());
}

TEST_CASE("RadioController ignores favourites without a valid HTTP stream URL") {
    ensureApp();
    const CleanRadioFavorites clean;
    RadioController c;
    c.toggleFavorite(QVariantMap{});
    c.toggleFavorite(QVariantMap{{QStringLiteral("name"), QStringLiteral("No URL")}});
    c.toggleFavorite(station("", "Empty URL"));
    c.toggleFavorite(station("file:///etc/passwd", "Local"));
    c.toggleFavorite(station("javascript:alert(1)", "Script"));
    c.toggleFavorite(station("https://", "No host"));
    REQUIRE(c.favorites().isEmpty());

    c.toggleFavorite(station("  https://example.org/ok  ", "Trimmed"));
    REQUIRE(c.favorites().size() == 1);
    REQUIRE(c.favorites().first().toMap().value(QStringLiteral("url")).toString() ==
            QStringLiteral("https://example.org/ok"));

    // A damaged stored list is cleaned when it is loaded.
    QSettings s;
    const QByteArray stored =
        R"([{"url":"file:///bad","name":"Bad"},{"url":"https://example.org/ok","name":"Ok"}])";
    s.setValue(QStringLiteral("radio/favorites"), stored);
    s.sync();
    RadioController reloaded;
    REQUIRE(reloaded.favorites().size() == 1);
    REQUIRE(reloaded.favorites().first().toMap().value(QStringLiteral("name")).toString() ==
            QStringLiteral("Ok"));
}

TEST_CASE("RadioController caps stored favourites at 200 and drops the oldest") {
    ensureApp();
    const CleanRadioFavorites clean;
    RadioController c;
    for (int i = 0; i < 201; ++i)
        c.toggleFavorite(station(QStringLiteral("https://example.org/%1").arg(i).toLatin1(),
                                 QStringLiteral("S%1").arg(i).toLatin1()));
    REQUIRE(c.favorites().size() == 200);
    REQUIRE_FALSE(c.isFavorite(station("https://example.org/0", "S0")));
    REQUIRE(c.isFavorite(station("https://example.org/1", "S1")));
    REQUIRE(c.isFavorite(station("https://example.org/200", "S200")));
}

TEST_CASE("RadioController search URL lower-cases tags and maps countries") {
    const QUrl tagOnly =
        RadioController::buildSearchUrl(QStringLiteral("all.api.radio-browser.info"), QStringLiteral("  "),
                                        QStringLiteral("  Jazz "), QStringLiteral(""));
    const QUrlQuery tagQuery(tagOnly);
    REQUIRE(tagOnly.host() == QStringLiteral("all.api.radio-browser.info"));
    REQUIRE(tagQuery.queryItemValue(QStringLiteral("tag")) == QStringLiteral("jazz"));
    REQUIRE_FALSE(tagQuery.hasQueryItem(QStringLiteral("name")));
    REQUIRE_FALSE(tagQuery.hasQueryItem(QStringLiteral("country")));
    REQUIRE_FALSE(tagQuery.hasQueryItem(QStringLiteral("countrycode")));
    REQUIRE(tagQuery.queryItemValue(QStringLiteral("limit")) == QStringLiteral("40"));
    REQUIRE(tagQuery.queryItemValue(QStringLiteral("hidebroken")) == QStringLiteral("true"));

    const QUrl german =
        RadioController::buildSearchUrl(QStringLiteral("de1.api.radio-browser.info"), QStringLiteral(" DLF "),
                                        QStringLiteral("Klassik"), QStringLiteral("Deutschland"));
    const QUrlQuery germanQuery(german);
    REQUIRE(germanQuery.queryItemValue(QStringLiteral("name")) == QStringLiteral("DLF"));
    REQUIRE(germanQuery.queryItemValue(QStringLiteral("tag")) == QStringLiteral("klassik"));
    REQUIRE(germanQuery.queryItemValue(QStringLiteral("countrycode")) == QStringLiteral("DE"));
    REQUIRE_FALSE(germanQuery.hasQueryItem(QStringLiteral("country")));

    const QUrl austria =
        RadioController::buildSearchUrl(QStringLiteral("de1.api.radio-browser.info"), QStringLiteral(""),
                                        QStringLiteral(""), QStringLiteral("Österreich"));
    REQUIRE(QUrlQuery(austria).queryItemValue(QStringLiteral("countrycode")) == QStringLiteral("AT"));

    const QUrl code =
        RadioController::buildSearchUrl(QStringLiteral("de1.api.radio-browser.info"), QStringLiteral(""),
                                        QStringLiteral(""), QStringLiteral("fr"));
    REQUIRE(QUrlQuery(code).queryItemValue(QStringLiteral("countrycode")) == QStringLiteral("FR"));

    // Unknown country names are passed through as the English country parameter.
    const QUrl unknown =
        RadioController::buildSearchUrl(QStringLiteral("de1.api.radio-browser.info"), QStringLiteral(""),
                                        QStringLiteral(""), QStringLiteral("Narnia"));
    REQUIRE(QUrlQuery(unknown).queryItemValue(QStringLiteral("country")) == QStringLiteral("Narnia"));
    REQUIRE_FALSE(QUrlQuery(unknown).hasQueryItem(QStringLiteral("countrycode")));
}

TEST_CASE("RadioController tries the load balancer before single servers") {
    const QStringList hosts = RadioController::searchHosts();
    REQUIRE(hosts.size() >= 2);
    REQUIRE(hosts.first() == QStringLiteral("all.api.radio-browser.info"));
    REQUIRE(hosts.contains(QStringLiteral("de1.api.radio-browser.info")));
    REQUIRE(hosts.contains(QStringLiteral("de2.api.radio-browser.info")));
}
