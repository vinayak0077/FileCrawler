#pragma once

#include <string>

namespace fc {

using Path = std::wstring;

// The Recycle Bin has no file-system path; this sentinel stands in for it in tabs, history and the address bar.
inline constexpr wchar_t kRecycleBinPath[] = L"shell:RecycleBinFolder";

// Same idea for the This PC page (the drive list).
inline constexpr wchar_t kThisPcPath[] = L"shell:MyComputerFolder";

inline bool isRecycleBin(const Path& path)
{
    return path == kRecycleBinPath;
}

inline bool isThisPc(const Path& path)
{
    return path == kThisPcPath;
}

} // namespace fc
