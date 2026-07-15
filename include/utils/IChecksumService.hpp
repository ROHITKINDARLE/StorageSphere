/**
 * @file IChecksumService.hpp
 * @brief Interface for cryptographic checksum computation and verification.
 *
 * Renamed from ChecksumService.hpp → IChecksumService.hpp to align with
 * the project-wide interface naming convention: every abstract interface
 * file is named I<Name>.hpp (ILogger, IStorageEngine, ICompression, etc.).
 *
 * The concrete implementation (StubChecksumService) remains in
 * src/utils/ChecksumService.cpp and exposes a make_checksum_service()
 * factory. Phase 3+ replaces the stub with an OpenSSL SHA-256 backend.
 *
 * @namespace storagesphere::utils
 */

#pragma once

#include "common/Result.hpp"
#include "common/Types.hpp"
#include "logging/ILogger.hpp"

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace storagesphere::utils {

/**
 * @brief Abstract checksum service interface.
 *
 * Purpose:
 *   Provide a consistent mechanism for computing and verifying data
 *   integrity checksums across all storage operations.
 *
 * Responsibilities:
 *   - Compute a hex-encoded checksum for an arbitrary byte buffer.
 *   - Verify that a buffer matches an expected checksum.
 *   - Report the algorithm in use (for metadata storage).
 *
 * Public methods:
 *   - compute()        — compute checksum of a byte span; returns Checksum.
 *   - verify()         — compare buffer against an expected Checksum.
 *   - algorithm_name() — human-readable name of the hash algorithm.
 *
 * Relationships:
 *   - Injected into ChunkManager to verify chunk integrity on read.
 *   - Injected into StorageEngine to record per-file checksums in metadata.
 *   - Results stored in IBlockMetadata::checksum field.
 *
 * Future responsibilities:
 *   - Phase 3: Replace stub with OpenSSL EVP_DigestInit family (SHA-256).
 *   - Phase 4: Streaming / incremental hash for large files (> available RAM).
 */
class IChecksumService {
public:
    virtual ~IChecksumService() = default;

    IChecksumService(const IChecksumService&)            = delete;
    IChecksumService& operator=(const IChecksumService&) = delete;
    IChecksumService(IChecksumService&&)                 = default;
    IChecksumService& operator=(IChecksumService&&)      = default;

    /// Computes a checksum over @p data and returns the hex-encoded digest.
    [[nodiscard]] virtual storagesphere::Result<storagesphere::Checksum>
    compute(std::span<const std::byte> data) const = 0;

    /// Returns true if the checksum of @p data matches @p expected.
    [[nodiscard]] virtual bool
    verify(std::span<const std::byte> data,
           const storagesphere::Checksum& expected) const noexcept = 0;

    /// Returns the name of the underlying algorithm (e.g., "SHA-256").
    [[nodiscard]] virtual std::string_view algorithm_name() const noexcept = 0;

protected:
    IChecksumService() = default;
};

/// Shared-ownership pointer type for the checksum service.
using ChecksumServicePtr = std::shared_ptr<IChecksumService>;

/// Factory — creates a SHA-256 service. Call with logger for diagnostic output.
[[nodiscard]] ChecksumServicePtr make_checksum_service();

[[nodiscard]] ChecksumServicePtr make_checksum_service(
    storagesphere::logging::Logger logger);

} // namespace storagesphere::utils
