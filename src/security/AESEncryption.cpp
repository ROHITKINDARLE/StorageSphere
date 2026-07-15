/**
 * @file AESEncryption.cpp
 * @brief Stub AES-256-GCM encryption implementation (Phase 1).
 *
 * Phase 3 integration: replace encrypt()/decrypt() bodies with:
 *   EVP_CIPHER_CTX_new() / EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), ...)
 */

#include "security/AESEncryption.hpp"

namespace storagesphere::security {

AESEncryption::AESEncryption(storagesphere::logging::Logger logger)
    : logger_(std::move(logger)) {}

storagesphere::Result<std::vector<std::byte>>
AESEncryption::encrypt(std::span<const std::byte> plaintext) const {
    logger_->warning("[AESEncryption] STUB: encryption not implemented — "
                     "returning plaintext unchanged.");
    return storagesphere::Result<std::vector<std::byte>>::Ok(
        std::vector<std::byte>(plaintext.begin(), plaintext.end()));
}

storagesphere::Result<std::vector<std::byte>>
AESEncryption::decrypt(std::span<const std::byte> ciphertext) const {
    logger_->warning("[AESEncryption] STUB: decryption not implemented — "
                     "returning ciphertext unchanged.");
    return storagesphere::Result<std::vector<std::byte>>::Ok(
        std::vector<std::byte>(ciphertext.begin(), ciphertext.end()));
}

std::string_view AESEncryption::algorithm_name() const noexcept {
    return "AES-256-GCM (stub)";
}

std::size_t AESEncryption::key_size_bytes() const noexcept {
    return 32; // 256 bits
}

EncryptionPtr make_aes_encryption(storagesphere::logging::Logger logger) {
    return std::make_shared<AESEncryption>(std::move(logger));
}

} // namespace storagesphere::security
