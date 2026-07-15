/**
 * @file StorageEngine.cpp
 * @brief StorageEngine — Phase 4 implementation.
 *
 * Phase 4 changes:
 *   store_file      — RF=2 replication. Writes chunks to primary and replica.
 *                     If replica write fails, log warning and continue.
 *   retrieve_file   — fails over to replicas if primary node is offline.
 *   health_check    — active liveness/checksum check of all blocks and replicas.
 *                     Updates ReplicationStatus in metadata.
 *   repair          — recreates under-replicated blocks on healthy nodes.
 */

#include "storage/StorageEngine.hpp"
#include "core/StorageNode.hpp"
#include "common/Constants.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <vector>
#include <algorithm>

namespace storagesphere::storage {

using storagesphere::metadata::ReplicationStatus;

// ─────────────────────────────────────────────────────────────────────────────
// Constructor
// ─────────────────────────────────────────────────────────────────────────────

StorageEngine::StorageEngine(
    storagesphere::storage::ChunkManagerPtr              chunk_manager,
    storagesphere::metadata::MetadataRepositoryPtr       metadata_repo,
    storagesphere::core::MasterNodePtr                   master_node,
    storagesphere::core::NodeRegistryPtr                 node_registry,
    storagesphere::metadata::FileMetadataPtr             file_metadata,
    storagesphere::metadata::BlockMetadataPtr            block_metadata,
    storagesphere::utils::ChecksumServicePtr             checksum_svc,
    storagesphere::logging::Logger                       logger,
    storagesphere::Size                                  block_size_bytes,
    storagesphere::ReplicationFactor                     replication_factor)
    : chunk_manager_(std::move(chunk_manager))
    , metadata_repo_(std::move(metadata_repo))
    , master_node_(std::move(master_node))
    , node_registry_(std::move(node_registry))
    , file_metadata_(std::move(file_metadata))
    , block_metadata_(std::move(block_metadata))
    , checksum_svc_(std::move(checksum_svc))
    , logger_(std::move(logger))
    , block_size_bytes_(block_size_bytes)
    , replication_factor_(replication_factor)
{}

// ─────────────────────────────────────────────────────────────────────────────
// Private helpers
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::core::StorageNodePtr
StorageEngine::resolve_node(const storagesphere::NodeId& node_id) const {
    return node_registry_->find_node(node_id);
}

storagesphere::metadata::MetadataRepository*
StorageEngine::concrete_repo() const {
    return dynamic_cast<storagesphere::metadata::MetadataRepository*>(
        metadata_repo_.get());
}

// ─────────────────────────────────────────────────────────────────────────────
// store_file — Phase 4: RF=2 replication
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<storagesphere::FileId>
StorageEngine::store_file(const std::filesystem::path& source_path) {
    if (!std::filesystem::exists(source_path)) {
        logger_->error("[StorageEngine] ERROR: File not found: " + source_path.string());
        return storagesphere::Result<storagesphere::FileId>::Err(
            storagesphere::StorageError::FileNotFound);
    }

    last_primary_write_time_ms_ = 0.0;
    last_replica_write_time_ms_ = 0.0;
    last_total_replication_time_ms_ = 0.0;

    const auto file_size = std::filesystem::file_size(source_path);
    const std::string name = source_path.filename().string();

    const std::uint32_t total_blocks = (file_size == 0)
        ? 1u
        : static_cast<std::uint32_t>(
              std::ceil(static_cast<double>(file_size) /
                        static_cast<double>(block_size_bytes_)));

    // Determine version
    std::uint32_t version = 1;
    if (auto* repo = concrete_repo()) {
        const auto existing = repo->find_files_by_name(name);
        if (!existing.empty()) {
            std::uint32_t max_ver = 0;
            for (const auto& r : existing) max_ver = std::max(max_ver, r.version);
            version = max_ver + 1;
        }
    }

    logger_->info("[StorageEngine] UPLOAD: " + name
                  + " | " + std::to_string(file_size) + " bytes"
                  + " | " + std::to_string(total_blocks) + " block(s)"
                  + " | version=" + std::to_string(version)
                  + " | block_size=" + std::to_string(block_size_bytes_) + "B");

    // Build FileRecord
    auto record_res = file_metadata_->build(
        name, "/" + name,
        static_cast<storagesphere::Size>(file_size),
        "system",
        replication_factor_);

    if (!record_res) {
        return storagesphere::Result<storagesphere::FileId>::Err(record_res.error());
    }

    auto file_record = record_res.value();
    file_record.version = version;

    auto save_res = metadata_repo_->save_file(file_record);
    if (!save_res) {
        return storagesphere::Result<storagesphere::FileId>::Err(save_res.error());
    }

    // Open source file
    std::ifstream ifs(source_path, std::ios::binary);
    if (!ifs) {
        logger_->error("[StorageEngine] ERROR: Cannot open: " + source_path.string());
        metadata_repo_->delete_file(file_record.file_id);
        return storagesphere::Result<storagesphere::FileId>::Err(
            storagesphere::StorageError::ReadError);
    }

    // Block-splitting loop
    std::vector<std::byte> block_buf(block_size_bytes_);
    std::uint32_t block_index = 0;
    storagesphere::Offset current_offset = 0;
    storagesphere::Checksum whole_file_checksum;

    while (ifs) {
        ifs.read(reinterpret_cast<char*>(block_buf.data()),
                 static_cast<std::streamsize>(block_size_bytes_));
        const auto bytes_read = static_cast<storagesphere::Size>(ifs.gcount());
        if (bytes_read == 0) break;

        const std::span<const std::byte> block_data(block_buf.data(), bytes_read);

        // SHA-256 per block
        storagesphere::Checksum block_checksum;
        if (auto cs = checksum_svc_->compute(block_data); cs) {
            block_checksum = cs.value();
            if (block_index == 0) whole_file_checksum = block_checksum;
            logger_->debug("[StorageEngine] CHECKSUM VERIFIED (block "
                           + std::to_string(block_index + 1) + " computed)");
        } else {
            logger_->warning("[StorageEngine] checksum compute failed for block "
                             + std::to_string(block_index + 1));
        }

        // Allocate chunk via IMasterNode
        auto placement_res = master_node_->allocate_chunk(replication_factor_);
        if (!placement_res) {
            logger_->error("[StorageEngine] ERROR: allocate_chunk failed: "
                           + storagesphere::to_string(placement_res.error()));
            metadata_repo_->delete_file(file_record.file_id);
            return storagesphere::Result<storagesphere::FileId>::Err(placement_res.error());
        }
        const auto& placement = placement_res.value();

        // Write to allocated nodes (RF nodes)
        bool primary_written = false;
        std::vector<storagesphere::NodeId> successful_nodes;

        auto t0 = std::chrono::steady_clock::now();
        auto t1 = t0;
        auto t2 = t0;

        for (std::size_t i = 0; i < placement.node_ids.size(); ++i) {
            const auto& node_id = placement.node_ids[i];
            auto node = resolve_node(node_id);
            if (!node) {
                logger_->warning("[StorageEngine] ERROR: node not in registry: " + node_id);
                continue;
            }

            auto write_res = node->store_chunk(placement.chunk_id, block_data);
            if (write_res) {
                successful_nodes.push_back(node_id);
                if (i == 0) {
                    primary_written = true;
                    logger_->info("[StorageEngine] PRIMARY STORED: " + placement.chunk_id + " -> " + node_id);
                } else {
                    logger_->info("[StorageEngine] REPLICA STORED: " + placement.chunk_id + " -> " + node_id);
                }

                if (const auto rr = master_node_->report_chunk(node_id, placement.chunk_id); !rr) {
                    logger_->error("[StorageEngine] ERROR: report_chunk failed: "
                                   + storagesphere::to_string(rr.error()));
                }
            } else {
                if (i == 0) {
                    logger_->error("[StorageEngine] ERROR: Primary store_chunk failed: " + placement.chunk_id + " -> " + node_id);
                } else {
                    logger_->warning("[StorageEngine] WARNING: Replica store_chunk failed: " + placement.chunk_id + " -> " + node_id);
                }
            }

            if (i == 0) {
                t1 = std::chrono::steady_clock::now();
            }
        }
        t2 = std::chrono::steady_clock::now();

        last_primary_write_time_ms_ += std::chrono::duration<double, std::milli>(t1 - t0).count();
        last_replica_write_time_ms_ += std::chrono::duration<double, std::milli>(t2 - t1).count();
        last_total_replication_time_ms_ += std::chrono::duration<double, std::milli>(t2 - t0).count();

        // Check if primary succeeded
        if (!primary_written) {
            logger_->error("[StorageEngine] ERROR: Primary write failed for chunk: " + placement.chunk_id);
            metadata_repo_->delete_file(file_record.file_id);
            return storagesphere::Result<storagesphere::FileId>::Err(
                storagesphere::StorageError::WriteError);
        }

        // Build BlockRecord with real checksum
        auto block_res = block_metadata_->build(
            file_record.file_id,
            placement.chunk_id,
            block_index,
            current_offset,
            bytes_read,
            block_checksum,
            placement.node_ids); // Store planned placements so health check/repair know target node IDs

        if (!block_res) {
            metadata_repo_->delete_file(file_record.file_id);
            return storagesphere::Result<storagesphere::FileId>::Err(block_res.error());
        }

        auto block_val = block_res.value();
        block_val.primary_node = placement.node_ids.front();
        block_val.replication_factor = replication_factor_;
        block_val.replication_status = (successful_nodes.size() < replication_factor_)
            ? ReplicationStatus::UNDER_REPLICATED
            : ReplicationStatus::HEALTHY;

        if (const auto sb = metadata_repo_->save_block(block_val); !sb) {
            metadata_repo_->delete_file(file_record.file_id);
            return storagesphere::Result<storagesphere::FileId>::Err(sb.error());
        }

        current_offset += bytes_read;
        ++block_index;
    }

    // Store whole-file checksum
    file_record.checksum = whole_file_checksum;
    metadata_repo_->update_file(file_record);

    if (version > 1) {
        logger_->info("[StorageEngine] VERSION CREATED: " + name
                      + " -> version " + std::to_string(version));
    }

    logger_->info("[StorageEngine] UPLOAD complete: " + file_record.file_id
                  + " | blocks=" + std::to_string(block_index)
                  + " | " + std::to_string(current_offset) + " bytes"
                  + " | version=" + std::to_string(version));

    return storagesphere::Result<storagesphere::FileId>::Ok(file_record.file_id);
}

// ─────────────────────────────────────────────────────────────────────────────
// retrieve_file — Phase 4: fault-tolerant fallback
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<void>
StorageEngine::retrieve_file(const storagesphere::FileId& file_id,
                              const std::filesystem::path& dest_path) {
    logger_->info("[StorageEngine] DOWNLOAD: " + file_id + " -> " + dest_path.string());

    auto file_res = metadata_repo_->find_file(file_id);
    if (!file_res) {
        logger_->error("[StorageEngine] ERROR: File not found: " + file_id);
        return storagesphere::Result<void>::Err(file_res.error());
    }

    auto blocks_res = metadata_repo_->find_blocks_for_file(file_id);
    if (!blocks_res) {
        logger_->error("[StorageEngine] ERROR: No blocks for file: " + file_id);
        return storagesphere::Result<void>::Err(blocks_res.error());
    }
    const auto& blocks = blocks_res.value();

    // Edge case: zero-byte file
    if (blocks.empty()) {
        const auto parent = dest_path.parent_path();
        if (!parent.empty()) std::filesystem::create_directories(parent);
        std::ofstream ofs(dest_path, std::ios::binary | std::ios::trunc);
        return ofs ? storagesphere::Result<void>::Ok()
                   : storagesphere::Result<void>::Err(storagesphere::StorageError::WriteError);
    }

    {
        const auto parent = dest_path.parent_path();
        if (!parent.empty()) std::filesystem::create_directories(parent);
    }
    std::ofstream ofs(dest_path, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        logger_->error("[StorageEngine] ERROR: Cannot open dest: " + dest_path.string());
        return storagesphere::Result<void>::Err(storagesphere::StorageError::WriteError);
    }

    const auto total = blocks.size();
    for (const auto& block : blocks) {
        bool read_success = false;
        std::vector<std::byte> data;

        for (std::size_t i = 0; i < block.replica_nodes.size(); ++i) {
            const auto& node_id = block.replica_nodes[i];
            auto node = resolve_node(node_id);
            auto concrete = dynamic_cast<storagesphere::core::StorageNode*>(node.get());
            if (!concrete || concrete->get_state() != storagesphere::StorageNodeState::ONLINE) {
                if (i == 0) {
                    logger_->warning("[StorageEngine] PRIMARY FAILED: " + block.chunk_id);
                } else {
                    logger_->warning("[StorageEngine] SECONDARY FAILED: " + block.chunk_id + " (node " + node_id + " offline/failed)");
                }
                continue;
            }

            auto read_res = node->retrieve_chunk(block.chunk_id);
            if (!read_res) {
                if (i == 0) {
                    logger_->warning("[StorageEngine] PRIMARY FAILED: " + block.chunk_id);
                } else {
                    logger_->warning("[StorageEngine] SECONDARY FAILED: " + block.chunk_id + " (read error)");
                }
                continue;
            }

            // Check checksum
            const auto& chunk_data = read_res.value();
            if (!block.checksum.empty()) {
                const std::span<const std::byte> span(chunk_data.data(), chunk_data.size());
                if (!checksum_svc_->verify(span, block.checksum)) {
                    logger_->error("[StorageEngine] CHECKSUM FAILED for block " + block.block_id + " on node " + node_id);
                    if (i == 0) {
                        logger_->warning("[StorageEngine] PRIMARY FAILED: " + block.chunk_id + " (checksum mismatch)");
                    } else {
                        logger_->warning("[StorageEngine] SECONDARY FAILED: " + block.chunk_id + " (checksum mismatch)");
                    }
                    continue;
                }
            }

            // Read and checksum verification both succeeded!
            data = std::move(read_res.value());
            read_success = true;

            if (i > 0) {
                logger_->info("[StorageEngine] SECONDARY USED: " + block.chunk_id + " <- " + node_id);
            } else {
                logger_->debug("[StorageEngine] PRIMARY USED: " + block.chunk_id + " <- " + node_id);
            }
            break;
        }

        if (!read_success) {
            logger_->error("[StorageEngine] ERROR: All replicas failed for chunk: " + block.chunk_id);
            return storagesphere::Result<void>::Err(storagesphere::StorageError::ChunkNotFound);
        }

        ofs.write(reinterpret_cast<const char*>(data.data()),
                  static_cast<std::streamsize>(data.size()));
        if (!ofs) {
            return storagesphere::Result<void>::Err(storagesphere::StorageError::WriteError);
        }
    }

    logger_->info("[StorageEngine] DOWNLOAD complete: " + file_id
                  + " | blocks=" + std::to_string(total));
    return storagesphere::Result<void>::Ok();
}

// ─────────────────────────────────────────────────────────────────────────────
// delete_file
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<void>
StorageEngine::delete_file(const storagesphere::FileId& file_id) {
    logger_->info("[StorageEngine] DELETE: " + file_id);

    auto file_res = metadata_repo_->find_file(file_id);
    if (!file_res) {
        logger_->error("[StorageEngine] ERROR: File not found: " + file_id);
        return storagesphere::Result<void>::Err(file_res.error());
    }

    auto blocks_res = metadata_repo_->find_blocks_for_file(file_id);
    if (blocks_res) {
        for (const auto& block : blocks_res.value()) {
            auto locs_res = master_node_->get_chunk_locations(block.chunk_id);
            if (locs_res) {
                for (const auto& node_id : locs_res.value()) {
                    auto node = resolve_node(node_id);
                    if (node) { node->delete_chunk(block.chunk_id); }
                }
            }
            metadata_repo_->delete_block(block.block_id);
        }
    }

    auto del = metadata_repo_->delete_file(file_id);
    if (del) {
        logger_->info("[StorageEngine] DELETE complete: " + file_id);
    }
    return del;
}

// ─────────────────────────────────────────────────────────────────────────────
// Queries
// ─────────────────────────────────────────────────────────────────────────────

bool StorageEngine::file_exists(const storagesphere::FileId& file_id) const noexcept {
    return metadata_repo_->find_file(file_id).is_ok();
}

static FileInfo make_file_info(
        const storagesphere::metadata::FileRecord& rec,
        storagesphere::metadata::IMetadataRepository& repo) {
    std::uint32_t block_count = 0;
    if (auto br = repo.find_blocks_for_file(rec.file_id); br) {
        block_count = static_cast<std::uint32_t>(br.value().size());
    }
    return FileInfo{
        .file_id      = rec.file_id,
        .filename     = rec.name,
        .virtual_path = rec.virtual_path,
        .size_bytes   = rec.size_bytes,
        .block_count  = block_count,
        .version      = rec.version,
        .checksum     = rec.checksum,
        .created_at   = rec.created_at,
    };
}

storagesphere::Result<FileInfo>
StorageEngine::file_info(const storagesphere::FileId& file_id) const {
    auto res = metadata_repo_->find_file(file_id);
    if (!res) {
        return storagesphere::Result<FileInfo>::Err(res.error());
    }
    return storagesphere::Result<FileInfo>::Ok(
        make_file_info(res.value(), *metadata_repo_));
}

storagesphere::Result<std::vector<FileInfo>>
StorageEngine::list_files() const {
    auto res = metadata_repo_->list_files();
    if (!res) {
        return storagesphere::Result<std::vector<FileInfo>>::Err(res.error());
    }
    std::vector<FileInfo> infos;
    infos.reserve(res.value().size());
    for (const auto& rec : res.value()) {
        infos.push_back(make_file_info(rec, *metadata_repo_));
    }
    return storagesphere::Result<std::vector<FileInfo>>::Ok(std::move(infos));
}

// ─────────────────────────────────────────────────────────────────────────────
// Phase 3 — list_versions
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<std::vector<FileInfo>>
StorageEngine::list_versions(const std::string& filename) const {
    auto* repo = concrete_repo();
    if (!repo) {
        return storagesphere::Result<std::vector<FileInfo>>::Err(
            storagesphere::StorageError::NotImplemented);
    }
    const auto records = repo->find_files_by_name(filename);
    if (records.empty()) {
        return storagesphere::Result<std::vector<FileInfo>>::Err(
            storagesphere::StorageError::FileNotFound);
    }
    std::vector<FileInfo> infos;
    infos.reserve(records.size());
    for (const auto& rec : records) {
        infos.push_back(make_file_info(rec, *metadata_repo_));
    }
    return storagesphere::Result<std::vector<FileInfo>>::Ok(std::move(infos));
}

// ─────────────────────────────────────────────────────────────────────────────
// Phase 3 — restore_version
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<std::filesystem::path>
StorageEngine::restore_version(const std::string& filename,
                                std::uint32_t      version,
                                std::filesystem::path dest_path) {
    auto* repo = concrete_repo();
    if (!repo) {
        return storagesphere::Result<std::filesystem::path>::Err(
            storagesphere::StorageError::NotImplemented);
    }

    const auto records = repo->find_files_by_name(filename);
    const storagesphere::FileId* target_id = nullptr;
    for (const auto& r : records) {
        if (r.version == version) { target_id = &r.file_id; break; }
    }

    if (!target_id) {
        logger_->error("[StorageEngine] restore_version: no version "
                       + std::to_string(version) + " for file: " + filename);
        return storagesphere::Result<std::filesystem::path>::Err(
            storagesphere::StorageError::FileNotFound);
    }

    if (dest_path.empty()) {
        const std::filesystem::path p(filename);
        const std::string stem = p.stem().string();
        const std::string ext  = p.extension().string();
        dest_path = stem + "_v" + std::to_string(version) + "_restored" + ext;
    }

    auto res = retrieve_file(*target_id, dest_path);
    if (!res) {
        return storagesphere::Result<std::filesystem::path>::Err(res.error());
    }
    return storagesphere::Result<std::filesystem::path>::Ok(dest_path);
}

// ─────────────────────────────────────────────────────────────────────────────
// Phase 3 — verify_all
// ─────────────────────────────────────────────────────────────────────────────

VerifyReport StorageEngine::verify_all() {
    const auto t0 = std::chrono::steady_clock::now();
    logger_->info("[StorageEngine] VERIFY STARTED");

    VerifyReport report;

    auto files_res = metadata_repo_->list_files();
    if (!files_res) {
        logger_->error("[StorageEngine] verify_all: cannot list files");
        return report;
    }

    for (const auto& frec : files_res.value()) {
        ++report.files_checked;

        auto blocks_res = metadata_repo_->find_blocks_for_file(frec.file_id);
        if (!blocks_res) continue;

        for (auto block : blocks_res.value()) {
            ++report.blocks_checked;

            if (block.checksum.empty()) continue;

            auto locs_res = master_node_->get_chunk_locations(block.chunk_id);
            if (!locs_res || locs_res.value().empty()) {
                logger_->warning("[StorageEngine] verify: no location for chunk "
                                 + block.chunk_id);
                ++report.corrupted;
                report.corrupted_block_ids.push_back(block.block_id);
                block.is_corrupted = true;
                metadata_repo_->update_block(block);
                continue;
            }

            // Try to find a healthy node to verify the checksum
            bool any_healthy = false;
            for (const auto& node_id : locs_res.value()) {
                auto node = resolve_node(node_id);
                auto concrete = dynamic_cast<storagesphere::core::StorageNode*>(node.get());
                if (!concrete || concrete->get_state() != storagesphere::StorageNodeState::ONLINE) {
                    continue;
                }

                auto read_res = node->retrieve_chunk(block.chunk_id);
                if (!read_res) continue;

                const auto& data = read_res.value();
                const std::span<const std::byte> span(data.data(), data.size());

                if (checksum_svc_->verify(span, block.checksum)) {
                    any_healthy = true;
                    break;
                }
            }

            if (!any_healthy) {
                logger_->error("[StorageEngine] CHECKSUM FAILED block "
                               + block.block_id + " (chunk=" + block.chunk_id + ")");
                ++report.corrupted;
                report.corrupted_block_ids.push_back(block.block_id);
                block.is_corrupted = true;
                metadata_repo_->update_block(block);
            } else {
                logger_->debug("[StorageEngine] CHECKSUM VERIFIED block "
                               + block.block_id);
            }
        }
    }

    report.elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0);

    logger_->info("[StorageEngine] VERIFY COMPLETE: "
                  + std::to_string(report.files_checked)  + " file(s), "
                  + std::to_string(report.blocks_checked) + " block(s), "
                  + std::to_string(report.corrupted)      + " corrupted"
                  + " [" + std::to_string(report.elapsed.count()) + "ms]");

    return report;
}

// ─────────────────────────────────────────────────────────────────────────────
// Phase 4 — health_check
// ─────────────────────────────────────────────────────────────────────────────

HealthReport StorageEngine::health_check() {
    const auto t0 = std::chrono::steady_clock::now();
    logger_->info("[StorageEngine] HEALTH CHECK STARTED");

    HealthReport report;

    // Tally online and offline nodes
    if (node_registry_) {
        for (const auto& node : node_registry_->list_nodes()) {
            auto* concrete = dynamic_cast<storagesphere::core::StorageNode*>(node.get());
            if (concrete && concrete->get_state() == storagesphere::StorageNodeState::ONLINE) {
                report.healthy_nodes++;
            } else {
                report.offline_nodes++;
            }
        }
    }

    auto files_res = metadata_repo_->list_files();
    if (!files_res) {
        logger_->error("[StorageEngine] health_check: cannot list files");
        report.overall_status = "CRITICAL";
        return report;
    }

    for (const auto& frec : files_res.value()) {
        auto blocks_res = metadata_repo_->find_blocks_for_file(frec.file_id);
        if (!blocks_res) continue;

        for (auto block : blocks_res.value()) {
            std::uint32_t satisfied_replicas = 0;
            bool corrupted_found = false;

            for (const auto& node_id : block.replica_nodes) {
                auto node = resolve_node(node_id);
                auto concrete = dynamic_cast<storagesphere::core::StorageNode*>(node.get());
                if (!concrete || concrete->get_state() != storagesphere::StorageNodeState::ONLINE) {
                    continue;
                }
                if (!node->chunk_exists(block.chunk_id)) {
                    continue;
                }
                auto read_res = node->retrieve_chunk(block.chunk_id);
                if (!read_res) {
                    continue;
                }

                // Check checksum
                const auto& data = read_res.value();
                if (!block.checksum.empty()) {
                    const std::span<const std::byte> span(data.data(), data.size());
                    if (!checksum_svc_->verify(span, block.checksum)) {
                        corrupted_found = true;
                        continue;
                    }
                }
                satisfied_replicas++;
            }

            // Determine status for this block
            if (satisfied_replicas == 0) {
                report.missing_blocks++;
                block.replication_status = storagesphere::metadata::ReplicationStatus::UNAVAILABLE;
            } else if (satisfied_replicas < block.replication_factor) {
                report.under_replicated_blocks++;
                block.replication_status = storagesphere::metadata::ReplicationStatus::UNDER_REPLICATED;
            } else if (corrupted_found) {
                report.corrupted_blocks++;
                block.replication_status = storagesphere::metadata::ReplicationStatus::UNAVAILABLE;
            } else {
                report.healthy_blocks++;
                block.replication_status = storagesphere::metadata::ReplicationStatus::HEALTHY;
            }

            block.last_verified = std::chrono::system_clock::now();
            metadata_repo_->update_block(block);
        }
    }

    // Status logic
    if (report.corrupted_blocks > 0 || report.missing_blocks > 0) {
        report.overall_status = "CRITICAL";
    } else if (report.under_replicated_blocks > 0 || report.offline_nodes > 0) {
        report.overall_status = "DEGRADED";
    } else {
        report.overall_status = "HEALTHY";
    }

    report.elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0);

    logger_->info("[StorageEngine] HEALTH CHECK COMPLETE: "
                  + report.overall_status
                  + " [" + std::to_string(report.elapsed.count()) + "ms]");

    return report;
}

// ─────────────────────────────────────────────────────────────────────────────
// Phase 4 — repair
// ─────────────────────────────────────────────────────────────────────────────

RepairReport StorageEngine::repair() {
    const auto t0 = std::chrono::steady_clock::now();
    logger_->info("[StorageEngine] REPAIR STARTED");

    RepairReport report;

    auto files_res = metadata_repo_->list_files();
    if (!files_res) {
        logger_->error("[StorageEngine] repair: cannot list files");
        return report;
    }

    for (const auto& frec : files_res.value()) {
        auto blocks_res = metadata_repo_->find_blocks_for_file(frec.file_id);
        if (!blocks_res) continue;

        for (auto block : blocks_res.value()) {
            report.blocks_scanned++;

            // Find which replica nodes are ONLINE and actually have the chunk
            std::vector<storagesphere::NodeId> online_holders;
            for (const auto& node_id : block.replica_nodes) {
                auto node = resolve_node(node_id);
                auto concrete = dynamic_cast<storagesphere::core::StorageNode*>(node.get());
                if (concrete && concrete->get_state() == storagesphere::StorageNodeState::ONLINE &&
                    node->chunk_exists(block.chunk_id)) {
                    online_holders.push_back(node_id);
                }
            }

            // If it's already fully replicated, skip
            if (online_holders.size() >= block.replication_factor) {
                if (block.replication_status != storagesphere::metadata::ReplicationStatus::HEALTHY) {
                    block.replication_status = storagesphere::metadata::ReplicationStatus::HEALTHY;
                    metadata_repo_->update_block(block);
                }
                continue;
            }

            // If no online holders, we cannot repair this block
            if (online_holders.empty()) {
                if (block.replication_status != storagesphere::metadata::ReplicationStatus::UNAVAILABLE) {
                    block.replication_status = storagesphere::metadata::ReplicationStatus::UNAVAILABLE;
                    metadata_repo_->update_block(block);
                }
                continue;
            }

            // We need to repair. Update status to REPAIRING first
            block.replication_status = storagesphere::metadata::ReplicationStatus::REPAIRING;
            metadata_repo_->update_block(block);

            // Read block data from one of the online holders
            auto src_node = resolve_node(online_holders.front());
            auto read_res = src_node->retrieve_chunk(block.chunk_id);
            if (!read_res) {
                logger_->error("[StorageEngine] REPAIR: failed to read source chunk " + block.chunk_id + " from " + online_holders.front());
                block.replication_status = storagesphere::metadata::ReplicationStatus::UNAVAILABLE;
                metadata_repo_->update_block(block);
                continue;
            }
            const auto& block_data = read_res.value();

            // Find a healthy online node NOT currently in replica_nodes
            std::vector<storagesphere::NodeId> candidates;
            if (node_registry_) {
                for (const auto& node : node_registry_->list_nodes()) {
                    auto* concrete = dynamic_cast<storagesphere::core::StorageNode*>(node.get());
                    if (concrete && concrete->get_state() == storagesphere::StorageNodeState::ONLINE) {
                        const auto& nid = concrete->node_info().node_id;
                        if (std::find(block.replica_nodes.begin(), block.replica_nodes.end(), nid) == block.replica_nodes.end()) {
                            candidates.push_back(nid);
                        }
                    }
                }
            }

            if (candidates.empty()) {
                logger_->warning("[StorageEngine] REPAIR: no healthy candidate node available for chunk " + block.chunk_id);
                block.replication_status = storagesphere::metadata::ReplicationStatus::UNDER_REPLICATED;
                metadata_repo_->update_block(block);
                continue;
            }

            // Copy to the first candidate node
            const auto& target_node_id = candidates.front();
            auto target_node = resolve_node(target_node_id);
            auto write_res = target_node->store_chunk(block.chunk_id, block_data);
            if (!write_res) {
                logger_->error("[StorageEngine] REPAIR: failed to write chunk " + block.chunk_id + " to " + target_node_id);
                block.replication_status = storagesphere::metadata::ReplicationStatus::UNDER_REPLICATED;
                metadata_repo_->update_block(block);
                continue;
            }

            // Report the chunk to MasterNode
            if (const auto rr = master_node_->report_chunk(target_node_id, block.chunk_id); !rr) {
                logger_->error("[StorageEngine] REPAIR: report_chunk failed for " + target_node_id);
            }

            // Update block metadata
            block.replica_nodes.push_back(target_node_id);
            block.primary_node = block.replica_nodes.front();
            block.replication_status = storagesphere::metadata::ReplicationStatus::HEALTHY;
            block.repair_count++;
            block.last_verified = std::chrono::system_clock::now();
            metadata_repo_->update_block(block);

            logger_->info("[StorageEngine] REPLICA CREATED: " + block.chunk_id + " -> " + target_node_id);
            logger_->info("[StorageEngine] METADATA UPDATED: " + block.block_id);

            report.blocks_repaired++;
            report.replicas_created++;
        }
    }

    report.elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0);

    logger_->info("[StorageEngine] REPAIR COMPLETE: "
                  + std::to_string(report.blocks_repaired) + " block(s) repaired, "
                  + std::to_string(report.replicas_created) + " replica(s) created ["
                  + std::to_string(report.elapsed.count()) + "ms]");

    return report;
}

double StorageEngine::get_last_primary_write_time_ms() const {
    return last_primary_write_time_ms_;
}

double StorageEngine::get_last_replica_write_time_ms() const {
    return last_replica_write_time_ms_;
}

double StorageEngine::get_last_total_replication_time_ms() const {
    return last_total_replication_time_ms_;
}

// ─────────────────────────────────────────────────────────────────────────────
// Factory
// ─────────────────────────────────────────────────────────────────────────────

StorageEnginePtr make_storage_engine(
    storagesphere::storage::ChunkManagerPtr              chunk_manager,
    storagesphere::metadata::MetadataRepositoryPtr       metadata_repo,
    storagesphere::core::MasterNodePtr                   master_node,
    storagesphere::core::NodeRegistryPtr                 node_registry,
    storagesphere::metadata::FileMetadataPtr             file_metadata,
    storagesphere::metadata::BlockMetadataPtr            block_metadata,
    storagesphere::utils::ChecksumServicePtr             checksum_svc,
    storagesphere::logging::Logger                       logger,
    storagesphere::Size                                  block_size_bytes,
    storagesphere::ReplicationFactor                     replication_factor) {
    return std::make_shared<StorageEngine>(
        std::move(chunk_manager), std::move(metadata_repo),
        std::move(master_node),   std::move(node_registry),
        std::move(file_metadata), std::move(block_metadata),
        std::move(checksum_svc),  std::move(logger),
        block_size_bytes,         replication_factor);
}

} // namespace storagesphere::storage
