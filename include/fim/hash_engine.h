#pragma once

#include <string>

namespace fim {

/// Computes content hashes of files.
///
/// Files are streamed through a fixed-size buffer, so memory usage stays
/// constant regardless of file size (lesson learned the hard way: loading a
/// multi-gigabyte file into memory first does not scale).
class HashEngine {
public:
    /// Returns the lowercase hex digest of the file at `path`.
    /// Throws std::runtime_error if the file cannot be opened or read.
    static std::string hashFile(const std::string& path);

    /// Name of the active hashing algorithm, for logs and diagnostics.
    static std::string algorithmName();
};

} // namespace fim
