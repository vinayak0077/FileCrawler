#pragma once

#include <windows.h>

#include "core/file_op.hpp"
#include "core/op_job.hpp"

namespace fc::platform {

class FileOps {
public:
    // Blocking. Call from a worker thread. Sets job.result and job.percent.
    static void run(const FileOp& op, OpJob& job, HWND owner);
};

} // namespace fc::platform
