#pragma once

#include <string>

class CredentialStore {
public:
    std::string encrypt(const std::string& plain_text) const;
    std::string decrypt(const std::string& cipher_text) const;
};
