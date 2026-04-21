#pragma once

#include <string>

enum class ProtocolType {
    SMB,
    NFS,
    SFTP,
    WEBDAV
};

struct ConnectionProfile {
    std::string name;
    ProtocolType protocol;
    std::string host;
    int port {0};
    std::string username;
    std::string password;
    std::string remote_root;
    bool save_password {false};
};

inline std::string protocolToString(ProtocolType protocol) {
    switch (protocol) {
        case ProtocolType::SMB:
            return "smb";
        case ProtocolType::NFS:
            return "nfs";
        case ProtocolType::SFTP:
            return "sftp";
        case ProtocolType::WEBDAV:
            return "webdav";
    }
    return "unknown";
}
