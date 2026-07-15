/**
 * @file main.cpp
 * @brief StorageSphere — Phase 4 entry point.
 *
 * Startup validation (Phase 4):
 *   - replication_factor must not exceed healthy_node_count.
 *   - Returns ClusterConfigurationInvalid (405) on failure.
 */

// ── Public interfaces ─────────────────────────────────────────────────────
#include "common/Constants.hpp"
#include "common/Result.hpp"
#include "storage/StorageEngine.hpp"

// ── Concrete implementations (composition root only) ──────────────────────
#include "logging/ConsoleLogger.hpp"
#include "utils/UUIDGenerator.hpp"
#include "utils/ChecksumService.hpp"
#include "security/AESEncryption.hpp"
#include "security/ZLibCompression.hpp"
#include "config/ConfigManager.hpp"
#include "metadata/FileMetadataImpl.hpp"
#include "metadata/BlockMetadataImpl.hpp"
#include "metadata/MetadataRepository.hpp"
#include "storage/ChunkManager.hpp"
#include "core/StorageNode.hpp"
#include "core/MasterNode.hpp"
#include "network/ClusterCoordinator.hpp"
#include "cli/CLIHandler.hpp"

#include <filesystem>
#include <iostream>
#include <string>
#include <system_error>

// ─────────────────────────────────────────────────────────────────────────────
// Banner
// ─────────────────────────────────────────────────────────────────────────────
static void print_banner() {
    std::cout << R"(
  ____  _                          ____        _
 / ___|| |_ ___  _ __ __ _  __ _ / ___| _ __ | |__   ___ _ __ ___
 \___ \| __/ _ \| '__/ _` |/ _` |\___ \| '_ \| '_ \ / _ \ '__/ _ \
  ___) | || (_) | | | (_| | (_| | ___) | |_) | | | |  __/ | |  __/
 |____/ \__\___/|_|  \__,_|\__, ||____/| .__/|_| |_|\___|_|  \___|
                            |___/       |_|
)" << '\n';
    std::cout << "  Enterprise Distributed File Storage System\n";
    std::cout << "  Version " << storagesphere::constants::PROJECT_VERSION
              << "  |  Phase 4 — Replication & Fault Tolerance\n\n";
}

// ─────────────────────────────────────────────────────────────────────────────
// Startup validation — fail fast with clear diagnostics
// ─────────────────────────────────────────────────────────────────────────────
static bool validate_config_basic(
        storagesphere::Size block_size_bytes,
        int num_nodes,
        const std::filesystem::path& storage_root,
        storagesphere::logging::ILogger& logger) {

    bool ok = true;

    if (block_size_bytes == 0) {
        logger.critical("CONFIG ERROR: block_size_bytes must be > 0. Check configs/storagesphere.conf.");
        ok = false;
    }
    if (num_nodes < 1) {
        logger.critical("CONFIG ERROR: num_nodes must be >= 1. Check configs/storagesphere.conf.");
        ok = false;
    }
    if (!ok) return false;

    // Ensure storage_root exists; create it if missing
    std::error_code ec;
    std::filesystem::create_directories(storage_root, ec);
    if (ec) {
        logger.critical("CONFIG ERROR: Cannot create storage_root '"
                        + storage_root.string()
                        + "': " + ec.message());
        return false;
    }
    logger.info("Validated storage_root: " + storage_root.string());
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// main
// ─────────────────────────────────────────────────────────────────────────────
int main(int argc, char* argv[]) {
    print_banner();

    // ── Layer 1: Logger ──────────────────────────────────────────────────
    auto logger = storagesphere::logging::make_console_logger(
        storagesphere::logging::LogLevel::Debug);

    logger->info("=== StorageSphere Startup ===");

    // ── Layer 2: Configuration ───────────────────────────────────────────
    storagesphere::config::ConfigManager config(
        std::filesystem::path(storagesphere::constants::DEFAULT_CONFIG_PATH),
        logger);

    if (const auto res = config.load(); !res) {
        logger->warning("Config file not found — using built-in defaults.");
    }

    const auto storage_root = std::filesystem::path(
        config.get_string_or("storage_root", "data/storage"));

    const auto block_size_bytes = static_cast<storagesphere::Size>(
        config.get_int_or("block_size_bytes",
            static_cast<std::int64_t>(storagesphere::constants::PHASE2_BLOCK_SIZE_BYTES)));

    const auto num_nodes = static_cast<int>(
        config.get_int_or("num_nodes", 3));

    const auto replication_factor = static_cast<storagesphere::ReplicationFactor>(
        config.get_int_or("replication_factor", 2));

    // ── Startup Validation (fail fast) ────────────────────────────────────
    if (!validate_config_basic(block_size_bytes, num_nodes, storage_root, *logger)) {
        return 1;
    }

    logger->info("Config  storage_root   : " + storage_root.string());
    logger->info("Config  block_size     : " + std::to_string(block_size_bytes) + " bytes");
    logger->info("Config  num_nodes      : " + std::to_string(num_nodes));
    logger->info("Config  repl_factor    : " + std::to_string(replication_factor));

    // ── Layer 3: Utilities ───────────────────────────────────────────────
    auto uuid_gen     = storagesphere::utils::make_id_generator();
    auto checksum_svc = storagesphere::utils::make_checksum_service(logger);

    logger->info("ID generator    : " + std::string(uuid_gen->scheme_name()));
    logger->info("Checksum service: " + std::string(checksum_svc->algorithm_name()));

    // ── Layer 4: Security ────────────────────────────────────────────────
    auto encryption  = storagesphere::security::make_aes_encryption(logger);
    auto compression = storagesphere::security::make_zlib_compression(logger);

    logger->info("Encryption      : " + std::string(encryption->algorithm_name()));
    logger->info("Compression     : " + std::string(compression->algorithm_name()));

    // ── Layer 5: Metadata ────────────────────────────────────────────────
    const std::filesystem::path metadata_dir = "metadata";
    auto file_meta  = storagesphere::metadata::make_file_metadata(uuid_gen, logger);
    auto block_meta = storagesphere::metadata::make_block_metadata(uuid_gen, logger);
    auto meta_repo  = storagesphere::metadata::make_metadata_repository(logger, metadata_dir);

    logger->info("Metadata subsystem: ready (in-memory + JSON persistence)");

    // ── Layer 6: ChunkManager ────────────────────────────────────────────
    const std::filesystem::path chunk_root = "data/chunks";
    auto chunk_manager = storagesphere::storage::make_chunk_manager(
        chunk_root, checksum_svc, logger);

    // ── Layer 7: Master Node ─────────────────────────────────────────────
    storagesphere::core::MasterNodePtr master_node =
        storagesphere::core::make_master_node(logger);

    if (const auto res = master_node->start(); !res) {
        logger->critical("MasterNode failed to start: " + storagesphere::to_string(res.error()));
        return 1;
    }

    // Recover MasterNode chunk tracking maps from meta_repo
    if (auto files_res = meta_repo->list_files(); files_res) {
        for (const auto& file : files_res.value()) {
            if (auto blocks_res = meta_repo->find_blocks_for_file(file.file_id); blocks_res) {
                for (const auto& block : blocks_res.value()) {
                    for (const auto& nid : block.replica_nodes) {
                        (void)master_node->report_chunk(nid, block.chunk_id);
                    }
                }
            }
        }
    }

    // ── Layer 8: Storage Nodes + NodeRegistry ────────────────────────────
    constexpr storagesphere::Port BASE_PORT = 9001;
    auto node_registry = storagesphere::core::make_node_registry(logger);

    for (int i = 0; i < num_nodes; ++i) {
        const auto node_id  = "node-" + std::to_string(i);
        const auto node_dir = storage_root / node_id;
        const auto port     = static_cast<storagesphere::Port>(BASE_PORT + i);

        auto node = storagesphere::core::make_storage_node(
            node_id, node_dir, port, logger);

        if (const auto res = node->start(); !res) {
            logger->warning("Node " + node_id + " failed to start — skipping. "
                            + storagesphere::to_string(res.error()));
            continue;
        }

        if (const auto reg = node_registry->register_node(node); !reg) {
            logger->warning("Failed to register node " + node_id + " in NodeRegistry: "
                            + storagesphere::to_string(reg.error()));
            continue;
        }

        if (const auto reg = master_node->register_node(std::move(node)); !reg) {
            logger->warning("Failed to register node " + node_id
                            + ": " + storagesphere::to_string(reg.error()));
        }
    }

    if (node_registry->empty()) {
        logger->critical("No storage nodes started successfully. Cannot proceed.");
        return 1;
    }

    // ── Phase 4 Startup Validation: replication_factor <= healthy_node_count ──
    const auto healthy_node_count = master_node->healthy_node_count();
    if (replication_factor > healthy_node_count) {
        logger->critical("Cluster configuration invalid: replication factor exceeds available storage nodes.");
        return static_cast<int>(storagesphere::StorageError::ClusterConfigurationInvalid);
    }

    logger->info("Cluster         : "
                 + std::to_string(healthy_node_count)
                 + " healthy node(s) | block_size="
                 + std::to_string(block_size_bytes) + "B");

    // ── Layer 9: Cluster Coordinator ─────────────────────────────────────
    auto coordinator = storagesphere::network::make_cluster_coordinator(logger);
    if (const auto res = coordinator->start(); res) {
        logger->info("Cluster coordinator: online");
    } else {
        logger->warning("ClusterCoordinator failed to start.");
    }

    // ── Layer 10: Storage Engine ──────────────────────────────────────────
    auto storage_engine = storagesphere::storage::make_storage_engine(
        chunk_manager, meta_repo,
        master_node,
        node_registry,
        file_meta, block_meta, checksum_svc,
        logger, block_size_bytes, replication_factor);

    logger->info("Storage engine  : ready");

    // ── Layer 11: CLI ─────────────────────────────────────────────────────
    auto cli = storagesphere::cli::make_cli_handler(
        storage_engine, master_node, logger);

    logger->info("=== All subsystems initialised ===\n");

    // ── Dispatch ─────────────────────────────────────────────────────────
    int exit_code = 0;
    if (argc < 2) {
        auto* concrete_cli = dynamic_cast<storagesphere::cli::CLIHandler*>(cli.get());
        if (concrete_cli) {
            exit_code = concrete_cli->run_repl();
        } else {
            exit_code = cli->run(argc, argv);
        }
    } else {
        exit_code = cli->run(argc, argv);
    }

    // ── Shutdown ─────────────────────────────────────────────────────────
    coordinator->stop();
    master_node->stop();
    logger->info("=== StorageSphere shutdown complete ===");
    return exit_code;
}
