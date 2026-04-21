#include <algorithm>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "connection_manager.hpp"
#include "connection_store.hpp"
#include "credential_store.hpp"
#include "logger.hpp"

namespace {
ProtocolType parseProtocol(const std::string& raw) {
    if (raw == "smb") {
        return ProtocolType::SMB;
    }
    if (raw == "nfs") {
        return ProtocolType::NFS;
    }
    if (raw == "sftp") {
        return ProtocolType::SFTP;
    }
    return ProtocolType::WEBDAV;
}

void printHelp() {
    std::cout << "Commands:\n"
              << "  connect <protocol> <host> <port> <username> <password> <remote_root>\n"
              << "  save-profile <name> <protocol> <host> <port> <username> <password> <remote_root> <save_password:0|1>\n"
              << "  list-profiles\n"
              << "  connect-profile <name>\n"
              << "  ls [remote_dir]\n"
              << "  upload <local_file> <remote_file>\n"
              << "  download <remote_file> <local_file>\n"
              << "  mkdir <remote_dir>\n"
              << "  rename <old_remote> <new_remote>\n"
              << "  copy <src_remote> <dst_remote>\n"
              << "  move <src_remote> <dst_remote>\n"
              << "  rm <remote_path>\n"
              << "  help\n"
              << "  exit\n";
}
}  // namespace

int main() {
    std::filesystem::create_directories("data");
    Logger logger("data/operation.log");
    CredentialStore credential_store;
    ConnectionStore connection_store("data/connections.db", credential_store);

    std::string load_error;
    std::vector<ConnectionProfile> profiles = connection_store.loadProfiles(load_error);
    if (!load_error.empty()) {
        logger.warn("profile load warning: " + load_error);
    }

    std::cout << "NAS Client MVP (Windows-first, cross-platform architecture)\n";
    printHelp();

    ConnectionManager manager;
    std::string line;
    while (true) {
        std::cout << "nas> ";
        if (!std::getline(std::cin, line)) {
            break;
        }
        std::istringstream in(line);
        std::string cmd;
        in >> cmd;
        if (cmd.empty()) {
            continue;
        }

        if (cmd == "exit") {
            logger.info("session ended");
            break;
        }
        if (cmd == "help") {
            printHelp();
            continue;
        }

        std::string error;
        if (cmd == "save-profile") {
            ConnectionProfile profile {};
            std::string protocol;
            int save_password = 0;
            in >> profile.name >> protocol >> profile.host >> profile.port >> profile.username
               >> profile.password >> profile.remote_root >> save_password;
            profile.protocol = parseProtocol(protocol);
            profile.save_password = (save_password == 1);
            if (profile.name.empty() || profile.host.empty() || profile.port <= 0 || profile.remote_root.empty()) {
                std::cout << "usage: save-profile <name> <protocol> <host> <port> <username> <password> <remote_root> <save_password:0|1>\n";
                continue;
            }

            auto it = std::find_if(profiles.begin(), profiles.end(), [&](const ConnectionProfile& p) {
                return p.name == profile.name;
            });
            if (it != profiles.end()) {
                *it = profile;
            } else {
                profiles.push_back(profile);
            }

            if (connection_store.saveProfiles(profiles, error)) {
                std::cout << "profile saved\n";
                logger.info("saved profile: " + profile.name + ", protocol=" + protocolToString(profile.protocol));
            } else {
                std::cout << "save profile failed: " << error << "\n";
                logger.error("save profile failed: " + error);
            }
            continue;
        }

        if (cmd == "list-profiles") {
            if (profiles.empty()) {
                std::cout << "no saved profiles\n";
                continue;
            }
            for (const auto& p : profiles) {
                std::cout << p.name << " -> " << protocolToString(p.protocol)
                          << "://" << p.host << ":" << p.port
                          << " root=" << p.remote_root
                          << " save_password=" << (p.save_password ? "1" : "0")
                          << "\n";
            }
            continue;
        }

        if (cmd == "connect-profile") {
            std::string profile_name;
            in >> profile_name;
            auto it = std::find_if(profiles.begin(), profiles.end(), [&](const ConnectionProfile& p) {
                return p.name == profile_name;
            });
            if (it == profiles.end()) {
                std::cout << "profile not found: " << profile_name << "\n";
                continue;
            }
            if (manager.connect(*it, error)) {
                std::cout << "connected via " << protocolToString(it->protocol) << "\n";
                logger.info("connected profile: " + profile_name + ", protocol=" + protocolToString(it->protocol));
            } else {
                std::cout << "connect failed: " << error << "\n";
                logger.error("connect failed for profile " + profile_name + ": " + error);
            }
            continue;
        }

        if (cmd == "connect") {
            std::string protocol;
            ConnectionProfile profile {};
            in >> protocol >> profile.host >> profile.port >> profile.username >> profile.password >> profile.remote_root;
            profile.protocol = parseProtocol(protocol);
            profile.name = "runtime";
            if (profile.host.empty() || profile.remote_root.empty() || profile.port <= 0) {
                std::cout << "usage: connect <protocol> <host> <port> <username> <password> <remote_root>\n";
                continue;
            }
            if (manager.connect(profile, error)) {
                std::cout << "connected via " << protocolToString(profile.protocol) << "\n";
                logger.info("connected: protocol=" + protocolToString(profile.protocol) + ", host=" + profile.host);
            } else {
                std::cout << "connect failed: " << error << "\n";
                logger.error("connect failed: " + error);
            }
            continue;
        }

        if (!manager.isConnected()) {
            std::cout << "not connected\n";
            continue;
        }

        if (cmd == "ls") {
            std::string path = "/";
            in >> path;
            auto entries = manager.listDirectory(path, error);
            if (!error.empty()) {
                std::cout << "ls failed: " << error << "\n";
                logger.error("ls failed: " + error);
            } else {
                for (const auto& item : entries) {
                    std::cout << (item.is_directory ? "[DIR]  " : "[FILE] ")
                              << item.path << " (" << item.size << ")\n";
                }
                logger.info("ls success: " + path);
            }
            continue;
        }

        if (cmd == "upload") {
            std::string local_path;
            std::string remote_path;
            in >> local_path >> remote_path;
            if (manager.uploadFile(local_path, remote_path, error)) {
                std::cout << "upload ok\n";
                logger.info("upload success: " + local_path + " -> " + remote_path);
            } else {
                std::cout << "upload failed: " << error << "\n";
                logger.error("upload failed: " + error);
            }
            continue;
        }

        if (cmd == "download") {
            std::string remote_path;
            std::string local_path;
            in >> remote_path >> local_path;
            if (manager.downloadFile(remote_path, local_path, error)) {
                std::cout << "download ok\n";
                logger.info("download success: " + remote_path + " -> " + local_path);
            } else {
                std::cout << "download failed: " << error << "\n";
                logger.error("download failed: " + error);
            }
            continue;
        }

        if (cmd == "mkdir") {
            std::string remote_path;
            in >> remote_path;
            if (manager.createDirectory(remote_path, error)) {
                std::cout << "mkdir ok\n";
                logger.info("mkdir success: " + remote_path);
            } else {
                std::cout << "mkdir failed: " << error << "\n";
                logger.error("mkdir failed: " + error);
            }
            continue;
        }

        if (cmd == "rename") {
            std::string old_path;
            std::string new_path;
            in >> old_path >> new_path;
            if (manager.renamePath(old_path, new_path, error)) {
                std::cout << "rename ok\n";
                logger.info("rename success: " + old_path + " -> " + new_path);
            } else {
                std::cout << "rename failed: " << error << "\n";
                logger.error("rename failed: " + error);
            }
            continue;
        }

        if (cmd == "copy") {
            std::string src_path;
            std::string dst_path;
            in >> src_path >> dst_path;
            if (manager.copyPath(src_path, dst_path, error)) {
                std::cout << "copy ok\n";
                logger.info("copy success: " + src_path + " -> " + dst_path);
            } else {
                std::cout << "copy failed: " << error << "\n";
                logger.error("copy failed: " + error);
            }
            continue;
        }

        if (cmd == "move") {
            std::string src_path;
            std::string dst_path;
            in >> src_path >> dst_path;
            if (manager.movePath(src_path, dst_path, error)) {
                std::cout << "move ok\n";
                logger.info("move success: " + src_path + " -> " + dst_path);
            } else {
                std::cout << "move failed: " << error << "\n";
                logger.error("move failed: " + error);
            }
            continue;
        }

        if (cmd == "rm") {
            std::string remote_path;
            in >> remote_path;
            if (manager.removePath(remote_path, error)) {
                std::cout << "rm ok\n";
                logger.info("remove success: " + remote_path);
            } else {
                std::cout << "rm failed: " << error << "\n";
                logger.error("remove failed: " + error);
            }
            continue;
        }

        std::cout << "unknown command: " << cmd << "\n";
        printHelp();
    }
    return 0;
}
