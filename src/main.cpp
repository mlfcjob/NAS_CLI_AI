#include <iostream>
#include <sstream>
#include <string>

#include "connection_manager.hpp"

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
            break;
        }
        if (cmd == "help") {
            printHelp();
            continue;
        }

        std::string error;
        if (cmd == "connect") {
            std::string protocol;
            ConnectionProfile profile {};
            in >> protocol >> profile.host >> profile.port >> profile.username >> profile.password >> profile.remote_root;
            profile.protocol = parseProtocol(protocol);
            profile.name = "default";
            if (profile.host.empty() || profile.remote_root.empty() || profile.port <= 0) {
                std::cout << "usage: connect <protocol> <host> <port> <username> <password> <remote_root>\n";
                continue;
            }
            if (manager.connect(profile, error)) {
                std::cout << "connected via " << protocolToString(profile.protocol) << "\n";
            } else {
                std::cout << "connect failed: " << error << "\n";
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
            } else {
                for (const auto& item : entries) {
                    std::cout << (item.is_directory ? "[DIR]  " : "[FILE] ")
                              << item.path << " (" << item.size << ")\n";
                }
            }
            continue;
        }

        if (cmd == "upload") {
            std::string local_path;
            std::string remote_path;
            in >> local_path >> remote_path;
            if (manager.uploadFile(local_path, remote_path, error)) {
                std::cout << "upload ok\n";
            } else {
                std::cout << "upload failed: " << error << "\n";
            }
            continue;
        }

        if (cmd == "download") {
            std::string remote_path;
            std::string local_path;
            in >> remote_path >> local_path;
            if (manager.downloadFile(remote_path, local_path, error)) {
                std::cout << "download ok\n";
            } else {
                std::cout << "download failed: " << error << "\n";
            }
            continue;
        }

        if (cmd == "mkdir") {
            std::string remote_path;
            in >> remote_path;
            if (manager.createDirectory(remote_path, error)) {
                std::cout << "mkdir ok\n";
            } else {
                std::cout << "mkdir failed: " << error << "\n";
            }
            continue;
        }

        if (cmd == "rename") {
            std::string old_path;
            std::string new_path;
            in >> old_path >> new_path;
            if (manager.renamePath(old_path, new_path, error)) {
                std::cout << "rename ok\n";
            } else {
                std::cout << "rename failed: " << error << "\n";
            }
            continue;
        }

        if (cmd == "copy") {
            std::string src_path;
            std::string dst_path;
            in >> src_path >> dst_path;
            if (manager.copyPath(src_path, dst_path, error)) {
                std::cout << "copy ok\n";
            } else {
                std::cout << "copy failed: " << error << "\n";
            }
            continue;
        }

        if (cmd == "move") {
            std::string src_path;
            std::string dst_path;
            in >> src_path >> dst_path;
            if (manager.movePath(src_path, dst_path, error)) {
                std::cout << "move ok\n";
            } else {
                std::cout << "move failed: " << error << "\n";
            }
            continue;
        }

        if (cmd == "rm") {
            std::string remote_path;
            in >> remote_path;
            if (manager.removePath(remote_path, error)) {
                std::cout << "rm ok\n";
            } else {
                std::cout << "rm failed: " << error << "\n";
            }
            continue;
        }

        std::cout << "unknown command: " << cmd << "\n";
        printHelp();
    }
    return 0;
}
