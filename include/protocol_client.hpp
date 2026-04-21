#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "types.hpp"

struct FileEntry {
    std::string path;
    bool is_directory {false};
    std::uintmax_t size {0};
};

class IProtocolClient {
public:
    virtual ~IProtocolClient() = default;

    virtual bool connect(const ConnectionProfile& profile, std::string& error) = 0;
    virtual std::vector<FileEntry> listDirectory(const std::string& path, std::string& error) = 0;
    virtual bool uploadFile(const std::string& local_path, const std::string& remote_path, std::string& error) = 0;
    virtual bool downloadFile(const std::string& remote_path, const std::string& local_path, std::string& error) = 0;
    virtual bool createDirectory(const std::string& remote_path, std::string& error) = 0;
    virtual bool renamePath(const std::string& old_remote_path, const std::string& new_remote_path, std::string& error) = 0;
    virtual bool copyPath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) = 0;
    virtual bool movePath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) = 0;
    virtual bool removePath(const std::string& remote_path, std::string& error) = 0;
};
