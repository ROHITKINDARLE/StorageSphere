/**
 * @file MetadataRepository.cpp
 * @brief Phase 3: JSON-persisted metadata repository implementation.
 *
 * Persistence layout:
 *   <metadata_dir>/files.json   — array of FileRecord objects
 *   <metadata_dir>/blocks.json  — array of BlockRecord objects
 *
 * Timestamps are stored as seconds-since-epoch (int64).
 * Every mutating method calls save() immediately after the in-memory update.
 *
 * Log messages per spec:
 *   METADATA LOADED  — after successful load() with timing
 *   METADATA SAVED   — after each successful save() with timing
 */

#include "metadata/MetadataRepository.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <ranges>

// nlohmann/json — single-header, lives in include/third_party/
#include "json.hpp"

using json = nlohmann::json;

namespace storagesphere::metadata {

// ─────────────────────────────────────────────────────────────────────────────
// Helpers: Timestamp ↔ int64 (seconds since epoch)
// ─────────────────────────────────────────────────────────────────────────────

namespace {

std::int64_t ts_to_int(const storagesphere::Timestamp& ts) {
    return std::chrono::duration_cast<std::chrono::seconds>(
               ts.time_since_epoch()).count();
}

storagesphere::Timestamp int_to_ts(std::int64_t sec) {
    return storagesphere::Timestamp{std::chrono::seconds{sec}};
}

// ── FileRecord ↔ JSON ───────────────────────────────────────────────────────

json file_record_to_json(const FileRecord& r) {
    return json{
        {"file_id",            r.file_id},
        {"name",               r.name},
        {"virtual_path",       r.virtual_path},
        {"size_bytes",         r.size_bytes},
        {"checksum",           r.checksum},
        {"version",            r.version},
        {"owner",              r.owner},
        {"mime_type",          r.mime_type},
        {"replication_factor", r.replication_factor},
        {"created_at",         ts_to_int(r.created_at)},
        {"modified_at",        ts_to_int(r.modified_at)},
        {"is_deleted",         r.is_deleted},
    };
}

FileRecord file_record_from_json(const json& j) {
    FileRecord r;
    r.file_id            = j.at("file_id").get<std::string>();
    r.name               = j.at("name").get<std::string>();
    r.virtual_path       = j.at("virtual_path").get<std::string>();
    r.size_bytes         = j.at("size_bytes").get<std::uint64_t>();
    r.checksum           = j.value("checksum", std::string{});
    r.version            = j.value("version",  std::uint32_t{1});
    r.owner              = j.value("owner",     std::string{});
    r.mime_type          = j.value("mime_type", std::string{});
    r.replication_factor = j.value("replication_factor",
                                   static_cast<storagesphere::ReplicationFactor>(1));
    r.created_at         = int_to_ts(j.value("created_at", std::int64_t{0}));
    r.modified_at        = int_to_ts(j.value("modified_at", std::int64_t{0}));
    r.is_deleted         = j.value("is_deleted", false);
    return r;
}

// ── BlockRecord ↔ JSON ──────────────────────────────────────────────────────

json block_record_to_json(const BlockRecord& b) {
    return json{
        {"block_id",            b.block_id},
        {"file_id",             b.file_id},
        {"chunk_id",            b.chunk_id},
        {"block_index",         b.block_index},
        {"offset",              b.offset},
        {"size_bytes",          b.size_bytes},
        {"checksum",            b.checksum},
        {"replica_nodes",       b.replica_nodes},
        {"is_corrupted",        b.is_corrupted},
        // Phase 4 fields
        {"primary_node",        b.primary_node},
        {"replication_factor",  static_cast<int>(b.replication_factor)},
        {"replication_status",  std::string(to_string(b.replication_status))},
        {"last_verified",       ts_to_int(b.last_verified)},
        {"repair_count",        b.repair_count},
    };
}

BlockRecord block_record_from_json(const json& j) {
    BlockRecord b;
    b.block_id    = j.at("block_id").get<std::string>();
    b.file_id     = j.at("file_id").get<std::string>();
    b.chunk_id    = j.at("chunk_id").get<std::string>();
    b.block_index = j.at("block_index").get<std::uint32_t>();
    b.offset      = j.at("offset").get<std::uint64_t>();
    b.size_bytes  = j.at("size_bytes").get<std::uint64_t>();
    b.checksum    = j.value("checksum",      std::string{});
    b.replica_nodes = j.value("replica_nodes",
                               std::vector<storagesphere::NodeId>{});
    b.is_corrupted  = j.value("is_corrupted", false);
    // Phase 4 fields — default-construct safely from Phase 3 JSON
    b.primary_node       = j.value("primary_node",       std::string{});
    b.replication_factor = static_cast<std::uint8_t>(
                               j.value("replication_factor", 1));
    b.replication_status = parse_replication_status(
                               j.value("replication_status", std::string{"HEALTHY"}));
    b.last_verified      = int_to_ts(j.value("last_verified", std::int64_t{0}));
    b.repair_count       = j.value("repair_count",       std::uint32_t{0});
    return b;
}

} // anonymous namespace

// ─────────────────────────────────────────────────────────────────────────────
// Constructor
// ─────────────────────────────────────────────────────────────────────────────

MetadataRepository::MetadataRepository(storagesphere::logging::Logger logger,
                                       std::filesystem::path           metadata_dir)
    : logger_(std::move(logger))
    , metadata_dir_(std::move(metadata_dir))
{
    std::error_code ec;
    std::filesystem::create_directories(metadata_dir_, ec);
    if (ec && logger_) {
        logger_->warning("[MetadataRepo] Cannot create metadata dir: " + ec.message());
    }
    load();
}

// ─────────────────────────────────────────────────────────────────────────────
// Persistence helpers
// ─────────────────────────────────────────────────────────────────────────────

void MetadataRepository::load() {
    const auto t0 = std::chrono::steady_clock::now();
    std::size_t files_loaded = 0, blocks_loaded = 0;

    // Load files.json
    const auto files_path = metadata_dir_ / "files.json";
    if (std::filesystem::exists(files_path)) {
        std::ifstream ifs(files_path);
        if (ifs) {
            try {
                json j = json::parse(ifs);
                for (const auto& item : j) {
                    auto rec = file_record_from_json(item);
                    file_store_.emplace(rec.file_id, rec);
                    ++files_loaded;
                }
            } catch (const std::exception& e) {
                if (logger_) logger_->error("[MetadataRepo] files.json parse error: "
                                           + std::string(e.what()));
            }
        }
    }

    // Load blocks.json
    const auto blocks_path = metadata_dir_ / "blocks.json";
    if (std::filesystem::exists(blocks_path)) {
        std::ifstream ifs(blocks_path);
        if (ifs) {
            try {
                json j = json::parse(ifs);
                for (const auto& item : j) {
                    auto rec = block_record_from_json(item);
                    block_store_.emplace(rec.block_id, rec);
                    ++blocks_loaded;
                }
            } catch (const std::exception& e) {
                if (logger_) logger_->error("[MetadataRepo] blocks.json parse error: "
                                           + std::string(e.what()));
            }
        }
    }

    const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0).count();

    if (logger_) {
        logger_->info("[MetadataRepo] METADATA LOADED: "
                      + std::to_string(files_loaded) + " file(s), "
                      + std::to_string(blocks_loaded) + " block(s) in "
                      + std::to_string(elapsed_ms) + "ms");
    }
}

void MetadataRepository::save() const {
    const auto t0 = std::chrono::steady_clock::now();

    // Serialise files
    json files_arr = json::array();
    for (const auto& [_, rec] : file_store_) {
        files_arr.push_back(file_record_to_json(rec));
    }
    {
        std::ofstream ofs(metadata_dir_ / "files.json");
        ofs << files_arr.dump(2) << '\n';
    }

    // Serialise blocks
    json blocks_arr = json::array();
    for (const auto& [_, rec] : block_store_) {
        blocks_arr.push_back(block_record_to_json(rec));
    }
    {
        std::ofstream ofs(metadata_dir_ / "blocks.json");
        ofs << blocks_arr.dump(2) << '\n';
    }

    const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0).count();

    if (logger_) {
        logger_->debug("[MetadataRepo] METADATA SAVED ("
                       + std::to_string(file_store_.size()) + " files, "
                       + std::to_string(block_store_.size()) + " blocks) in "
                       + std::to_string(elapsed_ms) + "ms");
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// FileRecord CRUD
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<void>
MetadataRepository::save_file(const FileRecord& record) {
    std::lock_guard lock(mutex_);
    if (file_store_.contains(record.file_id)) {
        return storagesphere::Result<void>::Err(
            storagesphere::StorageError::FileAlreadyExists);
    }
    file_store_.emplace(record.file_id, record);
    logger_->debug("[MetadataRepo] Saved file: " + record.file_id);
    save();
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<FileRecord>
MetadataRepository::find_file(const storagesphere::FileId& file_id) const {
    std::lock_guard lock(mutex_);
    auto it = file_store_.find(file_id);
    if (it == file_store_.end()) {
        return storagesphere::Result<FileRecord>::Err(
            storagesphere::StorageError::FileNotFound);
    }
    return storagesphere::Result<FileRecord>::Ok(it->second);
}

storagesphere::Result<FileRecord>
MetadataRepository::find_file_by_path(const std::string& path) const {
    std::lock_guard lock(mutex_);
    for (const auto& [_, rec] : file_store_) {
        if (rec.virtual_path == path && !rec.is_deleted) {
            return storagesphere::Result<FileRecord>::Ok(rec);
        }
    }
    return storagesphere::Result<FileRecord>::Err(
        storagesphere::StorageError::FileNotFound);
}

storagesphere::Result<void>
MetadataRepository::update_file(const FileRecord& record) {
    std::lock_guard lock(mutex_);
    if (!file_store_.contains(record.file_id)) {
        return storagesphere::Result<void>::Err(
            storagesphere::StorageError::FileNotFound);
    }
    file_store_[record.file_id] = record;
    save();
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void>
MetadataRepository::delete_file(const storagesphere::FileId& file_id) {
    std::lock_guard lock(mutex_);
    if (!file_store_.erase(file_id)) {
        return storagesphere::Result<void>::Err(
            storagesphere::StorageError::FileNotFound);
    }
    logger_->debug("[MetadataRepo] Deleted file: " + file_id);
    save();
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<std::vector<FileRecord>>
MetadataRepository::list_files() const {
    std::lock_guard lock(mutex_);
    std::vector<FileRecord> result;
    result.reserve(file_store_.size());
    for (const auto& [_, rec] : file_store_) {
        if (!rec.is_deleted) result.push_back(rec);
    }
    return storagesphere::Result<std::vector<FileRecord>>::Ok(std::move(result));
}

std::vector<FileRecord>
MetadataRepository::find_files_by_name(const std::string& name) const {
    std::lock_guard lock(mutex_);
    std::vector<FileRecord> result;
    for (const auto& [_, rec] : file_store_) {
        if (rec.name == name && !rec.is_deleted) result.push_back(rec);
    }
    std::ranges::sort(result, {}, &FileRecord::version);
    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
// BlockRecord CRUD
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<void>
MetadataRepository::save_block(const BlockRecord& record) {
    std::lock_guard lock(mutex_);
    if (block_store_.contains(record.block_id)) {
        return storagesphere::Result<void>::Err(
            storagesphere::StorageError::ChunkWriteFailed);
    }
    block_store_.emplace(record.block_id, record);
    save();
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<BlockRecord>
MetadataRepository::find_block(const storagesphere::BlockId& block_id) const {
    std::lock_guard lock(mutex_);
    auto it = block_store_.find(block_id);
    if (it == block_store_.end()) {
        return storagesphere::Result<BlockRecord>::Err(
            storagesphere::StorageError::ChunkNotFound);
    }
    return storagesphere::Result<BlockRecord>::Ok(it->second);
}

storagesphere::Result<std::vector<BlockRecord>>
MetadataRepository::find_blocks_for_file(const storagesphere::FileId& file_id) const {
    std::lock_guard lock(mutex_);
    std::vector<BlockRecord> result;
    for (const auto& [_, rec] : block_store_) {
        if (rec.file_id == file_id) result.push_back(rec);
    }
    std::ranges::sort(result, {}, &BlockRecord::block_index);
    return storagesphere::Result<std::vector<BlockRecord>>::Ok(std::move(result));
}

storagesphere::Result<void>
MetadataRepository::update_block(const BlockRecord& record) {
    std::lock_guard lock(mutex_);
    if (!block_store_.contains(record.block_id)) {
        return storagesphere::Result<void>::Err(
            storagesphere::StorageError::ChunkNotFound);
    }
    block_store_[record.block_id] = record;
    save();
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void>
MetadataRepository::delete_block(const storagesphere::BlockId& block_id) {
    std::lock_guard lock(mutex_);
    if (!block_store_.erase(block_id)) {
        return storagesphere::Result<void>::Err(
            storagesphere::StorageError::ChunkNotFound);
    }
    save();
    return storagesphere::Result<void>::Ok();
}

// ─────────────────────────────────────────────────────────────────────────────
// Phase 3 queries
// ─────────────────────────────────────────────────────────────────────────────

std::size_t MetadataRepository::total_block_count() const {
    std::lock_guard lock(mutex_);
    return block_store_.size();
}

std::uint64_t MetadataRepository::metadata_size_bytes() const {
    std::uint64_t total = 0;
    for (const auto& fname : {"files.json", "blocks.json"}) {
        std::error_code ec;
        auto sz = std::filesystem::file_size(metadata_dir_ / fname, ec);
        if (!ec) total += sz;
    }
    return total;
}

// ─────────────────────────────────────────────────────────────────────────────
// Factory
// ─────────────────────────────────────────────────────────────────────────────

MetadataRepositoryPtr make_metadata_repository(
        storagesphere::logging::Logger logger,
        std::filesystem::path          metadata_dir) {
    return std::make_shared<MetadataRepository>(
        std::move(logger), std::move(metadata_dir));
}

} // namespace storagesphere::metadata
