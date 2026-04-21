#include "credential_store.hpp"

#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <wincrypt.h>
#pragma comment(lib, "Crypt32.lib")
#endif

namespace {
std::string hexEncode(const std::string& input) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    out.reserve(input.size() * 2);
    for (unsigned char c : input) {
        out.push_back(hex[(c >> 4) & 0x0F]);
        out.push_back(hex[c & 0x0F]);
    }
    return out;
}

std::string hexDecode(const std::string& input) {
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') {
            return c - '0';
        }
        if (c >= 'A' && c <= 'F') {
            return c - 'A' + 10;
        }
        if (c >= 'a' && c <= 'f') {
            return c - 'a' + 10;
        }
        return -1;
    };

    if (input.size() % 2 != 0) {
        return {};
    }
    std::string out;
    out.reserve(input.size() / 2);
    for (std::size_t i = 0; i < input.size(); i += 2) {
        const int hi = nibble(input[i]);
        const int lo = nibble(input[i + 1]);
        if (hi < 0 || lo < 0) {
            return {};
        }
        out.push_back(static_cast<char>((hi << 4) | lo));
    }
    return out;
}

std::string xorCipher(const std::string& input) {
    static const std::string key = "nas-client-fallback-key";
    std::string out = input;
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i] = static_cast<char>(out[i] ^ key[i % key.size()]);
    }
    return out;
}
}  // namespace

std::string CredentialStore::encrypt(const std::string& plain_text) const {
#ifdef _WIN32
    DATA_BLOB input {};
    input.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(plain_text.data()));
    input.cbData = static_cast<DWORD>(plain_text.size());

    DATA_BLOB output {};
    if (CryptProtectData(&input, L"NASClientCredential", nullptr, nullptr, nullptr, 0, &output)) {
        std::string encoded(reinterpret_cast<char*>(output.pbData), output.cbData);
        LocalFree(output.pbData);
        return "dpapi:" + hexEncode(encoded);
    }
#endif
    return "xor:" + hexEncode(xorCipher(plain_text));
}

std::string CredentialStore::decrypt(const std::string& cipher_text) const {
    constexpr const char* dpapi_prefix = "dpapi:";
    constexpr const char* xor_prefix = "xor:";
    if (cipher_text.rfind(dpapi_prefix, 0) == 0) {
#ifdef _WIN32
        const std::string payload = hexDecode(cipher_text.substr(6));
        if (payload.empty()) {
            return {};
        }
        DATA_BLOB input {};
        input.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(payload.data()));
        input.cbData = static_cast<DWORD>(payload.size());
        DATA_BLOB output {};
        if (!CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr, 0, &output)) {
            return {};
        }
        std::string plain(reinterpret_cast<char*>(output.pbData), output.cbData);
        LocalFree(output.pbData);
        return plain;
#else
        return {};
#endif
    }

    if (cipher_text.rfind(xor_prefix, 0) == 0) {
        return xorCipher(hexDecode(cipher_text.substr(4)));
    }
    return {};
}
