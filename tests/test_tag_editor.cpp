#include "tag_editor.hpp"
#include "test_wav.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <functional>
#include <random>

using namespace cadence;

namespace {
QCoreApplication* ensureApp() {
    if (QCoreApplication::instance())
        return QCoreApplication::instance();
    static int argc = 1;
    static char arg0[] = "cadence_tests";
    static char* argv[] = {arg0, nullptr};
    std::random_device rd;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto dir = QStringLiteral("/tmp/cadence-te-%1-%2").arg(stamp).arg(rd());
    qputenv("XDG_DATA_HOME", dir.toUtf8());
    qputenv("XDG_CONFIG_HOME", dir.toUtf8());
    return new QCoreApplication(argc, argv);
}

bool waitFor(const std::function<bool()>& done, int timeoutMs = 8000) {
    QElapsedTimer timer;
    timer.start();
    while (!done() && timer.elapsed() < timeoutMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(5);
    }
    return done();
}
} // namespace

TEST_CASE("TagEditor loads existing tags and writes edits back") {
    ensureApp();
    const auto path = test::writeSineWav(1);
    const QString qpath = QString::fromStdString(path.string());

    TagEditor editor;

    QVariantMap loaded;
    bool loadDone = false;
    QObject::connect(&editor, &TagEditor::fieldsLoaded, [&](const QVariantMap& map) {
        loaded = map;
        loadDone = true;
    });
    editor.loadFields({qpath});
    REQUIRE(waitFor([&] { return loadDone; }));
    REQUIRE(editor.busy() == false);
    REQUIRE(loaded.value(QStringLiteral("count")).toInt() == 1);

    bool saveDone = false;
    bool saveOk = false;
    int written = -1;
    QString error;
    int lastProgress = 0;
    QObject::connect(&editor, &TagEditor::saveProgress, [&](int done, int) { lastProgress = done; });
    QObject::connect(&editor, &TagEditor::saveFinished, [&](bool ok, int count, const QString& message) {
        saveOk = ok;
        written = count;
        error = message;
        saveDone = true;
    });
    QVariantMap edits;
    edits.insert(QStringLiteral("title"), QStringLiteral("Neuer Titel"));
    edits.insert(QStringLiteral("artist"), QStringLiteral("Neuer Künstler"));
    editor.saveFields({qpath}, edits);
    REQUIRE(waitFor([&] { return saveDone; }));
    REQUIRE(saveOk);
    REQUIRE(written == 1);
    REQUIRE(error.isEmpty());
    REQUIRE(lastProgress == 1);

    const auto rec = readTrackRecord(path);
    REQUIRE(rec.has_value());
    REQUIRE(rec->title == "Neuer Titel");
    REQUIRE(rec->artist == "Neuer Künstler");

    std::filesystem::remove(path);
}
