#pragma once

#include <filesystem>
#include <string>

#include "protocol_client.hpp"

class LocalMappedProtocolClient : public IProtocolClient {
public:
    explicit LocalMappedProtocolClient(ProtocolType protocol);

    bool connect(const ConnectionProfile& profile, std::string& error) override;
    std::vector<FileEntry> listDirectory(const std::string& path, std::string& error) override;
    bool uploadFile(const std::string& local_path, const std::string& remote_path, std::string& error) override;
    bool downloadFile(const std::string& remote_path, const std::string& local_path, std::string& error) override;
    bool createDirectory(const std::string& remote_path, std::string& error) override;
    bool renamePath(const std::string& old_remote_path, const std::string& new_remote_path, std::string& error) override;
    bool copyPath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) override;
    bool movePath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) override;
    bool removePath(const std::string& remote_path, std::string& error) override;

private:
    std::filesystem::path mapRemotePath(const std::string& remote_path) const;
    bool copyRecursively(const std::filesystem::path& from, const std::filesystem::path& to, std::string& error);

    ProtocolType protocol_;
    bool connected_ {false};
    std::filesystem::path remote_root_;
};
