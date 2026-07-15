#pragma once

#include "common/Result.hpp"
#include "storage/StorageEngine.hpp"
#include "core/IMasterNode.hpp"
#include "logging/ILogger.hpp"
#include <string>
#include <cstdint>

namespace storagesphere::benchmark {

struct BenchmarkReport {
    double upload_time_ms;
    double download_time_ms;
    double health_scan_time_ms;
    double repair_time_ms;
    double upload_throughput_mb_s;
    double download_throughput_mb_s;
    double repair_throughput_mb_s;
    double average_block_write_latency_ms;
    double average_block_read_latency_ms;
    double primary_write_time_ms;
    double replica_write_time_ms;
    double total_replication_time_ms;
    double dataset_size_mb;
    std::uint32_t block_count;
};

class BenchmarkService {
public:
    BenchmarkService(storagesphere::storage::StorageEnginePtr engine,
                     storagesphere::core::MasterNodePtr master_node,
                     storagesphere::logging::Logger logger);

    [[nodiscard]] storagesphere::Result<BenchmarkReport>
    run_benchmark(double dataset_size_mb);

    [[nodiscard]] std::string
    to_cli_string(const BenchmarkReport& report) const;

    [[nodiscard]] std::string
    to_csv_string(const BenchmarkReport& report) const;

private:
    storagesphere::storage::StorageEnginePtr engine_;
    storagesphere::core::MasterNodePtr master_node_;
    storagesphere::logging::Logger logger_;

    [[nodiscard]] storagesphere::storage::StorageEngine* concrete_engine() const;
};

} // namespace storagesphere::benchmark
