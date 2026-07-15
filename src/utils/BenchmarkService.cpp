#include "utils/BenchmarkService.hpp"
#include "core/MasterNode.hpp"
#include <filesystem>
#include <fstream>
#include <chrono>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <vector>

namespace storagesphere::benchmark {

BenchmarkService::BenchmarkService(storagesphere::storage::StorageEnginePtr engine,
                                   storagesphere::core::MasterNodePtr master_node,
                                   storagesphere::logging::Logger logger)
    : engine_(std::move(engine))
    , master_node_(std::move(master_node))
    , logger_(std::move(logger))
{}

storagesphere::storage::StorageEngine* BenchmarkService::concrete_engine() const {
    return dynamic_cast<storagesphere::storage::StorageEngine*>(engine_.get());
}

storagesphere::Result<BenchmarkReport>
BenchmarkService::run_benchmark(double dataset_size_mb) {
    logger_->info("[BenchmarkService] Starting StorageSphere Benchmark (Dataset Size: " + 
                  std::to_string(dataset_size_mb) + " MB)...");

    auto* concrete_eng = concrete_engine();
    if (!concrete_eng) {
        return storagesphere::Result<BenchmarkReport>::Err(storagesphere::StorageError::NotImplemented);
    }

    std::filesystem::create_directories("data");
    std::filesystem::path input_path = "data/benchmark_test_input.tmp";
    std::filesystem::path output_path = "data/benchmark_test_output.tmp";

    // Clean up any stale files
    if (std::filesystem::exists(input_path)) std::filesystem::remove(input_path);
    if (std::filesystem::exists(output_path)) std::filesystem::remove(output_path);

    // 1. Generate temp file
    std::ofstream ofs(input_path, std::ios::binary);
    if (!ofs) {
        logger_->error("[BenchmarkService] ERROR: Failed to create temp file " + input_path.string());
        return storagesphere::Result<BenchmarkReport>::Err(storagesphere::StorageError::WriteError);
    }

    std::vector<char> dummy_data(65536, 0x5A);
    std::size_t bytes_to_write = static_cast<std::size_t>(dataset_size_mb * 1024.0 * 1024.0);
    std::size_t written = 0;
    while (written < bytes_to_write) {
        std::size_t to_write = std::min(dummy_data.size(), bytes_to_write - written);
        ofs.write(dummy_data.data(), to_write);
        written += to_write;
    }
    ofs.close();

    // 2. Upload Phase
    auto t_start_upload = std::chrono::steady_clock::now();
    auto upload_res = concrete_eng->store_file(input_path);
    auto t_end_upload = std::chrono::steady_clock::now();

    if (!upload_res) {
        std::filesystem::remove(input_path);
        logger_->error("[BenchmarkService] ERROR: Upload failed during benchmark.");
        return storagesphere::Result<BenchmarkReport>::Err(upload_res.error());
    }

    storagesphere::FileId file_id = upload_res.value();
    double upload_time_ms = std::chrono::duration<double, std::milli>(t_end_upload - t_start_upload).count();

    // Get block count
    std::uint32_t block_count = 0;
    std::uint32_t replication_factor = 1;
    auto blocks_res = concrete_eng->concrete_repo()->find_blocks_for_file(file_id);
    if (blocks_res) {
        block_count = static_cast<std::uint32_t>(blocks_res.value().size());
        if (!blocks_res.value().empty()) {
            replication_factor = blocks_res.value().front().replication_factor;
        }
    }

    double upload_throughput_mb_s = dataset_size_mb / (upload_time_ms / 1000.0);
    
    // Retrieve direct timings
    double primary_write_time_ms = concrete_eng->get_last_primary_write_time_ms();
    double replica_write_time_ms = concrete_eng->get_last_replica_write_time_ms();
    double total_replication_time_ms = concrete_eng->get_last_total_replication_time_ms();

    // Write latency is based on total physical block writes
    double average_block_write_latency_ms = 0.0;
    std::uint32_t total_physical_writes = block_count * replication_factor;
    if (total_physical_writes > 0) {
        average_block_write_latency_ms = total_replication_time_ms / total_physical_writes;
    }

    // 3. Download Phase
    auto t_start_download = std::chrono::steady_clock::now();
    auto download_res = concrete_eng->retrieve_file(file_id, output_path);
    auto t_end_download = std::chrono::steady_clock::now();

    if (!download_res) {
        (void)concrete_eng->delete_file(file_id);
        std::filesystem::remove(input_path);
        std::filesystem::remove(output_path);
        logger_->error("[BenchmarkService] ERROR: Download failed during benchmark.");
        return storagesphere::Result<BenchmarkReport>::Err(download_res.error());
    }

    double download_time_ms = std::chrono::duration<double, std::milli>(t_end_download - t_start_download).count();
    double download_throughput_mb_s = dataset_size_mb / (download_time_ms / 1000.0);
    double average_block_read_latency_ms = download_time_ms / (block_count > 0 ? block_count : 1);

    // 4. Health Scan Phase
    auto t_start_health = std::chrono::steady_clock::now();
    (void)concrete_eng->health_check();
    auto t_end_health = std::chrono::steady_clock::now();
    double health_scan_time_ms = std::chrono::duration<double, std::milli>(t_end_health - t_start_health).count();

    // 5. Repair Phase
    double repair_time_ms = 0.0;
    double repair_throughput_mb_s = 0.0;

    auto* concrete_master = dynamic_cast<storagesphere::core::MasterNode*>(master_node_.get());
    if (concrete_master && blocks_res && !blocks_res.value().empty()) {
        const auto& block = blocks_res.value().front();
        std::string node_to_disable = "";
        for (const auto& nid : block.replica_nodes) {
            if (nid != block.primary_node) {
                node_to_disable = nid;
                break;
            }
        }
        if (node_to_disable.empty() && block.replica_nodes.size() > 1) {
            node_to_disable = block.replica_nodes.back();
        }

        if (!node_to_disable.empty()) {
            auto original_state = concrete_master->get_node_state(node_to_disable);
            // Disable node
            (void)concrete_master->set_node_state(node_to_disable, storagesphere::StorageNodeState::OFFLINE);
            
            // Health check to mark block under-replicated
            (void)concrete_eng->health_check();

            // Measure repair
            auto t_start_repair = std::chrono::steady_clock::now();
            auto repair_rep = concrete_eng->repair();
            auto t_end_repair = std::chrono::steady_clock::now();

            repair_time_ms = std::chrono::duration<double, std::milli>(t_end_repair - t_start_repair).count();
            
            double block_size_mb = static_cast<double>(block.size_bytes) / (1024.0 * 1024.0);
            if (repair_rep.blocks_repaired > 0 && repair_time_ms > 0.0) {
                repair_throughput_mb_s = (block_size_mb * repair_rep.blocks_repaired) / (repair_time_ms / 1000.0);
            }

            // Re-enable node
            (void)concrete_master->set_node_state(node_to_disable, original_state);
        }
    }

    // 6. Cleanup
    (void)concrete_eng->delete_file(file_id);
    if (std::filesystem::exists(input_path)) std::filesystem::remove(input_path);
    if (std::filesystem::exists(output_path)) std::filesystem::remove(output_path);

    // Build Report
    BenchmarkReport report;
    report.upload_time_ms = upload_time_ms;
    report.download_time_ms = download_time_ms;
    report.health_scan_time_ms = health_scan_time_ms;
    report.repair_time_ms = repair_time_ms;
    report.upload_throughput_mb_s = upload_throughput_mb_s;
    report.download_throughput_mb_s = download_throughput_mb_s;
    report.repair_throughput_mb_s = repair_throughput_mb_s;
    report.average_block_write_latency_ms = average_block_write_latency_ms;
    report.average_block_read_latency_ms = average_block_read_latency_ms;
    report.primary_write_time_ms = primary_write_time_ms;
    report.replica_write_time_ms = replica_write_time_ms;
    report.total_replication_time_ms = total_replication_time_ms;
    report.dataset_size_mb = dataset_size_mb;
    report.block_count = block_count;

    return storagesphere::Result<BenchmarkReport>::Ok(report);
}

std::string BenchmarkService::to_cli_string(const BenchmarkReport& report) const {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << "\n==============================================================================\n"
        << "                        STORAGESPHERE BENCHMARK REPORT\n"
        << "==============================================================================\n"
        << std::left << std::setw(30) << "Dataset Size" << ": " << report.dataset_size_mb << " MB (" << report.block_count << " blocks)\n"
        << std::left << std::setw(30) << "Upload Time" << ": " << report.upload_time_ms << " ms\n"
        << std::left << std::setw(30) << "Upload Throughput" << ": " << report.upload_throughput_mb_s << " MB/s\n"
        << std::left << std::setw(30) << "Download Time" << ": " << report.download_time_ms << " ms\n"
        << std::left << std::setw(30) << "Download Throughput" << ": " << report.download_throughput_mb_s << " MB/s\n"
        << "------------------------------------------------------------------------------\n"
        << std::left << std::setw(30) << "Primary Write Time" << ": " << report.primary_write_time_ms << " ms\n"
        << std::left << std::setw(30) << "Replica Write Time" << ": " << report.replica_write_time_ms << " ms\n"
        << std::left << std::setw(30) << "Total Replication Time" << ": " << report.total_replication_time_ms << " ms\n"
        << std::left << std::setw(30) << "Avg Block Write Latency" << ": " << report.average_block_write_latency_ms << " ms\n"
        << std::left << std::setw(30) << "Avg Block Read Latency" << ": " << report.average_block_read_latency_ms << " ms\n"
        << "------------------------------------------------------------------------------\n"
        << std::left << std::setw(30) << "Health Scan Duration" << ": " << report.health_scan_time_ms << " ms\n"
        << std::left << std::setw(30) << "Repair Execution Time" << ": " << report.repair_time_ms << " ms\n"
        << std::left << std::setw(30) << "Repair Throughput" << ": " << report.repair_throughput_mb_s << " MB/s\n"
        << "==============================================================================\n";
    return oss.str();
}

std::string BenchmarkService::to_csv_string(const BenchmarkReport& report) const {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(4);
    oss << "Metric,Value,Unit\n"
        << "Dataset Size," << report.dataset_size_mb << ",MB\n"
        << "Block Count," << report.block_count << ",count\n"
        << "Upload Time," << report.upload_time_ms << ",ms\n"
        << "Upload Throughput," << report.upload_throughput_mb_s << ",MB/s\n"
        << "Download Time," << report.download_time_ms << ",ms\n"
        << "Download Throughput," << report.download_throughput_mb_s << ",MB/s\n"
        << "Primary Write Time," << report.primary_write_time_ms << ",ms\n"
        << "Replica Write Time," << report.replica_write_time_ms << ",ms\n"
        << "Total Replication Time," << report.total_replication_time_ms << ",ms\n"
        << "Avg Block Write Latency," << report.average_block_write_latency_ms << ",ms\n"
        << "Avg Block Read Latency," << report.average_block_read_latency_ms << ",ms\n"
        << "Health Scan Duration," << report.health_scan_time_ms << ",ms\n"
        << "Repair Execution Time," << report.repair_time_ms << ",ms\n"
        << "Repair Throughput," << report.repair_throughput_mb_s << ",MB/s\n";
    return oss.str();
}

} // namespace storagesphere::benchmark
