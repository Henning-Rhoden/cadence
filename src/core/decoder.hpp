#pragma once
#include "types.hpp"

#include <cstdint>
#include <expected>
#include <memory>
#include <string>
#include <vector>

namespace cadence {

/// Technical failure detail for a decoder operation. The engine forwards `code` to the UI and
/// keeps `detail` for logs, so no user-facing sentence lives in the core library.
struct DecodeFailure {
    EngineError code = EngineError::DecodeOpen;
    std::string detail;
};

/// FFmpeg based decoder: any supported file -> interleaved float32 stereo @ 48 kHz.
class Decoder {
  public:
    enum class Status : std::uint8_t { Ok, Eof, Error };

    static std::expected<std::unique_ptr<Decoder>, DecodeFailure> open(const std::string& path);
    ~Decoder();
    Decoder(const Decoder&) = delete;
    Decoder& operator=(const Decoder&) = delete;

    /// Total length in frames @ 48 kHz (0 if unknown).
    [[nodiscard]] std::int64_t durationFrames() const noexcept;

    /// Technical detail behind Status::Error (empty otherwise).
    [[nodiscard]] const std::string& lastError() const noexcept;
    /// Stable error code behind Status::Error.
    [[nodiscard]] EngineError lastErrorCode() const noexcept;

    /// Sample-accurate seek (seeks to previous keyframe, then discards up to the target).
    bool seek(std::int64_t frame);

    /// Decodes roughly one packet and APPENDS interleaved frames to `out`.
    /// Returns Eof once the stream is fully drained and nothing more was appended.
    Status readInto(std::vector<float>& out);

  private:
    struct Impl;
    explicit Decoder(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> d_;
};

} // namespace cadence
