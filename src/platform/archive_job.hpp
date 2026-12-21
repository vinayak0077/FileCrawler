#pragma once
#include "core/op_job.hpp"

namespace fc::platform {
Result<void> runArchive(const FileOp& op, OpJob& job);
}
