#include "libsmb2_protocol_client.hpp"

#ifdef HAS_LIBDSM

#include <algorithm>
#include <cctype>
#include <fstream>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

extern "C" {
#include <bdsm/smb_defs.h>
#include <bdsm/smb_dir.h>
#include <bdsm/smb_file.h>
#include <bdsm/smb_session.h>
#include <bdsm/smb_share.h>
#include <bdsm/smb_stat.h>
}

namespace {

bool ensureWinsock() {
#ifdef _WIN32
    static bool done = false;
    if (done) {
        return true;
    }
    WSADATA wsaData {};
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        return false;
    }
    done = true;
    return true;
#else
    return true;
#endif
}

std::string trim(std::string s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
        s.erase(s.begin());
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
        s.pop_back();
    }
    return s;
}

void parseShareAndPrefix(const std::string& remote_root, std::string& share, std::string& prefix_smb) {
    std::string s = trim(remote_root);
    while (!s.empty() && (s.front() == '/' || s.front() == '\\')) {
        s.erase(s.begin());
    }
    if (s.empty()) {
        share.clear();
        prefix_smb.clear();
        return;
    }
    const auto slash = s.find_first_of("/\\");
    if (slash == std::string::npos) {
        share = s;
        prefix_smb.clear();
        return;
    }
    share = s.substr(0, slash);
    std::string rest = s.substr(slash + 1);
    std::replace(rest.begin(), rest.end(), '/', '\\');
    while (!rest.empty() && rest.front() == '\\') {
        rest.erase(rest.begin());
    }
    prefix_smb = rest.empty() ? std::string() : (std::string("\\") + rest);
}

std::string netbiosNameFromHost(const std::string& host) {
    const auto dot = host.find('.');
    std::string name = (dot == std::string::npos) ? host : host.substr(0, dot);
    if (name.size() > 15) {
        name.resize(15);
    }
    return name;
}

uint32_t resolveHostIpv4(const std::string& host, std::string& error) {
#ifdef _WIN32
    addrinfo hints {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* res = nullptr;
    const int code = getaddrinfo(host.c_str(), nullptr, &hints, &res);
    if (code != 0 || res == nullptr || res->ai_addr == nullptr) {
        error = "DNS/address resolution failed for host";
        if (res) {
            freeaddrinfo(res);
        }
        return 0;
    }
    const auto* sin = reinterpret_cast<sockaddr_in*>(res->ai_addr);
    const uint32_t ip = sin->sin_addr.s_addr;
    freeaddrinfo(res);
    return ip;
#else
    (void) host;
    error = "SMB host resolution on this platform is not implemented";
    return 0;
#endif
}

void splitDomainUser(const std::string& username, std::string& domain, std::string& login) {
    const auto pos = username.find('\\');
    if (pos != std::string::npos && pos + 1 < username.size()) {
        domain = username.substr(0, pos);
        login = username.substr(pos + 1);
        return;
    }
    domain.clear();
    login = username;
}

std::string dsmError(int code, smb_session* s) {
    if (code == DSM_ERROR_NT && s != nullptr) {
        return "NT status 0x" + std::to_string(smb_session_get_nt_status(s));
    }
    return "dsm error code " + std::to_string(code);
}

}  // namespace

Libsmb2ProtocolClient::~Libsmb2ProtocolClient() {
    disconnect();
}

void Libsmb2ProtocolClient::disconnect() {
    if (session_ != nullptr) {
        smb_session_destroy(session_);
        session_ = nullptr;
    }
    tid_ = 0;
    share_path_prefix_.clear();
    connected_ = false;
}

std::string Libsmb2ProtocolClient::userPathToSmbRelative(const std::string& path) {
    if (path.empty() || path == "/") {
        return {};
    }
    std::string p = path;
    if (p.front() == '/') {
        p.erase(p.begin());
    }
    std::replace(p.begin(), p.end(), '/', '\\');
    return std::string("\\") + p;
}

std::string Libsmb2ProtocolClient::fullSmbPath(const std::string& remote_path) const {
    return share_path_prefix_ + userPathToSmbRelative(remote_path);
}

std::string Libsmb2ProtocolClient::findPatternForList(const std::string& remote_dir) const {
    const std::string rel = userPathToSmbRelative(remote_dir);
    return share_path_prefix_ + rel + "\\*";
}

bool Libsmb2ProtocolClient::connect(const ConnectionProfile& profile, std::string& error) {
    disconnect();
    profile_ = profile;

    if (!ensureWinsock()) {
        error = "WSAStartup failed";
        return false;
    }

    std::string share;
    parseShareAndPrefix(profile.remote_root, share, share_path_prefix_);
    if (share.empty()) {
        error = "SMB remote_root must start with share name, e.g. \"homes\" or \"public/documents\"";
        return false;
    }

    const uint32_t ip = resolveHostIpv4(profile.host, error);
    if (ip == 0) {
        return false;
    }

    session_ = smb_session_new();
    if (session_ == nullptr) {
        error = "smb_session_new failed";
        return false;
    }

    std::string domain;
    std::string login;
    splitDomainUser(profile.username, domain, login);
    smb_session_set_creds(session_, domain.empty() ? nullptr : domain.c_str(), login.c_str(),
                          profile.password.empty() ? nullptr : profile.password.c_str());

    const std::string nb_name = netbiosNameFromHost(profile.host);
    int rc = smb_session_connect(session_, nb_name.c_str(), ip, SMB_TRANSPORT_TCP);
    if (rc != DSM_SUCCESS) {
        error = "smb_session_connect failed: " + dsmError(rc, session_);
        disconnect();
        return false;
    }

    rc = smb_session_login(session_);
    if (rc != DSM_SUCCESS) {
        error = "smb_session_login failed: " + dsmError(rc, session_);
        disconnect();
        return false;
    }

    rc = smb_tree_connect(session_, share.c_str(), &tid_);
    if (rc != DSM_SUCCESS) {
        error = "smb_tree_connect failed for share \"" + share + "\": " + dsmError(rc, session_);
        disconnect();
        return false;
    }

    connected_ = true;
    return true;
}

std::vector<FileEntry> Libsmb2ProtocolClient::listDirectory(const std::string& path, std::string& error) {
    std::vector<FileEntry> out;
    if (!connected_ || session_ == nullptr) {
        error = "not connected";
        return out;
    }

    const std::string pattern = findPatternForList(path);
    smb_stat_list list = smb_find(session_, tid_, pattern.c_str());
    if (list == nullptr) {
        error = "smb_find failed";
        return out;
    }

    const size_t n = smb_stat_list_count(list);
    for (size_t i = 0; i < n; ++i) {
        smb_stat st = smb_stat_list_at(list, i);
        if (st == nullptr) {
            continue;
        }
        const char* name = smb_stat_name(st);
        if (name == nullptr) {
            continue;
        }
        const std::string entry_name(name);
        if (entry_name == "." || entry_name == "..") {
            continue;
        }
        FileEntry fe {};
        fe.path = entry_name;
        fe.is_directory = smb_stat_get(st, SMB_STAT_ISDIR) != 0;
        fe.size = fe.is_directory ? 0 : static_cast<std::uintmax_t>(smb_stat_get(st, SMB_STAT_SIZE));
        out.push_back(fe);
    }
    smb_stat_list_destroy(list);
    return out;
}

bool Libsmb2ProtocolClient::uploadFile(const std::string& local_path, const std::string& remote_path, std::string& error) {
    if (!connected_ || session_ == nullptr) {
        error = "not connected";
        return false;
    }
    if (remote_path.empty()) {
        error = "remote_path is empty";
        return false;
    }

    std::ifstream in(local_path, std::ios::binary);
    if (!in) {
        error = "cannot open local file for read";
        return false;
    }

    const std::string smb_path = fullSmbPath(remote_path);
    smb_fd fd = 0;
    int rc = smb_fopen(session_, tid_, smb_path.c_str(), SMB_MOD_RW, &fd);
    if (rc != DSM_SUCCESS) {
        error = "smb_fopen (write) failed: " + dsmError(rc, session_);
        return false;
    }

    std::vector<char> buf(64 * 1024);
    while (in) {
        in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
        const auto got = in.gcount();
        if (got <= 0) {
            break;
        }
        ssize_t w = smb_fwrite(session_, fd, buf.data(), static_cast<size_t>(got));
        if (w < 0 || static_cast<size_t>(w) != static_cast<size_t>(got)) {
            error = "smb_fwrite failed";
            smb_fclose(session_, fd);
            return false;
        }
    }

    smb_fclose(session_, fd);
    return true;
}

bool Libsmb2ProtocolClient::downloadFile(const std::string& remote_path, const std::string& local_path, std::string& error) {
    if (!connected_ || session_ == nullptr) {
        error = "not connected";
        return false;
    }

    const std::string smb_path = fullSmbPath(remote_path);
    smb_fd fd = 0;
    int rc = smb_fopen(session_, tid_, smb_path.c_str(), SMB_MOD_RO, &fd);
    if (rc != DSM_SUCCESS) {
        error = "smb_fopen (read) failed: " + dsmError(rc, session_);
        return false;
    }

    std::ofstream out(local_path, std::ios::binary | std::ios::trunc);
    if (!out) {
        error = "cannot open local file for write";
        smb_fclose(session_, fd);
        return false;
    }

    std::vector<char> buf(64 * 1024);
    for (;;) {
        const ssize_t n = smb_fread(session_, fd, buf.data(), buf.size());
        if (n < 0) {
            error = "smb_fread failed";
            smb_fclose(session_, fd);
            return false;
        }
        if (n == 0) {
            break;
        }
        out.write(buf.data(), n);
        if (!out) {
            error = "local write failed";
            smb_fclose(session_, fd);
            return false;
        }
    }

    smb_fclose(session_, fd);
    return true;
}

bool Libsmb2ProtocolClient::createDirectory(const std::string& remote_path, std::string& error) {
    if (!connected_ || session_ == nullptr) {
        error = "not connected";
        return false;
    }
    const std::string smb_path = fullSmbPath(remote_path);
    const int rc = smb_directory_create(session_, tid_, smb_path.c_str());
    if (rc != DSM_SUCCESS) {
        error = "smb_directory_create failed: " + dsmError(rc, session_);
        return false;
    }
    return true;
}

bool Libsmb2ProtocolClient::renamePath(const std::string& old_remote_path, const std::string& new_remote_path, std::string& error) {
    if (!connected_ || session_ == nullptr) {
        error = "not connected";
        return false;
    }
    const int rc = smb_file_mv(session_, tid_, fullSmbPath(old_remote_path).c_str(), fullSmbPath(new_remote_path).c_str());
    if (rc != 0) {
        error = "smb_file_mv failed";
        return false;
    }
    return true;
}

bool Libsmb2ProtocolClient::copyPath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) {
    (void) source_remote_path;
    (void) target_remote_path;
    error = "SMB server-side copy is not implemented; use upload after local download";
    return false;
}

bool Libsmb2ProtocolClient::movePath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) {
    return renamePath(source_remote_path, target_remote_path, error);
}

bool Libsmb2ProtocolClient::removePath(const std::string& remote_path, std::string& error) {
    if (!connected_ || session_ == nullptr) {
        error = "not connected";
        return false;
    }
    const std::string smb_path = fullSmbPath(remote_path);
    if (smb_file_rm(session_, tid_, smb_path.c_str()) == 0) {
        return true;
    }
    if (smb_directory_rm(session_, tid_, smb_path.c_str()) == 0) {
        return true;
    }
    error = "smb remove failed (file_rm and directory_rm)";
    return false;
}

#else

Libsmb2ProtocolClient::~Libsmb2ProtocolClient() = default;

void Libsmb2ProtocolClient::disconnect() {}

bool Libsmb2ProtocolClient::connect(const ConnectionProfile& profile, std::string& error) {
    (void) profile;
    error = "libdsm not found at build time";
    return false;
}

std::vector<FileEntry> Libsmb2ProtocolClient::listDirectory(const std::string& path, std::string& error) {
    (void) path;
    error = "libdsm not found at build time";
    return {};
}

bool Libsmb2ProtocolClient::uploadFile(const std::string& local_path, const std::string& remote_path, std::string& error) {
    (void) local_path;
    (void) remote_path;
    error = "libdsm not found at build time";
    return false;
}

bool Libsmb2ProtocolClient::downloadFile(const std::string& remote_path, const std::string& local_path, std::string& error) {
    (void) remote_path;
    (void) local_path;
    error = "libdsm not found at build time";
    return false;
}

bool Libsmb2ProtocolClient::createDirectory(const std::string& remote_path, std::string& error) {
    (void) remote_path;
    error = "libdsm not found at build time";
    return false;
}

bool Libsmb2ProtocolClient::renamePath(const std::string& old_remote_path, const std::string& new_remote_path, std::string& error) {
    (void) old_remote_path;
    (void) new_remote_path;
    error = "libdsm not found at build time";
    return false;
}

bool Libsmb2ProtocolClient::copyPath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) {
    (void) source_remote_path;
    (void) target_remote_path;
    error = "libdsm not found at build time";
    return false;
}

bool Libsmb2ProtocolClient::movePath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) {
    (void) source_remote_path;
    (void) target_remote_path;
    error = "libdsm not found at build time";
    return false;
}

bool Libsmb2ProtocolClient::removePath(const std::string& remote_path, std::string& error) {
    (void) remote_path;
    error = "libdsm not found at build time";
    return false;
}

#endif
