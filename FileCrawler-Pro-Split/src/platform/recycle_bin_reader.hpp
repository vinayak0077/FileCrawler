#pragma once

#include "core/listing.hpp"
#include "core/result.hpp"

namespace fc::platform {

// Lists the Recycle Bin through the shell. Initializes COM for the calling thread, so it is safe on the load thread.
fc::Result<fc::Listing> readRecycleBin();

} // namespace fc::platform
