#include "engine_errors.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QStringList>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <iterator>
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
    const auto dir = QStringLiteral("/tmp/cadence-errors-%1-%2").arg(stamp).arg(rd());
    QDir().mkpath(dir);
    qputenv("XDG_CONFIG_HOME", dir.toUtf8());
    return new QCoreApplication(argc, argv);
}
} // namespace

TEST_CASE("describeEngineError gives every code its own non-empty message") {
    ensureApp();
    constexpr EngineError codes[] = {
        EngineError::None,
        EngineError::CommandQueueFull,
        EngineError::AudioBackendUnavailable,
        EngineError::OutputDeviceOpen,
        EngineError::OutputDeviceStart,
        EngineError::DeviceLost,
        EngineError::DeviceStalled,
        EngineError::DecodeOpen,
        EngineError::DecodeStreamInfo,
        EngineError::NoAudioStream,
        EngineError::CodecInit,
        EngineError::ResamplerInit,
        EngineError::ReadError,
        EngineError::DemuxerStall,
    };
    QStringList seen;
    for (const EngineError code : codes) {
        const QString message = describeEngineError(code);
        REQUIRE_FALSE(message.isEmpty());
        REQUIRE_FALSE(seen.contains(message));
        seen << message;
    }
    REQUIRE(seen.size() == static_cast<qsizetype>(std::size(codes)));
}

TEST_CASE("describeEngineError appends the technical detail in parentheses") {
    ensureApp();
    const QString plain = describeEngineError(EngineError::DecodeOpen);
    REQUIRE_FALSE(plain.contains(QLatin1Char('(')));
    REQUIRE(describeEngineError(EngineError::DecodeOpen, QString()) == plain);
    REQUIRE(describeEngineError(EngineError::DecodeOpen, QStringLiteral("Invalid data found")) ==
            plain + QStringLiteral(" (Invalid data found)"));
}
