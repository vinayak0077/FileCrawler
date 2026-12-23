#pragma once
#include <windows.h>
#include <atomic>
#include <thread>
#include <cstdint>
#include "core/path.hpp"

namespace fc::platform {

// The worker owns its result until stop() joins it. Messages never own heap memory.
class FolderSizeJob {
public:
    ~FolderSizeJob() { stop(); }
    void start(Path folder, HWND target, UINT message);
    void stop();
    uint64_t bytes = 0;
    size_t inaccessible = 0, links = 0;
    DWORD error = 0;
private:
    std::thread thread_;
    std::atomic<bool> cancel_{false};
};

} // namespace fc::platform
