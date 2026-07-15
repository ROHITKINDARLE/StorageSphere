/**
 * @file ZLibCompression.hpp
 * @brief Stub zlib/zstd compression implementation header.
 */

#pragma once

#include "security/ICompression.hpp"
#include "logging/ILogger.hpp"

namespace storagesphere::security {

/**
 * @brief Stub compression implementation (Phase 1 — no zlib dependency).
 *
 * Returns input bytes unchanged. Phase 3+ replaces with real zstd/zlib calls.
 * Constructor injection: ILogger for Phase 1 warnings.
 */
class ZLibCompression final : public ICompression {
public:
    explicit ZLibCompression(storagesphere::logging::Logger logger,
                              std::int32_t level = 6);

    [[nodiscard]] storagesphere::Result<std::vector<std::byte>>
    compress(std::span<const std::byte> input) const override;

    [[nodiscard]] storagesphere::Result<std::vector<std::byte>>
    decompress(std::span<const std::byte> input,
               std::size_t expected_size = 0) const override;

    [[nodiscard]] std::string_view algorithm_name()    const noexcept override;
    [[nodiscard]] std::int32_t     compression_level() const noexcept override;

private:
    storagesphere::logging::Logger logger_;
    std::int32_t level_;
};

[[nodiscard]] CompressionPtr make_zlib_compression(
    storagesphere::logging::Logger logger, std::int32_t level = 6);

} // namespace storagesphere::security
