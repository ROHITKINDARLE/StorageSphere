/**
 * @file ConfigManager.cpp
 * @brief ConfigManager implementation.
 */

#include "config/ConfigManager.hpp"

#include <fstream>
#include <sstream>
#include <algorithm>

namespace storagesphere::config {

ConfigManager::ConfigManager(std::filesystem::path config_path,
                              storagesphere::logging::Logger logger)
    : config_path_(std::move(config_path))
    , logger_(std::move(logger))
{}

storagesphere::Result<void> ConfigManager::load() {
    if (!std::filesystem::exists(config_path_)) {
        logger_->error("[ConfigManager] File not found: " + config_path_.string());
        return storagesphere::Result<void>::Err(storagesphere::StorageError::ConfigNotFound);
    }

    std::ifstream ifs(config_path_);
    if (!ifs) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::ConfigNotFound);
    }

    std::string line;
    std::size_t line_num = 0;
    while (std::getline(ifs, line)) {
        ++line_num;
        // Strip comments
        if (const auto pos = line.find('#'); pos != std::string::npos)
            line = line.substr(0, pos);
        // Trim whitespace
        auto trim = [](std::string& s) {
            const auto start = s.find_first_not_of(" \t\r\n");
            const auto end   = s.find_last_not_of(" \t\r\n");
            s = (start == std::string::npos) ? "" : s.substr(start, end - start + 1);
        };
        trim(line);
        if (line.empty()) continue;

        const auto eq = line.find('=');
        if (eq == std::string::npos) {
            logger_->warning("[ConfigManager] Line " + std::to_string(line_num)
                             + ": malformed (no '='). Skipping.");
            continue;
        }

        std::string key   = line.substr(0, eq);
        std::string value = line.substr(eq + 1);
        trim(key);
        trim(value);

        if (key.empty()) {
            logger_->warning("[ConfigManager] Line " + std::to_string(line_num)
                             + ": empty key. Skipping.");
            continue;
        }
        entries_[key] = value;
    }

    loaded_ = true;
    logger_->info("[ConfigManager] Loaded " + std::to_string(entries_.size())
                  + " entries from " + config_path_.string());
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<std::string>
ConfigManager::get_string(const std::string& key) const {
    auto it = entries_.find(key);
    if (it == entries_.end()) {
        return storagesphere::Result<std::string>::Err(
            storagesphere::StorageError::ConfigKeyNotFound);
    }
    return storagesphere::Result<std::string>::Ok(it->second);
}

storagesphere::Result<std::int64_t>
ConfigManager::get_int(const std::string& key) const {
    auto str_res = get_string(key);
    if (!str_res) return storagesphere::Result<std::int64_t>::Err(str_res.error());
    try {
        return storagesphere::Result<std::int64_t>::Ok(std::stoll(str_res.value()));
    } catch (...) {
        return storagesphere::Result<std::int64_t>::Err(
            storagesphere::StorageError::ConfigParseError);
    }
}

std::string ConfigManager::get_string_or(const std::string& key,
                                          std::string default_val) const {
    auto res = get_string(key);
    return res.is_ok() ? res.value() : std::move(default_val);
}

std::int64_t ConfigManager::get_int_or(const std::string& key,
                                        std::int64_t default_val) const {
    auto res = get_int(key);
    return res.is_ok() ? res.value() : default_val;
}

bool ConfigManager::has_key(const std::string& key) const noexcept {
    return entries_.contains(key);
}

} // namespace storagesphere::config
