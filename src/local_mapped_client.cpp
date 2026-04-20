#include "local_mapped_client.hpp"

#include <algorithm>
#include <filesystem>
#include <system_error>

LocalMappedProtocolClient::LocalMappedProtocolClient(ProtocolType protocol)
    : protocol_(protocol) {}

bool LocalMappedProtocolClient::connect(const ConnectionProfile& profile, std::string& error) {
    if (profile.protocol != protocol_) {
        error = "Protocol mismatch";
        return false;
    }
    if (profile.remote_root.empty()) {
        error = "remote_root is required for MVP adapter";
        return false;
    }

    std::filesystem::path root(profile.remote_root);
    std::error_code ec;
    const bool exists = std::filesystem::exists(root, ec);
    if (ec || !exists) {
        error = "remote_root does not exist: " + profile.remote_root;
        return false;
    }

    remote_root_ = std::filesystem::weakly_canonical(root, ec);
    if (ec) {
        error = "failed to canonicalize remote_root";
        return false;
    }

    connected_ = true;
    return true;
}

std::filesystem::path LocalMappedProtocolClient::mapRemotePath(const std::string& remote_path) const {
    if (remote_path.empty() || remote_path == "/") {
        return remote_root_;
    }

    std::string normalized = remote_path;
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    if (!normalized.empty() && normalized.front() == '/') {
        normalized.erase(normalized.begin());
    }
    return remote_root_ / normalized;
}

std::vector<FileEntry> LocalMappedProtocolClient::listDirectory(const std::string& path, std::string& error) {
    std::vector<FileEntry> entries;
    if (!connected_) {
        error = "not connected";
        return entries;
    }

    std::error_code ec;
    auto dir_path = mapRemotePath(path);
    if (!std::filesystem::exists(dir_path, ec) || !std::filesystem::is_directory(dir_path, ec)) {
        error = "directory does not exist: " + dir_path.string();
        return entries;
    }

    for (const auto& entry : std::filesystem::directory_iterator(dir_path, ec)) {
        if (ec) {
            error = "failed to list directory: " + ec.message();
            return {};
        }

        FileEntry item {};
        item.path = entry.path().filename().string();
        item.is_directory = entry.is_directory(ec);
        item.size = item.is_directory ? 0 : entry.file_size(ec);
        entries.push_back(item);
    }
    return entries;
}

bool LocalMappedProtocolClient::uploadFile(const std::string& local_path, const std::string& remote_path, std::string& error) {
    std::error_code ec;
    auto src = std::filesystem::path(local_path);
    auto dst = mapRemotePath(remote_path);

    if (!std::filesystem::exists(src, ec)) {
        error = "local file not found: " + local_path;
        return false;
    }

    std::filesystem::create_directories(dst.parent_path(), ec);
    if (ec) {
        error = "failed to create target directory: " + ec.message();
        return false;
    }

    std::filesystem::copy_file(src, dst, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        error = "upload failed: " + ec.message();
        return false;
    }
    return true;
}

bool LocalMappedProtocolClient::downloadFile(const std::string& remote_path, const std::string& local_path, std::string& error) {
    std::error_code ec;
    auto src = mapRemotePath(remote_path);
    auto dst = std::filesystem::path(local_path);

    if (!std::filesystem::exists(src, ec)) {
        error = "remote file not found: " + remote_path;
        return false;
    }

    std::filesystem::create_directories(dst.parent_path(), ec);
    if (ec) {
        error = "failed to prepare local path: " + ec.message();
        return false;
    }

    std::filesystem::copy_file(src, dst, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        error = "download failed: " + ec.message();
        return false;
    }
    return true;
}

bool LocalMappedProtocolClient::createDirectory(const std::string& remote_path, std::string& error) {
    std::error_code ec;
    std::filesystem::create_directories(mapRemotePath(remote_path), ec);
    if (ec) {
        error = "mkdir failed: " + ec.message();
        return false;
    }
    return true;
}

bool LocalMappedProtocolClient::renamePath(const std::string& old_remote_path, const std::string& new_remote_path, std::string& error) {
    std::error_code ec;
    std::filesystem::rename(mapRemotePath(old_remote_path), mapRemotePath(new_remote_path), ec);
    if (ec) {
        error = "rename failed: " + ec.message();
        return false;
    }
    return true;
}

bool LocalMappedProtocolClient::copyRecursively(const std::filesystem::path& from, const std::filesystem::path& to, std::string& error) {
    std::error_code ec;
    if (!std::filesystem::exists(from, ec)) {
        error = "source path does not exist";
        return false;
    }

    if (std::filesystem::is_directory(from, ec)) {
        std::filesystem::create_directories(to, ec);
        if (ec) {
            error = "failed to create target directory";
            return false;
        }
        for (const auto& entry : std::filesystem::directory_iterator(from, ec)) {
            if (ec) {
                error = "failed to iterate source directory";
                return false;
            }
            auto next_from = entry.path();
            auto next_to = to / entry.path().filename();
            if (!copyRecursively(next_from, next_to, error)) {
                return false;
            }
        }
        return true;
    }

    std::filesystem::create_directories(to.parent_path(), ec);
    if (ec) {
        error = "failed to prepare target parent directory";
        return false;
    }
    std::filesystem::copy_file(from, to, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        error = "failed to copy file";
        return false;
    }
    return true;
}

bool LocalMappedProtocolClient::copyPath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) {
    return copyRecursively(mapRemotePath(source_remote_path), mapRemotePath(target_remote_path), error);
}

bool LocalMappedProtocolClient::movePath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) {
    if (!copyPath(source_remote_path, target_remote_path, error)) {
        return false;
    }
    return removePath(source_remote_path, error);
}

bool LocalMappedProtocolClient::removePath(const std::string& remote_path, std::string& error) {
    std::error_code ec;
    auto target = mapRemotePath(remote_path);
    const auto removed_count = std::filesystem::remove_all(target, ec);
    if (ec || removed_count == 0) {
        error = "remove failed: " + ec.message();
        return false;
    }
    return true;
}
