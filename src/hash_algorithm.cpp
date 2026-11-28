#include "fim/hash_algorithm.h"

#ifdef FIM_HAS_OPENSSL
#include "fim/sha256_engine.h"
#else
#include "fim/fnv1a_engine.h"
#endif

namespace fim {

std::unique_ptr<HashAlgorithm> makeDefaultHashEngine() {
#ifdef FIM_HAS_OPENSSL
    return std::make_unique<Sha256Engine>();
#else
    return std::make_unique<Fnv1aEngine>();
#endif
}

} // namespace fim
