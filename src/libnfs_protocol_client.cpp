#include "libnfs_protocol_client.hpp"

#ifdef HAS_LIBNFS

#include <fcntl.h>
#include <fstream>
#include <vector>

#include <nfsc/libnfs.h>

#ifndef NF3DIR
#define NF3DIR 2
#endif

namespace {

std::string nfsError(struct nfs_context* ctx, const char* what) {
    if (ctx == nullptr) {
        return std::string(what) + ": null nfs context";
    }
    const char* e = nfs_get_error(ctx);
    if (e == nullptr || e[0] == '\0') {
        return std::string(what) + " failed";
    }
    return std::string(what) + ": " + e;
}

std::string normalizeNfsExport(const std::string& remote_root) {
    std::string e = remote_root;
    while (!e.empty() && (e.front() == ' ' || e.front() == '\t')) {
        e.erase(e.begin());
    }
    while (!e.empty() && (e.back() == ' ' || e.back() == '\t')) {
        e.pop_back();
    }
    if (e.empty()) {
        return "/";
    }
    if (e.front() != '/') {
        e.insert(e.begin(), '/');
    }
    return e;
}

std::string userPathToNfs(const std::string& path) {
    if (path.empty() || path == "/") {
        return "/";
    }
    if (path.front() != '/') {
        return "/" + path;
    }
    return path;
}

}  // namespace

LibnfsProtocolClient::~LibnfsProtocolClient() {
    disconnect();
}

void LibnfsProtocolClient::disconnect() {
    if (ctx_ != nullptr) {
        nfs_umount(ctx_);
        nfs_destroy_context(ctx_);
        ctx_ = nullptr;
    }
    connected_ = false;
}

bool LibnfsProtocolClient::connect(const ConnectionProfile& profile, std::string& error) {
    disconnect();
    profile_ = profile;

    ctx_ = nfs_init_context();
    if (ctx_ == nullptr) {
        error = "nfs_init_context failed";
        return false;
    }

    const std::string export_path = normalizeNfsExport(profile.remote_root);
    const int rc = nfs_mount(ctx_, profile.host.c_str(), export_path.c_str());
    if (rc != 0) {
        error = nfsError(ctx_, "nfs_mount");
        nfs_destroy_context(ctx_);
        ctx_ = nullptr;
        return false;
    }

    connected_ = true;
    return true;
}

std::vector<FileEntry> LibnfsProtocolClient::listDirectory(const std::string& path, std::string& error) {
    std::vector<FileEntry> out;
    if (!connected_ || ctx_ == nullptr) {
        error = "not connected";
        return out;
    }

    const std::string dir = userPathToNfs(path);
    struct nfsdir* nfsdir = nullptr;
    if (nfs_opendir(ctx_, dir.c_str(), &nfsdir) != 0) {
        error = nfsError(ctx_, "nfs_opendir");
        return out;
    }

    struct nfsdirent* dent = nullptr;
    while ((dent = nfs_readdir(ctx_, nfsdir)) != nullptr) {
        if (dent->name == nullptr) {
            continue;
        }
        const std::string name(dent->name);
        if (name == "." || name == "..") {
            continue;
        }
        FileEntry fe {};
        fe.path = name;
        fe.is_directory = (dent->type == NF3DIR);
        fe.size = fe.is_directory ? 0 : static_cast<std::uintmax_t>(dent->size);
        out.push_back(fe);
    }
    nfs_closedir(ctx_, nfsdir);
    return out;
}

bool LibnfsProtocolClient::uploadFile(const std::string& local_path, const std::string& remote_path, std::string& error) {
    if (!connected_ || ctx_ == nullptr) {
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

    const std::string rpath = userPathToNfs(remote_path);
    struct nfsfh* fh = nullptr;
    const int flags = O_WRONLY | O_CREAT | O_TRUNC;
    if (nfs_open2(ctx_, rpath.c_str(), flags, 0644, &fh) != 0) {
        error = nfsError(ctx_, "nfs_open2");
        return false;
    }

    std::vector<char> buf(64 * 1024);
    while (in) {
        in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
        const auto got = in.gcount();
        if (got <= 0) {
            break;
        }
        const int w = nfs_write(ctx_, fh, static_cast<uint64_t>(got), buf.data());
        if (w < 0 || static_cast<std::streamsize>(w) != got) {
            error = nfsError(ctx_, "nfs_write");
            nfs_close(ctx_, fh);
            return false;
        }
    }

    if (nfs_close(ctx_, fh) != 0) {
        error = nfsError(ctx_, "nfs_close");
        return false;
    }
    return true;
}

bool LibnfsProtocolClient::downloadFile(const std::string& remote_path, const std::string& local_path, std::string& error) {
    if (!connected_ || ctx_ == nullptr) {
        error = "not connected";
        return false;
    }

    const std::string rpath = userPathToNfs(remote_path);
    struct nfsfh* fh = nullptr;
    if (nfs_open(ctx_, rpath.c_str(), O_RDONLY, &fh) != 0) {
        error = nfsError(ctx_, "nfs_open");
        return false;
    }

    std::ofstream out(local_path, std::ios::binary | std::ios::trunc);
    if (!out) {
        error = "cannot open local file for write";
        nfs_close(ctx_, fh);
        return false;
    }

    std::vector<char> buf(64 * 1024);
    for (;;) {
        const int n = nfs_read(ctx_, fh, buf.size(), buf.data());
        if (n < 0) {
            error = nfsError(ctx_, "nfs_read");
            nfs_close(ctx_, fh);
            return false;
        }
        if (n == 0) {
            break;
        }
        out.write(buf.data(), n);
        if (!out) {
            error = "local write failed";
            nfs_close(ctx_, fh);
            return false;
        }
    }

    if (nfs_close(ctx_, fh) != 0) {
        error = nfsError(ctx_, "nfs_close");
        return false;
    }
    return true;
}

bool LibnfsProtocolClient::createDirectory(const std::string& remote_path, std::string& error) {
    if (!connected_ || ctx_ == nullptr) {
        error = "not connected";
        return false;
    }
    if (nfs_mkdir(ctx_, userPathToNfs(remote_path).c_str()) != 0) {
        error = nfsError(ctx_, "nfs_mkdir");
        return false;
    }
    return true;
}

bool LibnfsProtocolClient::renamePath(const std::string& old_remote_path, const std::string& new_remote_path, std::string& error) {
    if (!connected_ || ctx_ == nullptr) {
        error = "not connected";
        return false;
    }
    if (nfs_rename(ctx_, userPathToNfs(old_remote_path).c_str(), userPathToNfs(new_remote_path).c_str()) != 0) {
        error = nfsError(ctx_, "nfs_rename");
        return false;
    }
    return true;
}

bool LibnfsProtocolClient::copyPath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) {
    (void) source_remote_path;
    (void) target_remote_path;
    error = "NFS server-side copy is not implemented";
    return false;
}

bool LibnfsProtocolClient::movePath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) {
    return renamePath(source_remote_path, target_remote_path, error);
}

bool LibnfsProtocolClient::removePath(const std::string& remote_path, std::string& error) {
    if (!connected_ || ctx_ == nullptr) {
        error = "not connected";
        return false;
    }
    const std::string p = userPathToNfs(remote_path);
    if (nfs_unlink(ctx_, p.c_str()) == 0) {
        return true;
    }
    if (nfs_rmdir(ctx_, p.c_str()) == 0) {
        return true;
    }
    error = nfsError(ctx_, "nfs_unlink/nfs_rmdir");
    return false;
}

#else

LibnfsProtocolClient::~LibnfsProtocolClient() = default;

void LibnfsProtocolClient::disconnect() {}

bool LibnfsProtocolClient::connect(const ConnectionProfile& profile, std::string& error) {
    (void) profile;
    error = "libnfs not found at build time";
    return false;
}

std::vector<FileEntry> LibnfsProtocolClient::listDirectory(const std::string& path, std::string& error) {
    (void) path;
    error = "libnfs not found at build time";
    return {};
}

bool LibnfsProtocolClient::uploadFile(const std::string& local_path, const std::string& remote_path, std::string& error) {
    (void) local_path;
    (void) remote_path;
    error = "libnfs not found at build time";
    return false;
}

bool LibnfsProtocolClient::downloadFile(const std::string& remote_path, const std::string& local_path, std::string& error) {
    (void) remote_path;
    (void) local_path;
    error = "libnfs not found at build time";
    return false;
}

bool LibnfsProtocolClient::createDirectory(const std::string& remote_path, std::string& error) {
    (void) remote_path;
    error = "libnfs not found at build time";
    return false;
}

bool LibnfsProtocolClient::renamePath(const std::string& old_remote_path, const std::string& new_remote_path, std::string& error) {
    (void) old_remote_path;
    (void) new_remote_path;
    error = "libnfs not found at build time";
    return false;
}

bool LibnfsProtocolClient::copyPath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) {
    (void) source_remote_path;
    (void) target_remote_path;
    error = "libnfs not found at build time";
    return false;
}

bool LibnfsProtocolClient::movePath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) {
    (void) source_remote_path;
    (void) target_remote_path;
    error = "libnfs not found at build time";
    return false;
}

bool LibnfsProtocolClient::removePath(const std::string& remote_path, std::string& error) {
    (void) remote_path;
    error = "libnfs not found at build time";
    return false;
}

#endif
