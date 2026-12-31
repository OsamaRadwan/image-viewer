#pragma once
#include <string>

namespace iv {
std::wstring absolutePhotoPath(const std::wstring& name);
bool localPath(const std::wstring& path);
std::wstring filename(const std::wstring& path);
std::wstring folder(const std::wstring& path);

// Use only at the Win32 file I/O boundary. Shell items, CF_HDROP, dialogs and
// the browsing list use ordinary absolute names, even for very long paths.
std::wstring ioPath(const std::wstring& path);
} // namespace iv
