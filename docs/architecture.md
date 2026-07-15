# StorageSphere — Architecture Diagrams

## High-Level Architecture

```mermaid
graph TD
    CLI["CLI Layer<br/>ICLIHandler / CLIHandler"]
    SE["StorageEngine<br/>IStorageEngine"]
    CM["ChunkManager<br/>IChunkManager"]
    MR["MetadataRepository<br/>IMetadataRepository"]
    FM["IFileMetadata<br/>FileMetadataImpl"]
    BM["IBlockMetadata<br/>BlockMetadataImpl"]
    MN["MasterNode<br/>IMasterNode"]
    SN1["StorageNode 0"]
    SN2["StorageNode 1"]
    SN3["StorageNode 2"]
    CC["ClusterCoordinator<br/>IClusterCoordinator"]
    CS["ChecksumService"]
    ENC["AESEncryption (stub)"]
    COMP["ZLibCompression (stub)"]
    CFG["ConfigManager"]
    LOG["ConsoleLogger<br/>ILogger"]

    CLI --> SE
    SE --> CM
    SE --> MR
    SE --> MN
    SE --> FM
    SE --> BM
    SE --> CS
    CM --> CS
    MN --> SN1
    MN --> SN2
    MN --> SN3
    CC --> SN1
    CC --> SN2
    CC --> SN3
    CM --> ENC
    CM --> COMP
    LOG -.->|injected into| SE
    LOG -.->|injected into| MN
    LOG -.->|injected into| CC
    CFG -.->|loaded by| CLI
```

---

## Class Relationships

```mermaid
classDiagram
    class ILogger {
        <<interface>>
        +log(level, message)
        +info(message)
        +error(message)
        +set_level(level)
    }
    class ConsoleLogger {
        -min_level_ LogLevel
        -mutex_ mutex
        +log(level, message)
    }
    ILogger <|.. ConsoleLogger

    class Result~T,E~ {
        <<template>>
        +Ok(value) Result
        +Err(error) Result
        +is_ok() bool
        +value() T
        +error() E
        +map(fn) Result~U,E~
    }

    class IFileMetadata {
        <<interface>>
        +build(name, path, size, owner, rf) Result~FileRecord~
        +validate(record) Result~void~
    }
    class IBlockMetadata {
        <<interface>>
        +build(file_id, chunk_id, ...) Result~BlockRecord~
        +expected_block_count(size, chunk_size) uint32
    }
    class IMetadataRepository {
        <<interface>>
        +save_file(record) Result~void~
        +find_file(file_id) Result~FileRecord~
        +find_blocks_for_file(file_id) Result~vector~
        +save_block(record) Result~void~
    }

    class IStorageEngine {
        <<interface>>
        +store_file(path) Result~FileId~
        +retrieve_file(file_id, path) Result~void~
        +delete_file(file_id) Result~void~
        +list_files() Result~vector~
    }
    class StorageEngine {
        -chunk_manager_ IChunkManager
        -metadata_repo_ IMetadataRepository
        -master_node_ IMasterNode
        -file_metadata_ IFileMetadata
        -block_metadata_ IBlockMetadata
        -checksum_svc_ IChecksumService
        -logger_ ILogger
    }
    IStorageEngine <|.. StorageEngine
    StorageEngine --> IMetadataRepository
    StorageEngine --> IFileMetadata
    StorageEngine --> IBlockMetadata

    class IMasterNode {
        <<interface>>
        +register_node(node) Result~void~
        +allocate_chunk(rf) Result~ChunkPlacement~
        +get_chunk_locations(chunk_id) Result~vector~
        +healthy_node_count() uint32
    }
    class IStorageNode {
        <<interface>>
        +store_chunk(id, data) Result~void~
        +retrieve_chunk(id) Result~bytes~
        +node_info() NodeInfo
        +start() Result~void~
        +stop()
    }
    IMasterNode --> IStorageNode : manages

    class IClusterCoordinator {
        <<interface>>
        +register_node(id, addr, port)
        +send_heartbeat(id, status)
        +check_timeouts()
        +on_node_failure(callback)
    }

    class IChecksumService {
        <<interface>>
        +compute(data) Result~Checksum~
        +verify(data, expected) bool
        +algorithm_name() string_view
    }
    class IThreadPool {
        <<interface>>
        +submit(fn, args) future
        +shutdown()
        +active_threads() uint32
        +pending_tasks() uint32
    }
```

---

## Dependency Graph (CMake Targets)

```mermaid
graph LR
    common["ss_common"]
    logging["ss_logging"]
    utils["ss_utils"]
    security["ss_security"]
    config["ss_config"]
    metadata["ss_metadata"]
    storage["ss_storage"]
    core["ss_core"]
    network["ss_network"]
    cli["ss_cli"]
    exe["StorageSphere.exe"]

    common --> logging
    logging --> utils
    logging --> security
    logging --> config
    utils --> metadata
    common --> metadata
    metadata --> storage
    security --> storage
    utils --> storage
    storage --> core
    metadata --> core
    core --> network
    storage --> cli
    config --> cli
    cli --> exe
    network --> exe
    core --> exe
```

---

## Folder Architecture

```mermaid
graph TD
    root["StorageSphere/"]
    inc["include/ (public interfaces)"]
    src["src/ (concrete implementations)"]
    docs["docs/"]
    configs["configs/"]
    tests["tests/"]
    scripts["scripts/"]

    root --> inc & src & docs & configs & tests & scripts

    inc --> inc_common["common/ (Result, Types, Constants)"]
    inc --> inc_core["core/ (IMasterNode, IStorageNode)"]
    inc --> inc_meta["metadata/ (IFileMetadata, IBlockMetadata, IMetadataRepository)"]
    inc --> inc_storage["storage/ (IChunkManager, IStorageEngine)"]
    inc --> inc_net["network/ (IClusterCoordinator)"]
    inc --> inc_log["logging/ (ILogger)"]
    inc --> inc_utils["utils/ (ChecksumService, UUIDGenerator, IThreadPool)"]
    inc --> inc_sec["security/ (IEncryption, ICompression)"]
    inc --> inc_cli["cli/ (ICLIHandler)"]

    src --> src_impl["Mirrors include/ structure<br/>with concrete .hpp/.cpp pairs"]
    src --> src_config["config/ (ConfigManager)"]
```
