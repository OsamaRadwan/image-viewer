#include "recycle.hpp"
#include "file_identity.hpp"
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlguid.h>
#include <knownfolders.h>
#include <wrl/client.h>

namespace iv {
using Microsoft::WRL::ComPtr;

RecycleStatus recyclePhoto(const std::wstring& path, const Image& expected) {
    if (!localPath(path) || !supported(path) || !expected.identified ||
        path.find(L':',2)!=std::wstring::npos) return RecycleStatus::unavailable;
    // FILE_FLAG_OPEN_REPARSE_POINT prevents following a final symlink. The
    // file can still be moved into the Recycle Bin while this handle is open.
    struct Handle {
        HANDLE h;
        ~Handle() { if (h!=INVALID_HANDLE_VALUE) CloseHandle(h); }
    } handle{CreateFileW(ioPath(path).c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_DELETE,
                         nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    BY_HANDLE_FILE_INFORMATION f{};
    if (handle.h==INVALID_HANDLE_VALUE || !GetFileInformationByHandle(handle.h,&f))
        return RecycleStatus::unavailable;
    if ((f.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT |
                               FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_SYSTEM)) ||
        fileIdentity(f)!=expected)
        return RecycleStatus::changed;

    ComPtr<IShellItem> source,parent,bin,recycled;
    ComPtr<ITransferSource> transfer;
    if (FAILED(SHCreateItemFromParsingName(path.c_str(),nullptr,IID_PPV_ARGS(source.GetAddressOf()))) ||
        FAILED(source->GetParent(&parent)) ||
        FAILED(parent->BindToHandler(nullptr,BHID_Transfer,IID_PPV_ARGS(transfer.GetAddressOf()))) ||
        FAILED(SHGetKnownFolderItem(FOLDERID_RecycleBinFolder,KF_FLAG_DEFAULT,nullptr,
                                    IID_PPV_ARGS(bin.GetAddressOf())))) return RecycleStatus::unavailable;
    // RecycleItem is the only operation used here. There is no permanent-delete path.
    HRESULT hr=transfer->RecycleItem(source.Get(),bin.Get(),TSF_DELETE_RECYCLE_IF_POSSIBLE,&recycled);
    if (hr==HRESULT_FROM_WIN32(ERROR_CANCELLED)) return RecycleStatus::canceled;
    if (FAILED(hr) || !recycled) return RecycleStatus::unavailable;
    return RecycleStatus::moved;
}
} // namespace iv
