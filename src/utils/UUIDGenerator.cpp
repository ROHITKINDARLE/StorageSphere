/**
 * @file UUIDGenerator.cpp
 * @brief RandomIdGenerator — UUID v4 concrete implementation of IIdGenerator.
 *
 * This is the Phase 1 concrete ID generator. It implements IIdGenerator
 * using RFC-4122 Version 4 (random) UUIDs backed by std::mt19937.
 *
 * Plugging in a different strategy (Snowflake, ULID, sequential) requires
 * only a different factory call at the composition root — no changes to
 * FileMetadataImpl, BlockMetadataImpl, or any other dependent.
 *
 * Future implementations:
 *   - Phase 3: SnowflakeIdGenerator for time-ordered, distributed-safe IDs.
 *   - Tests  : SequentialIdGenerator for deterministic "id-1", "id-2" IDs.
 */

#include "utils/IIdGenerator.hpp"

#include <algorithm>
#include <array>
#include <iomanip>
#include <mutex>
#include <random>
#include <regex>
#include <sstream>

namespace storagesphere::utils {

/**
 * @brief UUID v4 implementation of IIdGenerator.
 *
 * Thread-safe: a mutex guards the shared PRNG state.
 * Format: xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx
 *         where 4 = version, y ∈ {8,9,a,b} = RFC-4122 variant 1.
 */
class RandomIdGenerator final : public IIdGenerator {
public:
    RandomIdGenerator()
        : rng_(std::random_device{}())
        , nibble_dist_(0x0, 0xF)
    {}

    [[nodiscard]] std::string generate() const override {
        std::lock_guard lock(mutex_);

        // Build 16 random bytes
        std::array<std::uint8_t, 16> bytes{};
        for (auto& b : bytes) {
            b = static_cast<std::uint8_t>(
                    (nibble_dist_(rng_) << 4) | nibble_dist_(rng_));
        }

        // Set version 4: top nibble of byte 6 = 0100
        bytes[6] = (bytes[6] & 0x0F) | 0x40;

        // Set variant 1: top two bits of byte 8 = 10xx xxxx
        bytes[8] = (bytes[8] & 0x3F) | 0x80;

        // Format: 8-4-4-4-12 groups separated by hyphens
        std::ostringstream ss;
        ss << std::hex;
        auto emit = [&](std::uint8_t b) {
            ss << std::setw(2) << std::setfill('0') << static_cast<int>(b);
        };

        for (int i = 0;  i < 4;  ++i) { emit(bytes[i]); } ss << '-';
        for (int i = 4;  i < 6;  ++i) { emit(bytes[i]); } ss << '-';
        for (int i = 6;  i < 8;  ++i) { emit(bytes[i]); } ss << '-';
        for (int i = 8;  i < 10; ++i) { emit(bytes[i]); } ss << '-';
        for (int i = 10; i < 16; ++i) { emit(bytes[i]); }

        return ss.str();
    }

    [[nodiscard]] bool is_valid(std::string_view id) const noexcept override {
        // RFC-4122 v4 pattern with version '4' and variant {8,9,a,b}
        static const std::regex uuid_re(
            R"([0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12})",
            std::regex::icase);
        return std::regex_match(std::string(id), uuid_re);
    }

    [[nodiscard]] std::string_view scheme_name() const noexcept override {
        return "UUID-v4";
    }

private:
    mutable std::mt19937                          rng_;
    mutable std::uniform_int_distribution<int>   nibble_dist_;
    mutable std::mutex                            mutex_;
};

// ─────────────────────────────────────────────────────────────────────────────
// Public factory
// ─────────────────────────────────────────────────────────────────────────────

IdGeneratorPtr make_id_generator() {
    return std::make_shared<RandomIdGenerator>();
}

} // namespace storagesphere::utils
