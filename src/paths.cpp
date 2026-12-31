#include "paths.hpp"
#include <windows.h>
#include <string_view>

namespace iv {
using std::wstring;
using std::wstring_view;

namespace {
constexpr wstring_view extended=LR"(\\?\)";

bool drivePath(wstring_view path) {
    return path.size()>=3 && ((path[0]>=L'A' && path[0]<=L'Z') ||
                              (path[0]>=L'a' && path[0]<=L'z')) &&
           path[1]==L':' && (path[2]==L'\\' || path[2]==L'/');
}

// Only remove a drive prefix. In particular, never turn an extended UNC or
// device name into a path relative to the current directory.
wstring_view driveName(wstring_view path) {
    if (path.starts_with(extended) && drivePath(path.substr(extended.size())))
        path.remove_prefix(extended.size());
    return path;
}
}

bool localPath(const wstring& path) {
    auto name=driveName(path);
    if (!drivePath(name)) return false;
    wchar_t root[]{name[0],L':',L'\\',0};
    return GetDriveTypeW(root)!=DRIVE_REMOTE;
}

wstring filename(const wstring& path) { return path.substr(path.find_last_of(L"\\/")+1); }
wstring folder(const wstring& path) { return path.substr(0,path.find_last_of(L"\\/")+1); }

wstring ioPath(const wstring& path) {
    if (path.size()<MAX_PATH || !drivePath(path)) return path;
    wstring native(extended);
    native+=path;
    // Extended names bypass Win32's normal slash conversion.
    for (auto& c:native) if (c==L'/') c=L'\\';
    return native;
}

wstring absolutePhotoPath(const wstring& name) {
    // Resolve relative components before applying extended-length syntax.
    DWORD n=GetFullPathNameW(name.c_str(),0,nullptr,nullptr);
    if (!n || n>32768) return name;
    wstring path(n,L'\0');
    DWORD got=GetFullPathNameW(name.c_str(),n,path.data(),nullptr);
    if (!got || got>=n) return name;
    path.resize(got);
    if (driveName(path).size()!=path.size()) path.erase(0,extended.size());

    // Explorer can supply an 8.3 alias for a long selection. FindFirstFileEx
    // lists long names, so match the selection to that same name before scan.
    if (path.find(L'~')!=wstring::npos && localPath(path)) {
        auto native=ioPath(path);
        DWORD size=GetLongPathNameW(native.c_str(),nullptr,0);
        if (size && size<=32768) {
            wstring expanded(size,L'\0');
            DWORD count=GetLongPathNameW(native.c_str(),expanded.data(),size);
            if (count && count<size) {
                expanded.resize(count);
                return wstring(driveName(expanded));
            }
        }
    }
    return path;
}
} // namespace iv
