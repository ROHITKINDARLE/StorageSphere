/**
 * @file ZLibCompression.cpp
 * @brief Stub zlib compression implementation (Phase 1).
 *
 * Phase 3 integration: replace compress()/decompress() with:
 *   #include <zlib.h>
 *   compress2(dest, &destLen, src, srcLen, level_);
 */

#include "security/ZLibCompression.hpp"

namespace storagesphere::security {

ZLibCompression::ZLibCompression(storagesphere::logging::Logger logger,
                                  std::int32_t level)
    : logger_(std::move(logger)), level_(level) {}

storagesphere::Result<std::vector<std::byte>>
ZLibCompression::compress(std::span<const std::byte> input) const {
    logger_->warning("[ZLibCompression] STUB: compression not implemented — "
                     "returning data unchanged.");
    return storagesphere::Result<std::vector<std::byte>>::Ok(
        std::vector<std::byte>(input.begin(), input.end()));
}

storagesphere::Result<std::vector<std::byte>>
ZLibCompression::decompress(std::span<const std::byte> input,
                              std::size_t /*expected_size*/) const {
    logger_->warning("[ZLibCompression] STUB: decompression not implemented — "
                     "returning data unchanged.");
    return storagesphere::Result<std::vector<std::byte>>::Ok(
        std::vector<std::byte>(input.begin(), input.end()));
}

std::string_view ZLibCompression::algorithm_name() const noexcept {
    return "zlib (stub)";
}

std::int32_t ZLibCompression::compression_level() const noexcept {
    return level_;
}

CompressionPtr make_zlib_compression(storagesphere::logging::Logger logger,
                                      std::int32_t level) {
    return std::make_shared<ZLibCompression>(std::move(logger), level);
}

} // namespace storagesphere::security
