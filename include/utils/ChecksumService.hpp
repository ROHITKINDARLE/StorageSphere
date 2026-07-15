/**
 * @file ChecksumService.hpp
 * @brief Compatibility shim — forwards to IChecksumService.hpp.
 *
 * This header is kept so that existing #include "utils/ChecksumService.hpp"
 * statements continue to compile without modification.
 * All new code should include "utils/IChecksumService.hpp" directly.
 *
 * All names (IChecksumService, ChecksumServicePtr, make_checksum_service)
 * are re-exported unchanged — no aliasing required.
 */

#pragma once

#include "utils/IChecksumService.hpp"
