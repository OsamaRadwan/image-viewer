#include "workers.hpp"
#include <shlwapi.h>

namespace iv {
using std::wstring;

Listing scan(const wstring& path, const std::atomic<uint64_t>& current, uint64_t ticket) {
    Listing list;
    if (!localPath(path)) return list;
    auto selected=filename(path);
    auto wildcard=ioPath(folder(path)+L"*");
    WIN32_FIND_DATAW data{};
    struct Search {
        HANDLE value;
        ~Search() { if (value!=INVALID_HANDLE_VALUE) FindClose(value); }
    } find{FindFirstFileExW(wildcard.c_str(),FindExInfoBasic,&data,FindExSearchNameMatch,
                            nullptr,FIND_FIRST_EX_LARGE_FETCH)};
    auto& names=list.names;
    bool found=false;
    if (find.value!=INVALID_HANDLE_VALUE) {
        do {
            if (ticket!=current) return {};
            if (data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) continue;
            if (supported(data.cFileName)) {
                names.emplace_back(data.cFileName);
                if (!_wcsicmp(data.cFileName,selected.c_str())) found=true;
            }
        } while (FindNextFileW(find.value,&data));
    }
    // Keep a missing or damaged selection in sequence, with navigation on both sides.
    if (!found) names.push_back(selected);
    struct Canceled {};
    try {
        std::sort(names.begin(),names.end(),[&](const wstring& a,const wstring& b){
            if (ticket!=current) throw Canceled{};
            int result=StrCmpLogicalW(a.c_str(),b.c_str());
            return result ? result<0 : a<b;
        });
    } catch (Canceled&) { return {}; }
    for (size_t i=0;i<names.size();++i) {
        if (!_wcsicmp(names[i].c_str(),selected.c_str())) { list.index=int(i); break; }
    }
    return list;
}

void decodeLoop(Images& worker) {
    Decoder codec;
    worker.run([&](Job& job,auto&,uint64_t) {
        if (job.kind==Kind::clear) {
            codec.clear();
            return Result{{},Kind::clear};
        }
        return Result{job.kind==Kind::frame ? codec.next() : codec.open(job.request),job.kind};
    });
}

void folderLoop(Folders& worker) {
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
    worker.run([](wstring& path,auto& current,uint64_t ticket) {
        try { return scan(path,current,ticket); }
        catch (...) { return Listing{}; }
    });
}
} // namespace iv
