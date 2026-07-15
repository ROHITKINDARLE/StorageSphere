/**
 * @file AESEncryption.hpp
 * @brief Stub AES-256-GCM encryption implementation header.
 */

#pragma once

#include "security/IEncryption.hpp"
#include "logging/ILogger.hpp"

namespace storagesphere::security {

/**
 * @brief Stub AES-256-GCM encryption (Phase 1 — no OpenSSL dependency).
 *
 * Returns input bytes unchanged with a Phase 1 warning logged.
 * Phase 3+ replaces the body of encrypt()/decrypt() with OpenSSL EVP calls.
 *
 * Constructor injection: ILogger for Phase 1 warnings.
 */
class AESEncryption final : public IEncryption {
public:
    explicit AESEncryption(storagesphere::logging::Logger logger);

    [[nodiscard]] storagesphere::Result<std::vector<std::byte>>
    encrypt(std::span<const std::byte> plaintext) const override;

    [[nodiscard]] storagesphere::Result<std::vector<std::byte>>
    decrypt(std::span<const std::byte> ciphertext) const override;

    [[nodiscard]] std::string_view algorithm_name() const noexcept override;
    [[nodiscard]] std::size_t      key_size_bytes() const noexcept override;

private:
    storagesphere::logging::Logger logger_;
};

[[nodiscard]] EncryptionPtr make_aes_encryption(storagesphere::logging::Logger logger);

} // namespace storagesphere::security
