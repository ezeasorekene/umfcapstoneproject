#pragma once

#include "fim/hash_algorithm.h"

namespace fim {

/// Non-cryptographic placeholder engine (FNV-1a), used ONLY when OpenSSL is
/// not available at configure time so the project still builds and runs.
/// Production builds must use Sha256Engine.
class Fnv1aEngine final : public HashAlgorithm {
public:
    std::string hashFile(const std::string& path) const override;
    std::string name() const override {
        return "FNV-1a (PLACEHOLDER - build with OpenSSL for SHA-256)";
    }
};

} // namespace fim
