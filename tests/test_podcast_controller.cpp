#include "podcast_controller.hpp"

#include <QCoreApplication>

#include <catch2/catch_test_macros.hpp>

using namespace cadence;

namespace {
QCoreApplication* ensureApp() {
    if (QCoreApplication::instance())
        return QCoreApplication::instance();
    static int argc = 1;
    static char arg0[] = "cadence_tests";
    static char* argv[] = {arg0, nullptr};
    return new QCoreApplication(argc, argv);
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
