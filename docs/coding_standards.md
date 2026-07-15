# StorageSphere — Coding Standards

## Language Version
- C++20 (GCC 12+, Clang 14+, MSVC 19.29+)
- `CMAKE_CXX_STANDARD 20`, `CMAKE_CXX_EXTENSIONS OFF`

## Naming Conventions

| Entity | Convention | Example |
|---|---|---|
| Namespaces | `snake_case` | `storagesphere::metadata` |
| Classes / Structs | `PascalCase` | `StorageEngine`, `FileRecord` |
| Interfaces | `IPascalCase` | `IStorageEngine`, `ILogger` |
| Methods | `snake_case` | `store_file()`, `find_block()` |
| Private members | `snake_case_` | `logger_`, `chunk_manager_` |
| Constants | `UPPER_SNAKE_CASE` | `DEFAULT_CHUNK_SIZE_BYTES` |
| Template params | single uppercase | `T`, `E`, `F` |
| Files | `PascalCase.hpp/.cpp` | `StorageEngine.cpp` |

## Memory Management
- **Never** use raw `new` or `delete`.
- Use `std::make_shared<T>()` for shared ownership.
- Use `std::make_unique<T>()` for sole ownership (CLI, one-per-process singletons).
- Prefer factory free functions (`make_storage_engine(...)`) over constructors.

## Error Handling
- Every fallible function returns `Result<T, StorageError>`.
- Mark all such functions `[[nodiscard]]`.
- Never throw exceptions from business logic. Exceptions are only permitted in constructors for unrecoverable errors (e.g., out of memory).
- Use `StorageError` enum — never return raw integers.

## Dependency Injection
- All classes receive **every** dependency via constructor.
- No global singletons, no service locators.
- Logger is `std::shared_ptr<ILogger>` (shared).
- All other services may be `std::shared_ptr` (shared) or `std::unique_ptr` (owned).

## Interface Design
- Abstract interfaces have virtual destructor and deleted copy/assign operators.
- Move constructor and move assignment are defaulted.
- Prefer `std::string_view` over `const std::string&` for read-only string params.
- Prefer `std::span<const std::byte>` over `const std::vector<std::byte>&` for byte buffers.

## Documentation
- Every class gets a Doxygen block with: Purpose, Responsibilities, Public methods, Relationships, Future responsibilities.
- Every public method has a one-line `///` summary and `@param`/`@returns` where non-trivial.
- Mark Phase N integration points inline: `// Phase 3: replace with OpenSSL EVP ...`

## CMake
- Each subsystem is its own STATIC library target (`ss_*`).
- Include directories use `target_include_directories` (not global `include_directories`).
- Compiler flags are applied via an `INTERFACE` library (`ss_compile_options`).
- Tests are conditionally compiled via `option(SS_BUILD_TESTS ...)`.
