#pragma once

#include <memory>
#include <string>
#include <vector>

#include "protocol_client.hpp"
#include "protocol_factory.hpp"

class ConnectionManager {
public:
    bool connect(const ConnectionProfile& profile, std::string& error);

    std::vector<FileEntry> listDirectory(const std::string& path, std::string& error);
    bool uploadFile(const std::string& local_path, const std::string& remote_path, std::string& error);
    bool downloadFile(const std::string& remote_path, const std::string& local_path, std::string& error);
    bool createDirectory(const std::string& remote_path, std::string& error);
    bool renamePath(const std::string& old_remote_path, const std::string& new_remote_path, std::string& error);
    bool copyPath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error);
    bool movePath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error);
    bool removePath(const std::string& remote_path, std::string& error);

    bool isConnected() const { return client_ != nullptr; }

private:
    std::unique_ptr<IProtocolClient> client_;
};
