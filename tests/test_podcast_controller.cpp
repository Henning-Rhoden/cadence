#include "podcast_controller.hpp"

#include <QCoreApplication>
#include <QSettings>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace cadence;

namespace {
QCoreApplication* ensureApp() {
    // Keep podcast settings out of the real user configuration.
    qputenv("XDG_CONFIG_HOME", "/tmp/cadence-test-config-podcast");
    if (QCoreApplication::instance()) {
        QCoreApplication::setOrganizationName(QStringLiteral("CadenceTest"));
        QCoreApplication::setApplicationName(QStringLiteral("CadenceTests"));
        return QCoreApplication::instance();
    }
    static int argc = 1;
    static char arg0[] = "cadence_tests";
    static char* argv[] = {arg0, nullptr};
    QCoreApplication::setOrganizationName(QStringLiteral("CadenceTest"));
    QCoreApplication::setApplicationName(QStringLiteral("CadenceTests"));
    return new QCoreApplication(argc, argv);
}

void clearPodcastSettings() {
    QSettings s;
    s.remove(QStringLiteral("podcasts/progress"));
    s.remove(QStringLiteral("podcasts/subscriptions"));
    s.sync();
}
} // namespace

TEST_CASE("PodcastController parses RSS with nested HTML and numeric entities") {
    ensureApp();
    PodcastController pc;
    const QByteArray rss = R"(<?xml version="1.0"?>
<rss version="2.0"><channel><title>Show</title>
<item>
  <title>Episode 1</title>
  <pubDate>Mon, 01 Jan 2024 10:00:00 GMT</pubDate>
  <description><![CDATA[<p>Hello <b>world</b> &#39;quoted&#39; &#x26; more</p>]]></description>
  <enclosure url="https://example.com/ep1.mp3" type="audio/mpeg" length="1234"/>
</item>
</channel></rss>)";
    pc.parseFeed(rss);
    REQUIRE(pc.episodes().size() == 1);
    const auto ep = pc.episodes().at(0).toMap();
    REQUIRE(ep.value(QStringLiteral("title")).toString() == QStringLiteral("Episode 1"));
    REQUIRE(ep.value(QStringLiteral("url")).toString() == QStringLiteral("https://example.com/ep1.mp3"));
    REQUIRE(ep.value(QStringLiteral("description")).toString() ==
            QStringLiteral("Hello world 'quoted' & more"));
}

TEST_CASE("PodcastController parses Atom entries with link href and summary") {
    ensureApp();
    PodcastController pc;
    const QByteArray atom = R"(<?xml version="1.0"?>
<feed xmlns="http://www.w3.org/2005/Atom"><title>Atom Show</title>
<entry>
  <title>Atom Episode</title>
  <published>2024-02-03T12:00:00Z</published>
  <link rel="alternate" href="https://example.com/page"/>
  <link rel="enclosure" href="https://example.com/atom.mp3" type="audio/mpeg" length="99"/>
  <summary type="html">&lt;p&gt;Summary &amp;amp; text&lt;/p&gt;</summary>
</entry>
</feed>)";
    pc.parseFeed(atom);
    REQUIRE(pc.episodes().size() == 1);
    const auto ep = pc.episodes().at(0).toMap();
    REQUIRE(ep.value(QStringLiteral("title")).toString() == QStringLiteral("Atom Episode"));
    REQUIRE(ep.value(QStringLiteral("url")).toString() == QStringLiteral("https://example.com/atom.mp3"));
    REQUIRE(ep.value(QStringLiteral("date")).toString() == QStringLiteral("2024-02-03T12:00:00Z"));
    REQUIRE(ep.value(QStringLiteral("description")).toString() == QStringLiteral("Summary & text"));
}

TEST_CASE("PodcastController parses episode durations into milliseconds") {
    ensureApp();
    clearPodcastSettings();
    PodcastController pc;
    const QByteArray rss = R"(<?xml version="1.0"?>
<rss version="2.0"><channel><title>Show</title>
<item><title>Long</title><duration>01:02:03</duration>
  <enclosure url="https://example.com/long.mp3" type="audio/mpeg"/></item>
<item><title>Short</title><duration>05:30</duration>
  <enclosure url="https://example.com/short.mp3" type="audio/mpeg"/></item>
<item><title>Seconds</title><duration>90</duration>
  <enclosure url="https://example.com/sec.mp3" type="audio/mpeg"/></item>
<item><title>Day</title><duration>1:02:03:00</duration>
  <enclosure url="https://example.com/day.mp3" type="audio/mpeg"/></item>
</channel></rss>)";
    pc.parseFeed(rss);
    REQUIRE(pc.episodes().size() == 4);
    REQUIRE(pc.episodes().at(0).toMap().value(QStringLiteral("durationMs")).toLongLong() == 3723000);
    REQUIRE(pc.episodes().at(1).toMap().value(QStringLiteral("durationMs")).toLongLong() == 330000);
    REQUIRE(pc.episodes().at(2).toMap().value(QStringLiteral("durationMs")).toLongLong() == 90000);
    REQUIRE(pc.episodes().at(3).toMap().value(QStringLiteral("durationMs")).toLongLong() == 0);
}

TEST_CASE("PodcastController stores episode progress and marks episodes done") {
    ensureApp();
    clearPodcastSettings();
    PodcastController pc;
    const QByteArray rss = R"(<?xml version="1.0"?>
<rss version="2.0"><channel><title>Show</title>
<item><title>Episode</title><duration>10:00</duration>
  <enclosure url="https://example.com/ep.mp3" type="audio/mpeg"/></item>
</channel></rss>)";
    pc.parseFeed(rss);
    const QString url = QStringLiteral("https://example.com/ep.mp3");
    REQUIRE(pc.resumePositionFor(url) == 0);

    // A position in the middle is remembered and exposed to the episode list.
    pc.recordProgress(url, 300000, 600000);
    REQUIRE(pc.resumePositionFor(url) == 300000);
    REQUIRE_FALSE(pc.isEpisodeDone(url));
    auto ep = pc.episodes().at(0).toMap();
    REQUIRE(ep.value(QStringLiteral("done")).toBool() == false);
    REQUIRE(ep.value(QStringLiteral("progressMs")).toLongLong() == 300000);
    REQUIRE(ep.value(QStringLiteral("progressFraction")).toDouble() == Catch::Approx(0.5));

    // Small jitter does not rewrite the stored position, larger steps do.
    pc.recordProgress(url, 300500, 600000);
    REQUIRE(pc.resumePositionFor(url) == 300000);
    pc.recordProgress(url, 420000, 600000);
    REQUIRE(pc.resumePositionFor(url) == 420000);

    // Hearing 95 % marks the episode as done and clears the resume position.
    pc.recordProgress(url, 580000, 600000);
    REQUIRE(pc.isEpisodeDone(url));
    REQUIRE(pc.resumePositionFor(url) == 0);
    ep = pc.episodes().at(0).toMap();
    REQUIRE(ep.value(QStringLiteral("done")).toBool());
    REQUIRE(ep.value(QStringLiteral("progressFraction")).toDouble() == Catch::Approx(0.0));

    // A new controller (restart) reads the same state back from QSettings.
    {
        PodcastController reloaded;
        REQUIRE(reloaded.isEpisodeDone(url));
        reloaded.setEpisodeDone(url, false);
        REQUIRE_FALSE(reloaded.isEpisodeDone(url));
        reloaded.parseFeed(rss);
        REQUIRE_FALSE(reloaded.episodes().at(0).toMap().value(QStringLiteral("done")).toBool());
        reloaded.recordProgress(url, 120000, 600000);
    }
    {
        PodcastController reloaded;
        reloaded.parseFeed(rss);
        REQUIRE(reloaded.resumePositionFor(url) == 120000);
        reloaded.clearEpisodeProgress(url);
        REQUIRE(reloaded.resumePositionFor(url) == 0);
        REQUIRE(reloaded.episodes().at(0).toMap().value(QStringLiteral("progressMs")).toLongLong() == 0);
    }
    clearPodcastSettings();
}

TEST_CASE("PodcastController drops episodes and subscriptions with non-http URLs") {
    ensureApp();
    clearPodcastSettings();
    PodcastController pc;
    const QByteArray rss = R"RSS(<?xml version="1.0"?>
<rss version="2.0"><channel><title>Show</title>
<item><title>Local</title><enclosure url="file:///etc/passwd" type="audio/mpeg"/></item>
<item><title>Script</title><enclosure url="javascript:alert(1)" type="audio/mpeg"/></item>
<item><title>Relative</title><enclosure url="/relative.mp3" type="audio/mpeg"/></item>
<item><title>Good</title><enclosure url="https://example.com/good.mp3" type="audio/mpeg"/></item>
</channel></rss>)RSS";
    pc.parseFeed(rss);
    REQUIRE(pc.episodes().size() == 1);
    REQUIRE(pc.episodes().at(0).toMap().value(QStringLiteral("url")).toString() ==
            QStringLiteral("https://example.com/good.mp3"));

    const QByteArray atom = R"ATOM(<?xml version="1.0"?>
<feed xmlns="http://www.w3.org/2005/Atom"><entry>
  <title>Fallback</title>
  <link rel="enclosure" href="file:///bad.mp3"/>
  <link rel="alternate" href="https://example.com/page.mp3"/>
</entry></feed>)ATOM";
    pc.parseFeed(atom);
    REQUIRE(pc.episodes().size() == 1);
    REQUIRE(pc.episodes().at(0).toMap().value(QStringLiteral("url")).toString() ==
            QStringLiteral("https://example.com/page.mp3"));

    pc.toggleSubscription(QVariantMap{{QStringLiteral("feedUrl"), QStringLiteral("file:///feed.xml")}});
    pc.toggleSubscription(
        QVariantMap{{QStringLiteral("feedUrl"), QStringLiteral("https://example.com/feed.xml")}});
    REQUIRE(pc.subscriptions().size() == 1);
    REQUIRE(pc.subscriptions().at(0).toMap().value(QStringLiteral("feedUrl")).toString() ==
            QStringLiteral("https://example.com/feed.xml"));

    // A damaged stored list is cleaned on load as well.
    QSettings s;
    const QByteArray stored = R"([{"feedUrl":"file:///bad.xml"},{"feedUrl":"https://example.com/ok.xml"}])";
    s.setValue(QStringLiteral("podcasts/subscriptions"), stored);
    s.sync();
    PodcastController reloaded;
    REQUIRE(reloaded.subscriptions().size() == 1);
    REQUIRE(reloaded.subscriptions().at(0).toMap().value(QStringLiteral("feedUrl")).toString() ==
            QStringLiteral("https://example.com/ok.xml"));
    clearPodcastSettings();
}

TEST_CASE("PodcastController rejects non-http feed URLs") {
    ensureApp();
    PodcastController pc;
    bool failed = false;
    QObject::connect(&pc, &PodcastController::failed, [&failed](const QString&) { failed = true; });
    pc.openFeedUrl(QStringLiteral("file:///etc/passwd"), QStringLiteral("bad"));
    REQUIRE(failed);
    REQUIRE_FALSE(pc.loading());
}

TEST_CASE("PodcastController clears loading when an invalid URL replaces a running feed request") {
    ensureApp();
    PodcastController pc;
    int failed = 0;
    QObject::connect(&pc, &PodcastController::failed, [&failed](const QString&) { ++failed; });
    pc.openFeedUrl(QStringLiteral("http://127.0.0.1:1/feed.xml"), QStringLiteral("slow"));
    REQUIRE(pc.loading());
    pc.openFeedUrl(QStringLiteral("file:///etc/passwd"), QStringLiteral("bad"));
    REQUIRE_FALSE(pc.loading());
    REQUIRE(failed == 1);
}
