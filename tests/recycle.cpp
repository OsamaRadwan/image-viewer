// Opt-in: moves a newly created disposable copy to the Windows Recycle Bin.
#include "recycle.hpp"
#include <windows.h>
#include <cstdio>

int wmain() {
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int result=1;
    {
        wchar_t directory[32768]{};
        GetFullPathNameW(L".build\\fixtures\\sequence\\",32768,directory,nullptr);
        auto base=std::wstring(directory);
        auto copy=base+L"Viewer disposable test "+std::to_wstring(GetCurrentProcessId())+L".png";
        if (!CopyFileW((base+L"Photo1.png").c_str(),copy.c_str(),TRUE)) return 2;
        iv::Decoder decoder;
        auto im=decoder.open({copy,640,480});
        if (im.error!=iv::Error::none || !im.identified) return 3;
        im.fileId^=1;
        if (iv::recyclePhoto(copy,im)!=iv::RecycleStatus::changed ||
            GetFileAttributesW(copy.c_str())==INVALID_FILE_ATTRIBUTES) return 4;
        im.fileId^=1;
        auto status=iv::recyclePhoto(copy,im);
        bool moved=GetFileAttributesW(copy.c_str())==INVALID_FILE_ATTRIBUTES;
        printf("Recycle status %d, moved %d, original still present %d\n",int(status),int(moved),
                GetFileAttributesW((base+L"Photo1.png").c_str())!=INVALID_FILE_ATTRIBUTES);
        if (status==iv::RecycleStatus::moved && moved) result=0;
    }
    CoUninitialize();
    return result;
}
