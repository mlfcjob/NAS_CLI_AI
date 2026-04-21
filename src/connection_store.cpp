#include "connection_store.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>

ConnectionStore::ConnectionStore(std::string store_file_path, CredentialStore credential_store)
    : store_file_path_(std::move(store_file_path)), credential_store_(std::move(credential_store)) {}

bool ConnectionStore::saveProfiles(const std::vector<ConnectionProfile>& profiles, std::string& error) const {
    std::filesystem::path p(store_file_path_);
    std::error_code ec;
    std::filesystem::create_directories(p.parent_path(), ec);
    if (ec) {
        error = "failed to create profile store directory";
        return false;
    }

    std::ofstream out(store_file_path_, std::ios::trunc);
    if (!out.is_open()) {
        error = "failed to open profile store file";
        return false;
    }

    for (const auto& profile : profiles) {
        const std::string persisted_password = profile.save_password
            ? credential_store_.encrypt(profile.password)
            : "";
        out << escape(profile.name) << '|'
            << escape(protocolToString(profile.protocol)) << '|'
            << escape(profile.host) << '|'
            << profile.port << '|'
            << escape(profile.username) << '|'
            << escape(persisted_password) << '|'
            << escape(profile.remote_root) << '|'
            << (profile.save_password ? "1" : "0")
            << "\n";
    }
    return true;
}

std::vector<ConnectionProfile> ConnectionStore::loadProfiles(std::string& error) const {
    std::vector<ConnectionProfile> profiles;
    std::ifstream in(store_file_path_);
    if (!in.is_open()) {
        return profiles;
    }

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) {
            continue;
        }
        const auto parts = split(line, '|');
        if (parts.size() != 8) {
            error = "invalid profile line format";
            continue;
        }

        ConnectionProfile profile {};
        profile.name = unescape(parts[0]);
        profile.protocol = parseProtocol(unescape(parts[1]));
        profile.host = unescape(parts[2]);
        profile.port = std::stoi(parts[3]);
        profile.username = unescape(parts[4]);
        const std::string encrypted_password = unescape(parts[5]);
        profile.remote_root = unescape(parts[6]);
        profile.save_password = (parts[7] == "1");
        if (profile.save_password && !encrypted_password.empty()) {
            profile.password = credential_store_.decrypt(encrypted_password);
        }
        profiles.push_back(profile);
    }
    return profiles;
}

std::string ConnectionStore::escape(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (char c : input) {
        if (c == '\\' || c == '|') {
            out.push_back('\\');
        }
        out.push_back(c);
    }
    return out;
}

std::string ConnectionStore::unescape(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    bool escaped = false;
    for (char c : input) {
        if (escaped) {
            out.push_back(c);
            escaped = false;
            continue;
        }
        if (c == '\\') {
            escaped = true;
            continue;
        }
        out.push_back(c);
    }
    return out;
}

std::vector<std::string> ConnectionStore::split(const std::string& line, char delim) {
    std::vector<std::string> parts;
    std::string current;
    bool escaped = false;
    for (char c : line) {
        if (escaped) {
            current.push_back(c);
            escaped = false;
            continue;
        }
        if (c == '\\') {
            escaped = true;
            continue;
        }
        if (c == delim) {
            parts.push_back(current);
            current.clear();
            continue;
        }
        current.push_back(c);
    }
    parts.push_back(current);
    return parts;
}

ProtocolType ConnectionStore::parseProtocol(const std::string& raw) {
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
