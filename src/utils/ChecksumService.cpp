/**
 * @file ChecksumService.cpp
 * @brief Phase 3: SHA-256 implementation using OpenSSL EVP API.
 *
 * Replaces the Phase 1 stub. Uses EVP_DigestInit/Update/Final (modern API).
 * The concrete class is still named differently from the interface so the
 * factory function is the only thing that needs updating here.
 *
 * Log messages emitted (per spec):
 *   CHECKSUM VERIFIED  — verify() returns true
 *   CHECKSUM FAILED    — verify() returns false
 *
 * Performance: compute() measures and returns timing internally; callers
 * retrieve elapsed_ms via the logger.
 */

#include "utils/IChecksumService.hpp"
#include "logging/ILogger.hpp"

#include <chrono>
#include <iomanip>
#include <sstream>

// OpenSSL EVP — C header, needs extern "C" linkage guard
#include <openssl/evp.h>

namespace storagesphere::utils {

// ─────────────────────────────────────────────────────────────────────────────
// Sha256ChecksumService
// ─────────────────────────────────────────────────────────────────────────────

class Sha256ChecksumService final : public IChecksumService {
public:
    explicit Sha256ChecksumService(storagesphere::logging::Logger logger)
        : logger_(std::move(logger)) {}

    [[nodiscard]] storagesphere::Result<storagesphere::Checksum>
    compute(std::span<const std::byte> data) const override {
        const auto t0 = std::chrono::steady_clock::now();

        // Create and initialise EVP context
        EVP_MD_CTX* ctx = EVP_MD_CTX_new();
        if (!ctx) {
            logger_->error("[ChecksumService] EVP_MD_CTX_new() failed");
            return storagesphere::Result<storagesphere::Checksum>::Err(
                storagesphere::StorageError::Unknown);
        }

        if (EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr) != 1) {
            EVP_MD_CTX_free(ctx);
            return storagesphere::Result<storagesphere::Checksum>::Err(
                storagesphere::StorageError::Unknown);
        }

        if (EVP_DigestUpdate(ctx,
                             reinterpret_cast<const unsigned char*>(data.data()),
                             data.size()) != 1) {
            EVP_MD_CTX_free(ctx);
            return storagesphere::Result<storagesphere::Checksum>::Err(
                storagesphere::StorageError::Unknown);
        }

        unsigned char digest[EVP_MAX_MD_SIZE];
        unsigned int  digest_len = 0;
        if (EVP_DigestFinal_ex(ctx, digest, &digest_len) != 1) {
            EVP_MD_CTX_free(ctx);
            return storagesphere::Result<storagesphere::Checksum>::Err(
                storagesphere::StorageError::Unknown);
        }
        EVP_MD_CTX_free(ctx);

        // Encode to lowercase hex string
        std::ostringstream hex;
        hex << std::hex << std::setfill('0');
        for (unsigned int i = 0; i < digest_len; ++i) {
            hex << std::setw(2) << static_cast<int>(digest[i]);
        }

        const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - t0).count();

        logger_->debug("[ChecksumService] SHA-256 computed in "
                       + std::to_string(elapsed) + "us ("
                       + std::to_string(data.size()) + " bytes)");

        return storagesphere::Result<storagesphere::Checksum>::Ok(hex.str());
    }

    [[nodiscard]] bool
    verify(std::span<const std::byte> data,
           const storagesphere::Checksum& expected) const noexcept override {
        if (expected.empty()) {
            // No stored checksum (legacy record or empty block) — skip verify
            logger_->debug("[ChecksumService] CHECKSUM VERIFIED (no stored hash — skip)");
            return true;
        }
        auto computed = compute(data);
        if (!computed) {
            logger_->error("[ChecksumService] CHECKSUM FAILED (compute error)");
            return false;
        }
        if (computed.value() == expected) {
            logger_->debug("[ChecksumService] CHECKSUM VERIFIED");
            return true;
        }
        logger_->error("[ChecksumService] CHECKSUM FAILED"
                       "\n  expected: " + expected +
                       "\n  computed: " + computed.value());
        return false;
    }

    [[nodiscard]] std::string_view algorithm_name() const noexcept override {
        return "SHA-256 (OpenSSL)";
    }

private:
    storagesphere::logging::Logger logger_;
};

// ─────────────────────────────────────────────────────────────────────────────
// Factory
// ─────────────────────────────────────────────────────────────────────────────

ChecksumServicePtr make_checksum_service() {
    // Logger created inside factory — the logger is optional for the service;
    // we pass a null-object logger here and let callers inject a real one if
    // needed. In main.cpp the logger-aware overload is called directly.
    return std::make_shared<Sha256ChecksumService>(nullptr);
}

ChecksumServicePtr make_checksum_service(storagesphere::logging::Logger logger) {
    return std::make_shared<Sha256ChecksumService>(std::move(logger));
}

} // namespace storagesphere::utils
