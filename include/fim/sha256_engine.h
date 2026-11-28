#pragma once

#include "fim/hash_algorithm.h"

namespace fim {

/// Production hashing engine: SHA-256 via the OpenSSL EVP interface.
///
/// Files are streamed through a fixed-size buffer, so memory usage stays
/// constant regardless of file size.
class Sha256Engine final : public HashAlgorithm {
public:
    std::string hashFile(const std::string& path) const override;
    std::string name() const override { return "SHA-256 (OpenSSL EVP)"; }
};

} // namespace fim
