#include "fim/fnv1a_engine.h"

#include <array>
#include <cstdio>
#include <stdexcept>

namespace fim {

namespace {
constexpr std::size_t kChunkSize = 64 * 1024;
}

std::string Fnv1aEngine::hashFile(const std::string& path) const {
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

} // namespace fim
