#pragma once

#include "core/listing.hpp"
#include "core/result.hpp"

namespace fc::platform {

// Lists the drives for the This PC page. Space is queried once per call; no timers, no COM.
fc::Result<fc::Listing> readThisPc();

} // namespace fc::platform
