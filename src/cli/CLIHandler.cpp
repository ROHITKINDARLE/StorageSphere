/**
 * @file CLIHandler.cpp
 * @brief CLIHandler — Phase 4 implementation.
 *
 * Phase 4 commands:
 *   health                       — displays node/block health summary
 *   repair                       — heals under-replicated chunks
 *   nodes                        — lists all cluster storage nodes
 *   replicas <filename>          — maps replicas for all versions of a file
 *   disable-node <node_id>       — simulates node failure (offline)
 *   enable-node <node_id>        — simulates node recovery (online)
 */

#include "cli/CLIHandler.hpp"
#include "core/MasterNode.hpp"
#include "utils/BenchmarkService.hpp"

#include <chrono>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <sstream>
#include <string>
#include <algorithm>

namespace storagesphere::cli {

// ─────────────────────────────────────────────────────────────────────────────
// Formatting helpers
// ─────────────────────────────────────────────────────────────────────────────

static std::string format_bytes(storagesphere::Size bytes) {
    constexpr double KiB = 1024.0;
    constexpr double MiB = KiB * 1024.0;
    constexpr double GiB = MiB * 1024.0;
    std::ostringstream ss;
    ss << std::fixed << std::setprecision(2);
    if (bytes >= static_cast<storagesphere::Size>(GiB))
        ss << bytes / GiB << " GiB";
    else if (bytes >= static_cast<storagesphere::Size>(MiB))
        ss << bytes / MiB << " MiB";
    else if (bytes >= static_cast<storagesphere::Size>(KiB))
        ss << bytes / KiB << " KiB";
    else
        ss << bytes << " B";
    return ss.str();
}

static std::string timestamp_str(const storagesphere::Timestamp& ts) {
    const auto t = std::chrono::system_clock::to_time_t(ts);
    std::ostringstream ss;
    const std::tm* tm_ptr = std::gmtime(&t);  // NOLINT(concurrency-mt-unsafe)
    if (tm_ptr) {
        ss << std::put_time(tm_ptr, "%Y-%m-%d %H:%M:%S");
    } else {
        ss << "unknown";
    }
    return ss.str();
}

// ─────────────────────────────────────────────────────────────────────────────
// Constructor / concrete helper
// ─────────────────────────────────────────────────────────────────────────────

CLIHandler::CLIHandler(storagesphere::storage::StorageEnginePtr  engine,
                        storagesphere::core::MasterNodePtr        master_node,
                        storagesphere::logging::Logger            logger)
    : engine_(std::move(engine))
    , master_node_(std::move(master_node))
    , logger_(std::move(logger))
{}

storagesphere::storage::StorageEngine* CLIHandler::concrete_engine() const {
    return dynamic_cast<storagesphere::storage::StorageEngine*>(engine_.get());
}

// ─────────────────────────────────────────────────────────────────────────────
// Entry point — single-shot command
// ─────────────────────────────────────────────────────────────────────────────

int CLIHandler::run(int argc, char** argv) {
    auto parse_res = parse(argc, argv);
    if (!parse_res) {
        logger_->error("[CLI] Parse error: " + storagesphere::to_string(parse_res.error()));
        print_help();
        return 1;
    }
    auto dispatch_res = dispatch(parse_res.value());
    if (!dispatch_res) {
        logger_->error("[CLI] Command failed: " + storagesphere::to_string(dispatch_res.error()));
        return 1;
    }
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// Interactive REPL
// ─────────────────────────────────────────────────────────────────────────────

int CLIHandler::run_repl() {
    print_help();
    (void)cmd_status();

    std::string line;
    while (true) {
        std::cout << "\nstoragesphere> " << std::flush;
        if (!std::getline(std::cin, line)) break;  // EOF (Ctrl-D / Ctrl-Z)

        std::istringstream iss(line);
        std::vector<std::string> tokens;
        std::string tok;
        while (iss >> tok) tokens.push_back(std::move(tok));
        if (tokens.empty()) continue;

        if (tokens[0] == "exit" || tokens[0] == "quit") {
            std::cout << "Goodbye.\n";
            break;
        }

        Command cmd;
        cmd.name = tokens[0];
        for (std::size_t i = 1; i < tokens.size(); ++i) {
            const auto& arg = tokens[i];
            if (arg.starts_with("--")) {
                const auto eq = arg.find('=');
                if (eq != std::string::npos)
                    cmd.flags.emplace_back(arg.substr(2, eq - 2), arg.substr(eq + 1));
                else
                    cmd.flags.emplace_back(arg.substr(2), "true");
            } else {
                cmd.args.push_back(arg);
            }
        }

        if (const auto res = dispatch(cmd); !res) {
            std::cerr << "[ERROR] " << storagesphere::to_string(res.error()) << '\n';
        }
    }
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// parse
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<Command>
CLIHandler::parse(int argc, char** argv) const {
    if (argc < 2) {
        return storagesphere::Result<Command>::Err(
            storagesphere::StorageError::InvalidArgument);
    }
    Command cmd;
    cmd.name = argv[1];
    for (int i = 2; i < argc; ++i) {
        const std::string arg(argv[i]);
        if (arg.starts_with("--")) {
            const auto eq = arg.find('=');
            if (eq != std::string::npos) {
                cmd.flags.emplace_back(arg.substr(2, eq - 2), arg.substr(eq + 1));
            } else {
                cmd.flags.emplace_back(arg.substr(2), "true");
            }
        } else {
            cmd.args.push_back(arg);
        }
    }
    return storagesphere::Result<Command>::Ok(std::move(cmd));
}

// ─────────────────────────────────────────────────────────────────────────────
// dispatch — Phase 4 command routing
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<void>
CLIHandler::dispatch(const Command& command) {
    if (command.name == "upload")        return cmd_upload(command);
    if (command.name == "download")      return cmd_download(command);
    if (command.name == "delete")        return cmd_delete(command);
    if (command.name == "list")          return cmd_list();
    if (command.name == "status")        return cmd_status();
    if (command.name == "versions")      return cmd_versions(command);
    if (command.name == "restore")       return cmd_restore(command);
    if (command.name == "verify")        return cmd_verify();
    if (command.name == "health")        return cmd_health(command);
    if (command.name == "repair")        return cmd_repair();
    if (command.name == "nodes")         return cmd_nodes();
    if (command.name == "replicas")      return cmd_replicas(command);
    if (command.name == "disable-node")  return cmd_disable_node(command);
    if (command.name == "enable-node")   return cmd_enable_node(command);
    if (command.name == "benchmark")     return cmd_benchmark(command);
    if (command.name == "exit" || command.name == "quit")
        return storagesphere::Result<void>::Ok();
    if (command.name == "help") {
        print_help();
        return storagesphere::Result<void>::Ok();
    }

    logger_->error("[CLI] Unknown command: " + command.name);
    print_help();
    return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
}

// ─────────────────────────────────────────────────────────────────────────────
// Command Implementations
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<void> CLIHandler::cmd_upload(const Command& c) {
    if (c.args.empty()) {
        std::cerr << "Usage: upload <local_path>\n";
        return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
    }
    const std::filesystem::path src(c.args[0]);
    if (!std::filesystem::exists(src)) {
        std::cerr << "Error: file not found: " << src << '\n';
        return storagesphere::Result<void>::Err(storagesphere::StorageError::FileNotFound);
    }

    logger_->info("[CLI] UPLOAD started: " + src.string());
    auto res = engine_->store_file(src);
    if (!res) {
        std::cerr << "Upload failed: " << storagesphere::to_string(res.error()) << '\n';
        logger_->error("[CLI] UPLOAD failed: " + storagesphere::to_string(res.error()));
        return storagesphere::Result<void>::Err(res.error());
    }

    logger_->info("[CLI] UPLOAD completed: " + res.value());
    std::cout << "\u2713 Uploaded successfully.\n"
              << "  File ID : " << res.value() << '\n'
              << "  Source  : " << src.string() << '\n'
              << "  Size    : " << format_bytes(std::filesystem::file_size(src)) << '\n';
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void> CLIHandler::cmd_download(const Command& c) {
    if (c.args.size() < 2) {
        std::cerr << "Usage: download <file_id> <dest_path>\n";
        return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
    }
    logger_->info("[CLI] DOWNLOAD started: " + c.args[0] + " -> " + c.args[1]);
    auto res = engine_->retrieve_file(c.args[0], std::filesystem::path(c.args[1]));
    if (!res) {
        std::cerr << "Download failed: " << storagesphere::to_string(res.error()) << '\n';
        logger_->error("[CLI] DOWNLOAD failed: " + storagesphere::to_string(res.error()));
        return storagesphere::Result<void>::Err(res.error());
    }
    logger_->info("[CLI] DOWNLOAD completed: " + c.args[0]);
    std::cout << "\u2713 Downloaded.\n"
              << "  File ID : " << c.args[0] << '\n'
              << "  Dest    : " << c.args[1] << '\n';
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void> CLIHandler::cmd_delete(const Command& c) {
    if (c.args.empty()) {
        std::cerr << "Usage: delete <file_id>\n";
        return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
    }
    logger_->info("[CLI] DELETE started: " + c.args[0]);
    auto res = engine_->delete_file(c.args[0]);
    if (!res) {
        std::cerr << "Delete failed: " << storagesphere::to_string(res.error()) << '\n';
        logger_->error("[CLI] DELETE failed: " + storagesphere::to_string(res.error()));
        return storagesphere::Result<void>::Err(res.error());
    }
    logger_->info("[CLI] DELETE completed: " + c.args[0]);
    std::cout << "\u2713 Deleted: " << c.args[0] << '\n';
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void> CLIHandler::cmd_list() {
    auto res = engine_->list_files();
    if (!res) {
        std::cerr << "List failed: " << storagesphere::to_string(res.error()) << '\n';
        return storagesphere::Result<void>::Err(res.error());
    }
    const auto& files = res.value();
    if (files.empty()) {
        std::cout << "(no files stored)\n";
        return storagesphere::Result<void>::Ok();
    }

    std::cout << std::left
              << std::setw(38) << "FILE ID"
              << std::setw(28) << "FILENAME"
              << std::setw(8)  << "VER"
              << std::setw(10) << "BLOCKS"
              << std::setw(12) << "SIZE"
              << "UPLOADED AT\n"
              << std::string(104, '-') << '\n';

    for (const auto& f : files) {
        std::cout << std::left
                  << std::setw(38) << f.file_id
                  << std::setw(28) << f.filename
                  << std::setw(8)  << ("v" + std::to_string(f.version))
                  << std::setw(10) << f.block_count
                  << std::setw(12) << format_bytes(f.size_bytes)
                  << timestamp_str(f.created_at) << '\n';
    }
    std::cout << '\n' << files.size() << " file(s) stored.\n";
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void> CLIHandler::cmd_status() {
    const auto nodes   = master_node_->list_nodes();
    const auto healthy = master_node_->healthy_node_count();

    std::uint32_t total_files    = 0;
    std::uint32_t total_versions = 0;
    std::uint64_t storage_bytes  = 0;

    if (auto fr = engine_->list_files(); fr) {
        const auto& files = fr.value();
        total_files = static_cast<std::uint32_t>(files.size());
        for (const auto& f : files) {
            total_versions += f.version;
            storage_bytes  += f.size_bytes;
        }
    }

    std::cout << "\nCluster Status\n"
              << std::string(78, '=') << '\n'
              << "Healthy nodes  : " << healthy << " / " << nodes.size() << '\n'
              << "Files stored   : " << total_files << '\n'
              << "Storage used   : " << format_bytes(storage_bytes) << '\n';

    // metadata dir size
    {
        std::error_code ec;
        std::uint64_t msize = 0;
        for (const char* fn : {"metadata/files.json", "metadata/blocks.json"}) {
            auto sz = std::filesystem::file_size(fn, ec);
            if (!ec) msize += sz;
        }
        if (msize > 0)
            std::cout << "Metadata size  : " << format_bytes(msize) << '\n';
    }

    std::cout << '\n'
              << std::left
              << std::setw(14) << "NODE ID"
              << std::setw(18) << "ADDRESS:PORT"
              << std::setw(14) << "STATUS"
              << std::setw(10) << "CHUNKS"
              << std::setw(14) << "AVAILABLE"
              << "USED\n"
              << std::string(78, '-') << '\n';

    for (const auto& n : nodes) {
        const std::string addr_port = n.address + ":" + std::to_string(n.port);
        std::cout << std::left
                  << std::setw(14) << n.node_id
                  << std::setw(18) << addr_port
                  << std::setw(14) << storagesphere::core::to_string(n.status)
                  << std::setw(10) << n.chunk_count
                  << std::setw(14) << format_bytes(n.available_bytes)
                  << format_bytes(n.used_bytes) << '\n';
    }
    std::cout << '\n';
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void> CLIHandler::cmd_versions(const Command& c) {
    if (c.args.empty()) {
        std::cerr << "Usage: versions <filename>\n";
        return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
    }
    auto* eng = concrete_engine();
    if (!eng) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::NotImplemented);
    }

    const std::string& filename = c.args[0];
    auto res = eng->list_versions(filename);
    if (!res) {
        std::cerr << "No versions found for: " << filename << '\n';
        return storagesphere::Result<void>::Err(res.error());
    }
    const auto& versions = res.value();

    std::cout << "\nVersions of '" << filename << "':\n"
              << std::string(60, '-') << '\n'
              << std::left
              << std::setw(8)  << "VERSION"
              << std::setw(12) << "SIZE"
              << std::setw(10) << "BLOCKS"
              << "UPLOADED AT\n"
              << std::string(60, '-') << '\n';

    for (const auto& f : versions) {
        std::cout << std::left
                  << std::setw(8)  << ("v" + std::to_string(f.version))
                  << std::setw(12) << format_bytes(f.size_bytes)
                  << std::setw(10) << f.block_count
                  << timestamp_str(f.created_at) << '\n';
    }
    std::cout << '\n' << versions.size() << " version(s).\n";
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void> CLIHandler::cmd_restore(const Command& c) {
    if (c.args.size() < 2) {
        std::cerr << "Usage: restore <filename> <version> [destination]\n";
        return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
    }
    auto* eng = concrete_engine();
    if (!eng) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::NotImplemented);
    }

    const std::string& filename = c.args[0];
    std::uint32_t ver = 0;
    try {
        ver = static_cast<std::uint32_t>(std::stoul(c.args[1]));
    } catch (...) {
        std::cerr << "Invalid version number: " << c.args[1] << '\n';
        return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
    }

    std::filesystem::path dest;
    if (c.args.size() >= 3) {
        dest = c.args[2];
    }

    logger_->info("[CLI] RESTORE started: " + filename + " v" + std::to_string(ver));
    auto res = eng->restore_version(filename, ver, dest);
    if (!res) {
        std::cerr << "Restore failed: " << storagesphere::to_string(res.error()) << '\n';
        logger_->error("[CLI] RESTORE failed: " + storagesphere::to_string(res.error()));
        return storagesphere::Result<void>::Err(res.error());
    }

    const auto& actual_dest = res.value();
    logger_->info("[CLI] RESTORE completed -> " + actual_dest.string());
    std::cout << "\u2713 Restored version " << ver << " of '" << filename << "'.\n"
              << "  Destination: " << actual_dest.string() << '\n';
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void> CLIHandler::cmd_verify() {
    auto* eng = concrete_engine();
    if (!eng) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::NotImplemented);
    }

    std::cout << "\nRunning integrity verification...\n";
    const auto report = eng->verify_all();

    std::cout << "\nVerification Report\n"
              << std::string(40, '=') << '\n'
              << "Files Verified : " << report.files_checked  << '\n'
              << "Blocks Checked : " << report.blocks_checked << '\n'
              << "Corrupted      : " << report.corrupted      << '\n'
              << "Elapsed        : " << report.elapsed.count() << "ms\n";

    if (report.corrupted > 0) {
        std::cout << "\nCorrupted block IDs:\n";
        for (const auto& bid : report.corrupted_block_ids) {
            std::cout << "  [CORRUPTED] " << bid << '\n';
        }
    } else {
        std::cout << "\n\u2713 All blocks verified successfully.\n";
    }
    return storagesphere::Result<void>::Ok();
}

// ─────────────────────────────────────────────────────────────────────────────
// Phase 4 command implementations
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<void> CLIHandler::cmd_health(const Command& c) {
    auto* eng = concrete_engine();
    if (!eng) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::NotImplemented);
    }

    bool live_scan = false;
    for (const auto& [flag, val] : c.flags) {
        if (flag == "scan" || flag == "check" || flag == "recalculate") {
            live_scan = true;
        }
    }

    storagesphere::storage::HealthReport report;
    if (live_scan) {
        std::cout << "\nRunning live health scan...\n";
        report = eng->health_check();
    } else {
        auto* repo = eng->concrete_repo();
        if (!repo) {
            return storagesphere::Result<void>::Err(storagesphere::StorageError::NotImplemented);
        }

        const auto files_res = repo->list_files();
        if (files_res) {
            for (const auto& f : files_res.value()) {
                const auto blocks_res = repo->find_blocks_for_file(f.file_id);
                if (blocks_res) {
                    for (const auto& block : blocks_res.value()) {
                        switch (block.replication_status) {
                            case storagesphere::metadata::ReplicationStatus::HEALTHY:
                                report.healthy_blocks++; break;
                            case storagesphere::metadata::ReplicationStatus::UNDER_REPLICATED:
                                report.under_replicated_blocks++; break;
                            case storagesphere::metadata::ReplicationStatus::UNAVAILABLE:
                                report.missing_blocks++; break;
                            case storagesphere::metadata::ReplicationStatus::REPAIRING:
                                report.under_replicated_blocks++; break;
                        }
                    }
                }
            }
        }

        const auto nodes = master_node_->list_nodes();
        for (const auto& n : nodes) {
            if (n.status == storagesphere::core::NodeStatus::Online) {
                report.healthy_nodes++;
            } else {
                report.offline_nodes++;
            }
        }

        if (report.missing_blocks > 0) {
            report.overall_status = "CRITICAL";
        } else if (report.under_replicated_blocks > 0 || report.offline_nodes > 0) {
            report.overall_status = "DEGRADED";
        } else {
            report.overall_status = "HEALTHY";
        }
    }

    std::cout << "\nHealth Report" << (live_scan ? " [LIVE]" : " [METADATA]") << '\n'
              << std::string(42, '=') << '\n'
              << std::left
              << std::setw(25) << "Healthy Blocks"      << ": " << report.healthy_blocks << '\n'
              << std::setw(25) << "Missing/Unavailable" << ": " << report.missing_blocks << '\n'
              << std::setw(25) << "Corrupted Blocks"    << ": " << report.corrupted_blocks << '\n'
              << std::setw(25) << "Under-replicated"    << ": " << report.under_replicated_blocks << '\n'
              << std::setw(25) << "Healthy Nodes"       << ": " << report.healthy_nodes << '\n'
              << std::setw(25) << "Offline Nodes"       << ": " << report.offline_nodes << '\n'
              << std::string(42, '-') << '\n'
              << std::setw(25) << "Overall Status"      << ": " << report.overall_status << '\n';
    if (report.elapsed.count() > 0) {
        std::cout << std::setw(25) << "Elapsed Time" << ": " << report.elapsed.count() << "ms\n";
    }
    std::cout << '\n';

    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void> CLIHandler::cmd_repair() {
    auto* eng = concrete_engine();
    if (!eng) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::NotImplemented);
    }

    std::cout << "\nRunning self-healing repair...\n";
    const auto report = eng->repair();

    std::cout << "\nRepair Report\n"
              << std::string(42, '=') << '\n'
              << std::left
              << std::setw(25) << "Blocks Scanned"   << ": " << report.blocks_scanned << '\n'
              << std::setw(25) << "Blocks Repaired"  << ": " << report.blocks_repaired << '\n'
              << std::setw(25) << "Replicas Created" << ": " << report.replicas_created << '\n'
              << std::string(42, '-') << '\n'
              << std::setw(25) << "Elapsed Time"     << ": " << report.elapsed.count() << "ms\n\n";

    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void> CLIHandler::cmd_nodes() {
    const auto nodes = master_node_->list_nodes();
    std::cout << "\nNode Status Table\n"
              << std::string(78, '=') << '\n'
              << std::left
              << std::setw(14) << "NODE ID"
              << std::setw(18) << "ADDRESS:PORT"
              << std::setw(14) << "STATUS"
              << std::setw(10) << "CHUNKS"
              << std::setw(14) << "AVAILABLE"
              << "USED\n"
              << std::string(78, '-') << '\n';

    for (const auto& n : nodes) {
        const std::string addr_port = n.address + ":" + std::to_string(n.port);
        std::cout << std::left
                  << std::setw(14) << n.node_id
                  << std::setw(18) << addr_port
                  << std::setw(14) << storagesphere::core::to_string(n.status)
                  << std::setw(10) << n.chunk_count
                  << std::setw(14) << format_bytes(n.available_bytes)
                  << format_bytes(n.used_bytes) << '\n';
    }
    std::cout << '\n';
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void> CLIHandler::cmd_replicas(const Command& c) {
    if (c.args.empty()) {
        std::cerr << "Usage: replicas <filename>\n";
        return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
    }
    auto* eng = concrete_engine();
    if (!eng) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::NotImplemented);
    }
    auto* repo = eng->concrete_repo();
    if (!repo) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::NotImplemented);
    }

    const std::string& filename = c.args[0];
    const auto records = repo->find_files_by_name(filename);
    if (records.empty()) {
        std::cerr << "File not found: " << filename << '\n';
        return storagesphere::Result<void>::Err(storagesphere::StorageError::FileNotFound);
    }

    std::cout << "\nReplicas Map for File: " << filename << '\n';
    for (const auto& r : records) {
        std::cout << "\nVersion " << r.version << " (File ID: " << r.file_id << "):\n"
                  << std::string(80, '-') << '\n'
                  << std::left
                  << std::setw(14) << "BLOCK ID"
                  << std::setw(14) << "CHUNK ID"
                  << std::setw(20) << "STATUS"
                  << "REPLICA LOCATIONS\n"
                  << std::string(80, '-') << '\n';

        const auto blocks_res = repo->find_blocks_for_file(r.file_id);
        if (blocks_res) {
            for (const auto& block : blocks_res.value()) {
                std::string locs;
                for (const auto& nid : block.replica_nodes) {
                    if (!locs.empty()) locs += ", ";
                    locs += nid;
                }
                std::cout << std::left
                          << std::setw(14) << block.block_id
                          << std::setw(14) << block.chunk_id
                          << std::setw(20) << std::string(to_string(block.replication_status))
                          << locs << '\n';
            }
        }
    }
    std::cout << '\n';
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void> CLIHandler::cmd_disable_node(const Command& c) {
    if (c.args.empty()) {
        std::cerr << "Usage: disable-node <node_id>\n";
        return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
    }
    const auto& node_id = c.args[0];
    auto* concrete_mn = dynamic_cast<storagesphere::core::MasterNode*>(master_node_.get());
    if (!concrete_mn) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::NotImplemented);
    }

    auto res = concrete_mn->set_node_state(node_id, storagesphere::StorageNodeState::OFFLINE);
    if (!res) {
        std::cerr << "Failed to disable node: " << storagesphere::to_string(res.error()) << '\n';
        return storagesphere::Result<void>::Err(res.error());
    }

    std::cout << "\u2713 Disabled node: " << node_id << '\n';
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void> CLIHandler::cmd_enable_node(const Command& c) {
    if (c.args.empty()) {
        std::cerr << "Usage: enable-node <node_id>\n";
        return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
    }
    const auto& node_id = c.args[0];
    auto* concrete_mn = dynamic_cast<storagesphere::core::MasterNode*>(master_node_.get());
    if (!concrete_mn) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::NotImplemented);
    }

    auto res = concrete_mn->set_node_state(node_id, storagesphere::StorageNodeState::ONLINE);
    if (!res) {
        std::cerr << "Failed to enable node: " << storagesphere::to_string(res.error()) << '\n';
        return storagesphere::Result<void>::Err(res.error());
    }

    std::cout << "\u2713 Enabled node: " << node_id << '\n';
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void> CLIHandler::cmd_benchmark(const Command& c) {
    double size_mb = 5.0;
    if (!c.args.empty()) {
        try {
            size_mb = std::stod(c.args[0]);
            if (size_mb <= 0.0) {
                std::cerr << "Error: Dataset size must be greater than 0 MB.\n";
                return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
            }
        } catch (const std::exception&) {
            std::cerr << "Usage: benchmark [size_mb]\n";
            return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
        }
    }

    storagesphere::benchmark::BenchmarkService benchmark_svc(
        engine_, master_node_, logger_);

    auto result = benchmark_svc.run_benchmark(size_mb);
    if (!result) {
        std::cerr << "Benchmark run failed: " << storagesphere::to_string(result.error()) << '\n';
        return storagesphere::Result<void>::Err(result.error());
    }

    const auto& report = result.value();
    std::cout << benchmark_svc.to_cli_string(report);
    std::cout << "\nCSV Representation:\n";
    std::cout << benchmark_svc.to_csv_string(report);

    return storagesphere::Result<void>::Ok();
}

// ─────────────────────────────────────────────────────────────────────────────
// Help
// ─────────────────────────────────────────────────────────────────────────────

void CLIHandler::print_help() const {
    std::cout <<
        "\nStorageSphere CLI — Phase 4\n"
        "===========================\n"
        "Usage: StorageSphere <command> [args]\n\n"
        "Commands:\n"
        "  upload   <local_path>                    Upload a file with multi-node replication (RF=2)\n"
        "  download <file_id> <dest_path>           Download a file by ID (fault-tolerant failover)\n"
        "  delete   <file_id>                       Delete a file and all its replicas\n"
        "  list                                     List all stored files\n"
        "  versions <filename>                      List all versions of a file\n"
        "  restore  <filename> <version> [dest]     Restore a specific version\n"
        "  verify                                   Verify SHA-256 integrity of all blocks\n"
        "  health   [--scan]                        Show block replication health report (cached or scan)\n"
        "  repair                                   Self-heal under-replicated chunks\n"
        "  nodes                                    List all cluster nodes with live online/offline status\n"
        "  replicas <filename>                      Show replica placements and status for a file\n"
        "  disable-node <node_id>                   Simulate node failure (offline)\n"
        "  enable-node  <node_id>                   Simulate node recovery (online)\n"
        "  benchmark    [size_mb]                   Run performance benchmark (default 5MB)\n"
        "  status                                   Show cluster health and storage stats\n"
        "  help                                     Show this help message\n"
        "  exit / quit                              Exit the REPL or program\n\n"
        "Examples:\n"
        "  StorageSphere upload report.pdf\n"
        "  StorageSphere benchmark\n"
        "  StorageSphere benchmark 10\n"
        "  StorageSphere disable-node node-0\n"
        "  StorageSphere health\n"
        "  StorageSphere download <file_id> ./restored.pdf\n"
        "  StorageSphere repair\n\n"
        "Interactive REPL (no command given):\n"
        "  StorageSphere\n"
        "  repl> upload myfile.bin\n"
        "  repl> disable-node node-0\n"
        "  repl> health --scan\n"
        "  repl> exit\n\n";
}

// ─────────────────────────────────────────────────────────────────────────────
// Factory
// ─────────────────────────────────────────────────────────────────────────────

CLIHandlerPtr make_cli_handler(
    storagesphere::storage::StorageEnginePtr  engine,
    storagesphere::core::MasterNodePtr        master_node,
    storagesphere::logging::Logger            logger) {
    return std::make_unique<CLIHandler>(
        std::move(engine), std::move(master_node), std::move(logger));
}

} // namespace storagesphere::cli
