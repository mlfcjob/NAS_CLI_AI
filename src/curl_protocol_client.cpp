#include "curl_protocol_client.hpp"

#ifdef HAS_CURL
#include <curl/curl.h>
#endif

#include <cstdio>
#include <filesystem>
#include <functional>
#include <fstream>
#include <sstream>

namespace {
#ifdef HAS_CURL
size_t writeToString(void* ptr, size_t size, size_t nmemb, void* userdata) {
    const size_t total = size * nmemb;
    auto* out = static_cast<std::string*>(userdata);
    out->append(static_cast<const char*>(ptr), total);
    return total;
}

bool runRequest(const std::string& url,
                const ConnectionProfile& profile,
                std::string* response,
                std::string& error,
                const std::function<void(CURL*)>& option_setter = nullptr) {
    CURL* curl = curl_easy_init();
    if (!curl) {
        error = "curl_easy_init failed";
        return false;
    }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_USERNAME, profile.username.c_str());
    curl_easy_setopt(curl, CURLOPT_PASSWORD, profile.password.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeToString);
    if (response != nullptr) {
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, response);
    }
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);

    if (option_setter) {
        option_setter(curl);
    }

    const CURLcode code = curl_easy_perform(curl);
    if (code != CURLE_OK) {
        error = curl_easy_strerror(code);
        curl_easy_cleanup(curl);
        return false;
    }
    curl_easy_cleanup(curl);
    return true;
}
#endif
}  // namespace

CurlProtocolClient::CurlProtocolClient(ProtocolType protocol)
    : protocol_(protocol) {}

bool CurlProtocolClient::connect(const ConnectionProfile& profile, std::string& error) {
#ifndef HAS_CURL
    (void) profile;
    error = "libcurl not found at build time";
    return false;
#else
    profile_ = profile;
    std::string sink;
    if (!runRequest(buildUrl("/"), profile_, &sink, error)) {
        return false;
    }
    connected_ = true;
    return true;
#endif
}

std::string CurlProtocolClient::buildUrl(const std::string& path) const {
    std::string scheme = "webdav";
    if (protocol_ == ProtocolType::SFTP) {
        scheme = "sftp";
    } else if (protocol_ == ProtocolType::SMB) {
        scheme = "smb";
    } else if (protocol_ == ProtocolType::WEBDAV) {
        scheme = (profile_.port == 443) ? "https" : "http";
    }

    std::string normalized = path.empty() ? "/" : path;
    if (normalized.front() != '/') {
        normalized = "/" + normalized;
    }
    return scheme + "://" + profile_.host + ":" + std::to_string(profile_.port) + normalized;
}

std::vector<FileEntry> CurlProtocolClient::listDirectory(const std::string& path, std::string& error) {
    std::vector<FileEntry> items;
    if (!connected_) {
        error = "not connected";
        return items;
    }
#ifndef HAS_CURL
    error = "libcurl not found at build time";
    return items;
#else
    std::string response;
    if (!runRequest(buildUrl(path), profile_, &response, error, [&](CURL* curl) {
            curl_easy_setopt(curl, CURLOPT_DIRLISTONLY, 1L);
        })) {
        return items;
    }

    std::istringstream in(response);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) {
            continue;
        }
        items.push_back(FileEntry {line, false, 0});
    }
    return items;
#endif
}

bool CurlProtocolClient::uploadFile(const std::string& local_path, const std::string& remote_path, std::string& error) {
#ifndef HAS_CURL
    (void) local_path;
    (void) remote_path;
    error = "libcurl not found at build time";
    return false;
#else
    FILE* fp = std::fopen(local_path.c_str(), "rb");
    if (!fp) {
        error = "cannot open local file for upload";
        return false;
    }

    std::error_code ec;
    const auto file_size = std::filesystem::file_size(local_path, ec);
    if (ec) {
        std::fclose(fp);
        error = "cannot stat local file for upload";
        return false;
    }

    std::string sink;
    const bool ok = runRequest(buildUrl(remote_path), profile_, &sink, error, [&](CURL* curl) {
        curl_easy_setopt(curl, CURLOPT_UPLOAD, 1L);
        curl_easy_setopt(curl, CURLOPT_READDATA, fp);
        curl_easy_setopt(curl, CURLOPT_INFILESIZE_LARGE, static_cast<curl_off_t>(file_size));
    });
    std::fclose(fp);
    return ok;
#endif
}

bool CurlProtocolClient::downloadFile(const std::string& remote_path, const std::string& local_path, std::string& error) {
#ifndef HAS_CURL
    (void) remote_path;
    (void) local_path;
    error = "libcurl not found at build time";
    return false;
#else
    std::ofstream out(local_path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        error = "cannot open local file for download";
        return false;
    }
    std::string response;
    if (!runRequest(buildUrl(remote_path), profile_, &response, error)) {
        return false;
    }
    out.write(response.data(), static_cast<std::streamsize>(response.size()));
    return true;
#endif
}

bool CurlProtocolClient::createDirectory(const std::string& remote_path, std::string& error) {
#ifndef HAS_CURL
    (void) remote_path;
    error = "libcurl not found at build time";
    return false;
#else
    if (protocol_ == ProtocolType::WEBDAV) {
        std::string sink;
        return runRequest(buildUrl(remote_path), profile_, &sink, error, [&](CURL* curl) {
            curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "MKCOL");
        });
    }
    error = "mkdir not implemented for this protocol via curl backend";
    return false;
#endif
}

bool CurlProtocolClient::renamePath(const std::string& old_remote_path, const std::string& new_remote_path, std::string& error) {
#ifndef HAS_CURL
    (void) old_remote_path;
    (void) new_remote_path;
    error = "libcurl not found at build time";
    return false;
#else
    if (protocol_ == ProtocolType::WEBDAV) {
        struct curl_slist* headers = nullptr;
        const std::string destination = "Destination: " + buildUrl(new_remote_path);
        headers = curl_slist_append(headers, destination.c_str());

        std::string sink;
        const bool ok = runRequest(buildUrl(old_remote_path), profile_, &sink, error, [&](CURL* curl) {
            curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
            curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "MOVE");
        });
        curl_slist_free_all(headers);
        return ok;
    }
    error = "rename not implemented for this protocol via curl backend";
    return false;
#endif
}

bool CurlProtocolClient::copyPath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) {
#ifndef HAS_CURL
    (void) source_remote_path;
    (void) target_remote_path;
    error = "libcurl not found at build time";
    return false;
#else
    if (protocol_ == ProtocolType::WEBDAV) {
        struct curl_slist* headers = nullptr;
        const std::string destination = "Destination: " + buildUrl(target_remote_path);
        headers = curl_slist_append(headers, destination.c_str());

        std::string sink;
        const bool ok = runRequest(buildUrl(source_remote_path), profile_, &sink, error, [&](CURL* curl) {
            curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
            curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "COPY");
        });
        curl_slist_free_all(headers);
        return ok;
    }
    error = "copy not implemented for this protocol via curl backend";
    return false;
#endif
}

bool CurlProtocolClient::movePath(const std::string& source_remote_path, const std::string& target_remote_path, std::string& error) {
    return renamePath(source_remote_path, target_remote_path, error);
}

bool CurlProtocolClient::removePath(const std::string& remote_path, std::string& error) {
#ifndef HAS_CURL
    (void) remote_path;
    error = "libcurl not found at build time";
    return false;
#else
    std::string sink;
    return runRequest(buildUrl(remote_path), profile_, &sink, error, [&](CURL* curl) {
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "DELETE");
    });
#endif
}
