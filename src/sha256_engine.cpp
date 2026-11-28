#include "fim/sha256_engine.h"

#ifdef FIM_HAS_OPENSSL

#include <array>
#include <cstdio>
#include <stdexcept>

#include <openssl/evp.h>

namespace fim {

namespace {
constexpr std::size_t kChunkSize = 64 * 1024; // 64 KB streaming buffer
}

std::string Sha256Engine::hashFile(const std::string& path) const {
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) {
        throw std::runtime_error("Cannot open file for hashing: " + path);
    }

    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (!ctx) {
        std::fclose(file);
        throw std::runtime_error("Failed to create OpenSSL digest context");
    }
    EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr);

    std::array<char, kChunkSize> buffer{};
    std::size_t bytesRead = 0;
    while ((bytesRead = std::fread(buffer.data(), 1, buffer.size(), file)) > 0) {
        EVP_DigestUpdate(ctx, buffer.data(), bytesRead);
    }
    const bool readError = std::ferror(file) != 0;
    std::fclose(file);

    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int digestLen = 0;
    EVP_DigestFinal_ex(ctx, digest, &digestLen);
    EVP_MD_CTX_free(ctx);

    if (readError) {
        throw std::runtime_error("Error while reading file: " + path);
    }

    static const char* hexDigits = "0123456789abcdef";
    std::string hex;
    hex.reserve(digestLen * 2);
    for (unsigned int i = 0; i < digestLen; ++i) {
        hex.push_back(hexDigits[digest[i] >> 4]);
        hex.push_back(hexDigits[digest[i] & 0x0F]);
    }
    return hex;
}

} // namespace fim

#endif // FIM_HAS_OPENSSL
