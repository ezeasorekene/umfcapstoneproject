#pragma once

#include <memory>
#include <string>

namespace fim {

/// Abstract interface for file hashing engines (OOP: polymorphism).
///
/// Concrete engines implement the streaming hash computation. Client code
/// (Scanner, UI) works only with this interface, so the algorithm can be
/// swapped without touching callers.
class HashAlgorithm {
public:
    virtual ~HashAlgorithm() = default;

    /// Returns the lowercase hex digest of the file at `path`.
    /// Throws std::runtime_error if the file cannot be opened or read.
    virtual std::string hashFile(const std::string& path) const = 0;

    /// Human-readable name of the algorithm, for logs and diagnostics.
    virtual std::string name() const = 0;
};

/// Returns the best available engine: SHA-256 (OpenSSL) when the library was
/// found at configure time, otherwise the clearly-marked FNV-1a placeholder.
std::unique_ptr<HashAlgorithm> makeDefaultHashEngine();

} // namespace fim
