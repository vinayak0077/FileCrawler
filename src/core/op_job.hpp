#pragma once

#include <atomic>
#include <cstdint>

#include "core/result.hpp"

namespace fc {

// A running FileOp. The worker writes percent and result; the UI sets cancel.
// Read result only after the job has reported WM_FC_JOB_DONE.
struct OpJob {
    std::atomic<bool> cancel{false};
    std::atomic<uint32_t> percent{0};
    Result<void> result = Ok();
};

} // namespace fc
