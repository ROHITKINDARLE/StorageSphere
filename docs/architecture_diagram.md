# StorageSphere Phase 2 — Architecture Diagram

This document illustrates the internal architecture, subsystems, and dependency injection flow in StorageSphere.

## Subsystem Architecture & Dependency Injection

Dependency Inversion (DI) is strictly enforced in Phase 2. The `StorageEngine` does not have any concrete dependency on `MasterNode` or individual `StorageNode` maps. Instead, it relies on interfaces (`IMasterNode`) and the centralized `NodeRegistry` service.

```mermaid
classDiagram
    class main {
        +Composition Root
        +Instantiates Subsystems
    }

    class IStorageEngine {
        <<interface>>
        +store_file()
        +retrieve_file()
        +delete_file()
        +list_files()
    }

    class StorageEngine {
        -IChunkManager
        -IMetadataRepository
        -IMasterNode
        -NodeRegistry
    }

    class IMasterNode {
        <<interface>>
        +register_node()
        +allocate_chunk()
        +list_nodes()
        +healthy_node_count()
    }

    class MasterNode {
        -MetadataRepository
        -RoundRobinState
    }

    class NodeRegistry {
        +register_node()
        +find_node()
        +list_nodes()
    }

    class IStorageNode {
        <<interface>>
        +read_chunk()
        +write_chunk()
        +delete_chunk()
    }

    class StorageNode {
        -LocalDirectory
    }

    class IMetadataRepository {
        <<interface>>
        +save_file()
        +find_file()
        +save_block()
        +find_blocks_for_file()
    }

    class MetadataRepository {
        -InMemoryStore
    }

    main --> NodeRegistry : creates
    main --> MasterNode : creates
    main --> StorageEngine : creates
    main --> MetadataRepository : creates
    
    StorageEngine ..|> IStorageEngine : implements
    StorageEngine --> IMasterNode : uses (DI)
    StorageEngine --> NodeRegistry : uses (DI)
    StorageEngine --> IMetadataRepository : uses (DI)

    MasterNode ..|> IMasterNode : implements
    MasterNode --> IMetadataRepository : uses (DI)

    NodeRegistry --> IStorageNode : holds references (O(1))
    StorageNode ..|> IStorageNode : implements
    MetadataRepository ..|> IMetadataRepository : implements
```

## System Boundaries and Data Paths

- **Control Path**: The client CLI issues storage commands. File layout decisions and chunk distribution strategies are computed by the `MasterNode` service.
- **Data Path**: The `StorageEngine` performs direct, parallelizable (synchronous in Phase 2) block writes/reads to/from the target `StorageNode` locations resolved via `NodeRegistry`.

```
[ CLI ] ──(Control Requests)──> [ StorageEngine ]
                                        │
                                        ├──(Get Allocation Plan)──> [ IMasterNode ]
                                        │
                                        ├──(Resolve Target Nodes)──> [ NodeRegistry ]
                                        │
                                        └──(Direct I/O Writes)─────> [ StorageNode Disk Directories ]
```
