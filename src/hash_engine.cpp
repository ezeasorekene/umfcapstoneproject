#include "fim/hash_engine.h"

#include <cstdio>
#include <array>
#include <stdexcept>

#ifdef FIM_HAS_OPENSSL
#include <openssl/evp.h>
#endif

namespace fim {

namespace {
constexpr std::size_t kChunkSize = 64 * 1024; // 64 KB streaming buffer
}

#ifdef FIM_HAS_OPENSSL

std::string HashEngine::hashFile(const std::string& path) {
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

std::string HashEngine::algorithmName() {
    return "SHA-256 (OpenSSL EVP)";
}

#else // !FIM_HAS_OPENSSL — placeholder so the skeleton builds anywhere

// NOTE: FNV-1a is a non-cryptographic placeholder used ONLY when OpenSSL is
// not available at configure time. Production builds must link OpenSSL so
// that real SHA-256 is used (see CMakeLists.txt and the SRS).
std::string HashEngine::hashFile(const std::string& path) {
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) {
        throw std::runtime_error("Cannot open file for hashing: " + path);
    }

    std::uint64_t hash = 14695981039346656037ULL; // FNV offset basis
    std::array<char, kChunkSize> buffer{};
    std::size_t bytesRead = 0;
    while ((bytesRead = std::fread(buffer.data(), 1, buffer.size(), file)) > 0) {
        for (std::size_t i = 0; i < bytesRead; ++i) {
            hash ^= static_cast<unsigned char>(buffer[i]);
            hash *= 1099511628211ULL; // FNV prime
        }
    }
    const bool readError = std::ferror(file) != 0;
    std::fclose(file);
    if (readError) {
        throw std::runtime_error("Error while reading file: " + path);
    }

    static const char* hexDigits = "0123456789abcdef";
    std::string hex(16, '0');
    for (int i = 15; i >= 0; --i) {
        hex[i] = hexDigits[hash & 0x0F];
        hash >>= 4;
    }
    return hex;
}

std::string HashEngine::algorithmName() {
    return "FNV-1a (PLACEHOLDER - build with OpenSSL for SHA-256)";
}

#endif // FIM_HAS_OPENSSL

} // namespace fim
