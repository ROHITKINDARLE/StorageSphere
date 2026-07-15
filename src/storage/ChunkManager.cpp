/**
 * @file ChunkManager.cpp
 * @brief Filesystem chunk manager skeleton implementation.
 */

#include "storage/ChunkManager.hpp"

#include <fstream>
#include <iterator>

namespace storagesphere::storage {

ChunkManager::ChunkManager(std::filesystem::path                      root_dir,
                             storagesphere::utils::ChecksumServicePtr  checksum_svc,
                             storagesphere::logging::Logger             logger)
    : root_dir_(std::move(root_dir))
    , checksum_svc_(std::move(checksum_svc))
    , logger_(std::move(logger))
{
    std::error_code ec;
    std::filesystem::create_directories(root_dir_, ec);
}

storagesphere::Result<void>
ChunkManager::write_chunk(const storagesphere::ChunkId& chunk_id,
                           std::span<const std::byte> data) {
    std::lock_guard lock(mutex_);
    const auto path = chunk_path(chunk_id);
    logger_->debug("[ChunkManager] Writing chunk: " + chunk_id);

    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::WriteError);
    }
    ofs.write(reinterpret_cast<const char*>(data.data()),
              static_cast<std::streamsize>(data.size()));
    if (!ofs) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::WriteError);
    }
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<std::vector<std::byte>>
ChunkManager::read_chunk(const storagesphere::ChunkId& chunk_id) const {
    std::lock_guard lock(mutex_);
    const auto path = chunk_path(chunk_id);
    if (!std::filesystem::exists(path)) {
        return storagesphere::Result<std::vector<std::byte>>::Err(
            storagesphere::StorageError::ChunkNotFound);
    }

    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        return storagesphere::Result<std::vector<std::byte>>::Err(
            storagesphere::StorageError::ReadError);
    }

    // Read the file into a char buffer, then reinterpret as std::byte.
    // std::istreambuf_iterator<char> cannot directly initialize vector<std::byte>
    // because std::byte is not constructible from char (by design in C++17+).
    const std::string char_buf(
        (std::istreambuf_iterator<char>(ifs)),
        std::istreambuf_iterator<char>());

    std::vector<std::byte> data;
    data.reserve(char_buf.size());
    for (const char c : char_buf) {
        data.push_back(static_cast<std::byte>(c));
    }

    // Stub: checksum verification would happen here in Phase 3
    logger_->debug("[ChunkManager] Read chunk: " + chunk_id +
                   " (" + std::to_string(data.size()) + " bytes)");
    return storagesphere::Result<std::vector<std::byte>>::Ok(std::move(data));
}

storagesphere::Result<void>
ChunkManager::delete_chunk(const storagesphere::ChunkId& chunk_id) {
    std::lock_guard lock(mutex_);
    const auto path = chunk_path(chunk_id);
    std::error_code ec;
    if (!std::filesystem::remove(path, ec)) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::ChunkNotFound);
    }
    return storagesphere::Result<void>::Ok();
}

bool ChunkManager::chunk_exists(const storagesphere::ChunkId& chunk_id) const noexcept {
    return std::filesystem::exists(chunk_path(chunk_id));
}

storagesphere::Result<storagesphere::Size>
ChunkManager::chunk_size(const storagesphere::ChunkId& chunk_id) const {
    std::error_code ec;
    const auto sz = std::filesystem::file_size(chunk_path(chunk_id), ec);
    if (ec) {
        return storagesphere::Result<storagesphere::Size>::Err(
            storagesphere::StorageError::ChunkNotFound);
    }
    return storagesphere::Result<storagesphere::Size>::Ok(
        static_cast<storagesphere::Size>(sz));
}

storagesphere::Result<std::vector<storagesphere::ChunkId>>
ChunkManager::list_chunks() const {
    std::lock_guard lock(mutex_);
    std::vector<storagesphere::ChunkId> ids;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(root_dir_, ec)) {
        if (entry.path().extension() == ".chunk") {
            ids.push_back(entry.path().stem().string());
        }
    }
    return storagesphere::Result<std::vector<storagesphere::ChunkId>>::Ok(std::move(ids));
}

std::filesystem::path
ChunkManager::chunk_path(const storagesphere::ChunkId& id) const {
    return root_dir_ / (id + ".chunk");
}

ChunkManagerPtr make_chunk_manager(std::filesystem::path                     root_dir,
                                    storagesphere::utils::ChecksumServicePtr  checksum_svc,
                                    storagesphere::logging::Logger             logger) {
    return std::make_shared<ChunkManager>(
        std::move(root_dir), std::move(checksum_svc), std::move(logger));
}

} // namespace storagesphere::storage
