/**
 * @file ICLIHandler.hpp
 * @brief Contract for the StorageSphere command-line interface.
 *
 * The CLI handler parses argv, dispatches to the appropriate service,
 * and formats output for human consumption. It is intentionally thin —
 * all business logic lives in the service layer below.
 *
 * @namespace storagesphere::cli
 */

#pragma once

#include "common/Result.hpp"

#include <memory>
#include <span>
#include <string>
#include <vector>

namespace storagesphere::cli {

/**
 * @brief Parsed representation of a CLI command invocation.
 */
struct Command {
    std::string              name;   ///< Command name (e.g., "upload", "list").
    std::vector<std::string> args;   ///< Positional arguments.
    std::vector<std::pair<std::string, std::string>> flags; ///< --key=value pairs.
};

/**
 * @brief Abstract CLI handler interface.
 *
 * Purpose:
 *   Parse argc/argv into Command structs and route them to services.
 *
 * Responsibilities:
 *   - Parse raw argc/argv into a Command.
 *   - Dispatch commands to the correct service (StorageEngine, MasterNode).
 *   - Format and print results and errors to stdout/stderr.
 *   - Provide a help/usage string for each recognised command.
 *
 * Public methods:
 *   - run()        — entry point; parses and dispatches one command.
 *   - parse()      — parse argc/argv into a Command struct.
 *   - dispatch()   — execute a parsed Command via the service layer.
 *   - print_help() — print usage information.
 *
 * Relationships:
 *   - Injected with IStorageEngine and ILogger via constructor.
 *   - Called from main().
 *
 * Future responsibilities:
 *   - Phase 2: Interactive REPL mode.
 *   - Phase 3: JSON output mode (--json flag) for scripting.
 */
class ICLIHandler {
public:
    virtual ~ICLIHandler() = default;

    ICLIHandler(const ICLIHandler&)            = delete;
    ICLIHandler& operator=(const ICLIHandler&) = delete;
    ICLIHandler(ICLIHandler&&)                 = default;
    ICLIHandler& operator=(ICLIHandler&&)      = default;

    /// Entry point: parse @p argc/@p argv and dispatch the command.
    /// Returns 0 on success, non-zero on failure (suitable for main() return).
    [[nodiscard]] virtual int run(int argc, char** argv) = 0;

    /// Parses @p argc/@p argv into a Command struct.
    [[nodiscard]] virtual storagesphere::Result<Command>
    parse(int argc, char** argv) const = 0;

    /// Executes @p command using the injected service dependencies.
    [[nodiscard]] virtual storagesphere::Result<void>
    dispatch(const Command& command) = 0;

    /// Prints usage information to stdout.
    virtual void print_help() const = 0;

protected:
    ICLIHandler() = default;
};

using CLIHandlerPtr = std::unique_ptr<ICLIHandler>;

} // namespace storagesphere::cli
