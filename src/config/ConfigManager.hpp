/**
 * @file ConfigManager.hpp
 * @brief Reads and provides key-value access to storagesphere.conf.
 */

#pragma once

#include "common/Result.hpp"
#include "common/Constants.hpp"
#include "logging/ILogger.hpp"

#include <filesystem>
#include <string>
#include <unordered_map>

namespace storagesphere::config {

/**
 * @brief Loads a simple key = value configuration file and exposes typed accessors.
 *
 * File format (# comments, blank lines ignored):
 *   master_port = 9000
 *   chunk_size  = 67108864
 *
 * Constructor injection:
 *   - config_path : path to the .conf file.
 *   - ILogger     : for parse warnings and errors.
 */
class ConfigManager {
public:
    ConfigManager(std::filesystem::path config_path,
                  storagesphere::logging::Logger logger);

    /// Loads and parses the config file. Must be called before any get_*().
    [[nodiscard]] storagesphere::Result<void> load();

    /// Returns the string value for @p key, or ConfigKeyNotFound.
    [[nodiscard]] storagesphere::Result<std::string>
    get_string(const std::string& key) const;

    /// Parses and returns an integer value for @p key.
    [[nodiscard]] storagesphere::Result<std::int64_t>
    get_int(const std::string& key) const;

    /// Returns a string value with a default fallback (never errors).
    [[nodiscard]] std::string
    get_string_or(const std::string& key, std::string default_val) const;

    /// Returns an integer value with a default fallback (never errors).
    [[nodiscard]] std::int64_t
    get_int_or(const std::string& key, std::int64_t default_val) const;

    /// True if @p key exists in the loaded configuration.
    [[nodiscard]] bool has_key(const std::string& key) const noexcept;

private:
    std::filesystem::path          config_path_;
    storagesphere::logging::Logger logger_;
    std::unordered_map<std::string, std::string> entries_;
    bool loaded_ = false;
};

} // namespace storagesphere::config
