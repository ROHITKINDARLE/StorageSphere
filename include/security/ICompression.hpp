/**
 * @file ICompression.hpp
 * @brief Interface for lossless compression/decompression of chunk data.
 *
 * Phase 1: Interface only — no zlib dependency yet.
 * Phase 3+: Concrete zstd or zlib implementation.
 *
 * Compression is applied before encryption in the chunk pipeline:
 *   raw_data → compress → encrypt → write_to_disk
 *
 * @namespace storagesphere::security
 */

#pragma once

#include "common/Result.hpp"

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace storagesphere::security {

/**
 * @brief Abstract compression interface.
 *
 * Purpose:
 *   Reduce on-disk footprint of chunk data before storage.
 *
 * Responsibilities:
 *   - Compress an arbitrary byte buffer.
 *   - Decompress a compressed buffer back to its original form.
 *   - Report algorithm name and compression level.
 *
 * Public methods:
 *   - compress()        — compress an input span.
 *   - decompress()      — decompress; caller provides expected output size hint.
 *   - algorithm_name()  — returns "zstd" or "zlib".
 *   - compression_level()— returns the configured level (1–22 for zstd).
 *
 * Relationships:
 *   - Injected into ChunkManager as an optional transformation step.
 *   - Compression may be disabled per-file via StorageEngine policy.
 *
 * Future responsibilities:
 *   - Phase 3: Zstd dictionary training for similar-content chunks.
 *   - Phase 4: Adaptive compression level based on chunk content entropy.
 */
class ICompression {
public:
    virtual ~ICompression() = default;

    ICompression(const ICompression&)            = delete;
    ICompression& operator=(const ICompression&) = delete;
    ICompression(ICompression&&)                 = default;
    ICompression& operator=(ICompression&&)      = default;

    /// Compresses @p input and returns the compressed bytes.
    [[nodiscard]] virtual storagesphere::Result<std::vector<std::byte>>
    compress(std::span<const std::byte> input) const = 0;

    /// Decompresses @p input; @p expected_size is an optional capacity hint.
    [[nodiscard]] virtual storagesphere::Result<std::vector<std::byte>>
    decompress(std::span<const std::byte> input,
               std::size_t expected_size = 0) const = 0;

    /// Human-readable algorithm name (e.g., "zstd", "zlib").
    [[nodiscard]] virtual std::string_view algorithm_name() const noexcept = 0;

    /// Compression level in the range meaningful to the algorithm.
    [[nodiscard]] virtual std::int32_t compression_level() const noexcept = 0;

protected:
    ICompression() = default;
};

using CompressionPtr = std::shared_ptr<ICompression>;

} // namespace storagesphere::security
