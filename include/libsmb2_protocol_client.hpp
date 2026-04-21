#pragma once

#include <cstdint>
#include <string>

#include "protocol_client.hpp"

struct smb_session;

class Libsmb2ProtocolClient : public IProtocolClient {
public:
    Libsmb2ProtocolClient() = default;
    ~Libsmb2ProtocolClient() override;

    Libsmb2ProtocolClient(const Libsmb2ProtocolClient&) = delete;
    Libsmb2ProtocolClient& operator=(const Libsmb2ProtocolClient&) = delete;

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
    void disconnect();
    static std::string userPathToSmbRelative(const std::string& path);
    std::string fullSmbPath(const std::string& remote_path) const;
    std::string findPatternForList(const std::string& remote_dir) const;

    ConnectionProfile profile_;
    smb_session* session_ {nullptr};
    std::uint16_t tid_ {0};
    std::string share_path_prefix_;
    bool connected_ {false};
};
