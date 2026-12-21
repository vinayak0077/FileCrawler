#pragma once

#include "core/mft_index.hpp"
#include "core/path.hpp"
#include "core/result.hpp"

namespace fc {

// Binary file: "FCMFT1", drive (u32), record count (u64), then per record
// ref (u64), parentRef (u64), attributes (u32), name length in wchar_t (u32), name chars.
class MftCache {
public:
    static Result<void> save(const MftIndex& index, Path file, const std::atomic_bool* stop = nullptr);
    static Result<MftIndex> load(Path file, const std::atomic_bool* cancel = nullptr);
};

}  // namespace fc
