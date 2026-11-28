#include "fim/baseline_store.h"

#ifdef FIM_HAS_SQLITE
#include "fim/sqlite_store.h"
#else
#include "fim/memory_store.h"
#endif

namespace fim {

std::unique_ptr<BaselineStore> makeBaselineStore(const std::string& databasePath) {
#ifdef FIM_HAS_SQLITE
    return std::make_unique<SqliteStore>(databasePath);
#else
    (void)databasePath;
    return std::make_unique<MemoryStore>();
#endif
}

} // namespace fim
