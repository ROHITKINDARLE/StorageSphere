/**
 * @file IEncryption.hpp
 * @brief Interface for symmetric encryption/decryption of chunk data.
 *
 * Phase 1: Interface only — no OpenSSL dependency yet.
 * Phase 3+: Concrete AES-256-GCM implementation via OpenSSL EVP API.
 *
 * All encryption operations are authenticated (AEAD) to detect
 * tampering as well as eavesdropping.
 *
 * @namespace storagesphere::security
 */

#pragma once

#include "common/Result.hpp"

#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace storagesphere::security {

/**
 * @brief Abstract symmetric encryption interface.
 *
 * Purpose:
 *   Provide at-rest encryption for chunk data before writing to disk.
 *
 * Responsibilities:
 *   - Encrypt a plaintext byte span into ciphertext.
 *   - Decrypt a ciphertext byte span back to plaintext.
 *   - Report the algorithm name for metadata recording.
 *
 * Public methods:
 *   - encrypt()        — encrypt plaintext with the loaded key.
 *   - decrypt()        — decrypt ciphertext with the loaded key.
 *   - algorithm_name() — returns "AES-256-GCM" (or equivalent).
 *   - key_size_bytes() — returns the required key length.
 *
 * Relationships:
 *   - Injected into ChunkManager for transparent chunk encryption.
 *   - Key material supplied by a future IKeyManager (Phase 4).
 *
 * Future responsibilities:
 *   - Phase 3: OpenSSL EVP_CIPHER_CTX implementation.
 *   - Phase 4: Key rotation support; per-file keys derived from master key.
 */
class IEncryption {
public:
    virtual ~IEncryption() = default;

    IEncryption(const IEncryption&)            = delete;
    IEncryption& operator=(const IEncryption&) = delete;
    IEncryption(IEncryption&&)                 = default;
    IEncryption& operator=(IEncryption&&)      = default;

    /// Encrypts @p plaintext using the service's key material.
    /// @returns Ciphertext bytes on success, or EncryptionFailed on error.
    [[nodiscard]] virtual storagesphere::Result<std::vector<std::byte>>
    encrypt(std::span<const std::byte> plaintext) const = 0;

    /// Decrypts @p ciphertext using the service's key material.
    /// @returns Plaintext bytes on success, or DecryptionFailed on error.
    [[nodiscard]] virtual storagesphere::Result<std::vector<std::byte>>
    decrypt(std::span<const std::byte> ciphertext) const = 0;

    /// Human-readable algorithm identifier (e.g., "AES-256-GCM").
    [[nodiscard]] virtual std::string_view algorithm_name() const noexcept = 0;

    /// Required key size in bytes (e.g., 32 for AES-256).
    [[nodiscard]] virtual std::size_t key_size_bytes() const noexcept = 0;

protected:
    IEncryption() = default;
};

using EncryptionPtr = std::shared_ptr<IEncryption>;

} // namespace storagesphere::security
