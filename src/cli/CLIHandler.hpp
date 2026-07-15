/**
 * @file CLIHandler.hpp
 * @brief Concrete CLI handler — Phase 4 additions.
 *
 * Phase 4 additions:
 *   health                                 — displays health summary
 *   repair                                 — re-replicates under-replicated chunks
 *   nodes                                  — displays nodes status table
 *   replicas <filename>                    — lists locations of replicas for a file
 *   disable-node <node_id>                 — marks node as offline
 *   enable-node <node_id>                  — marks node as online
 *
 * Phase 3 additions:
 *   versions, restore, verify
 */

#pragma once

#include "cli/ICLIHandler.hpp"
#include "storage/IStorageEngine.hpp"
#include "storage/StorageEngine.hpp"        // concrete — for Phase 3/4 methods
#include "core/IMasterNode.hpp"
#include "logging/ILogger.hpp"

namespace storagesphere::cli {

class CLIHandler final : public ICLIHandler {
public:
    CLIHandler(storagesphere::storage::StorageEnginePtr  engine,
               storagesphere::core::MasterNodePtr        master_node,
               storagesphere::logging::Logger            logger);

    [[nodiscard]] int run(int argc, char** argv) override;

    [[nodiscard]] storagesphere::Result<Command>
    parse(int argc, char** argv) const override;

    [[nodiscard]] storagesphere::Result<void>
    dispatch(const Command& command) override;

    void print_help() const override;

    /// Interactive REPL — runs until the user types "exit"/"quit" or sends EOF.
    int run_repl();

private:
    storagesphere::storage::StorageEnginePtr  engine_;
    storagesphere::core::MasterNodePtr        master_node_;
    storagesphere::logging::Logger            logger_;

    /// Cast engine_ to concrete StorageEngine for Phase 3 methods.
    [[nodiscard]] storagesphere::storage::StorageEngine* concrete_engine() const;

    // ── Phase 2 commands ──────────────────────────────────────────────────
    [[nodiscard]] storagesphere::Result<void> cmd_upload(const Command& c);
    [[nodiscard]] storagesphere::Result<void> cmd_download(const Command& c);
    [[nodiscard]] storagesphere::Result<void> cmd_delete(const Command& c);
    [[nodiscard]] storagesphere::Result<void> cmd_list();
    [[nodiscard]] storagesphere::Result<void> cmd_status();

    // ── Phase 3 commands ──────────────────────────────────────────────────
    [[nodiscard]] storagesphere::Result<void> cmd_versions(const Command& c);
    [[nodiscard]] storagesphere::Result<void> cmd_restore(const Command& c);
    [[nodiscard]] storagesphere::Result<void> cmd_verify();

    // ── Phase 4 commands ──────────────────────────────────────────────────
    [[nodiscard]] storagesphere::Result<void> cmd_health(const Command& c);
    [[nodiscard]] storagesphere::Result<void> cmd_repair();
    [[nodiscard]] storagesphere::Result<void> cmd_nodes();
    [[nodiscard]] storagesphere::Result<void> cmd_replicas(const Command& c);
    [[nodiscard]] storagesphere::Result<void> cmd_disable_node(const Command& c);
    [[nodiscard]] storagesphere::Result<void> cmd_enable_node(const Command& c);
    [[nodiscard]] storagesphere::Result<void> cmd_benchmark(const Command& c);
};

[[nodiscard]] CLIHandlerPtr make_cli_handler(
    storagesphere::storage::StorageEnginePtr  engine,
    storagesphere::core::MasterNodePtr        master_node,
    storagesphere::logging::Logger            logger);

} // namespace storagesphere::cli
