#pragma once
#include "decode.hpp"
#include <windows.h>

namespace iv {
inline FileIdentity fileIdentity(const BY_HANDLE_FILE_INFORMATION& f) {
    return {
        (uint64_t(f.nFileSizeHigh)<<32)|f.nFileSizeLow,
        (uint64_t(f.ftLastWriteTime.dwHighDateTime)<<32)|f.ftLastWriteTime.dwLowDateTime,
        (uint64_t(f.nFileIndexHigh)<<32)|f.nFileIndexLow,
        f.dwVolumeSerialNumber,true
    };
}
} // namespace iv
