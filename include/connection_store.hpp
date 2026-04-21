#pragma once

#include <string>
#include <vector>

#include "credential_store.hpp"
#include "types.hpp"

class ConnectionStore {
public:
    ConnectionStore(std::string store_file_path, CredentialStore credential_store);

    bool saveProfiles(const std::vector<ConnectionProfile>& profiles, std::string& error) const;
    std::vector<ConnectionProfile> loadProfiles(std::string& error) const;

private:
    static std::string escape(const std::string& input);
    static std::string unescape(const std::string& input);
    static std::vector<std::string> split(const std::string& line, char delim);
    static ProtocolType parseProtocol(const std::string& raw);

    std::string store_file_path_;
    CredentialStore credential_store_;
};
