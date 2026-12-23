#pragma once

namespace fc::platform {

// Per-user (HKCU) "open folder" handler for Directory and Drive. No admin, nothing under HKLM.
bool isDefaultManager();               // true only if both keys point to this exe
bool setDefaultManager(bool enable);   // false = write failed (a partial write is rolled back)
bool restoreExplorer();                // deletes both keys unconditionally; true if they are gone

}  // namespace fc::platform
