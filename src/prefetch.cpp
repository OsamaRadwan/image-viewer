#include "app.hpp"

namespace iv {
namespace {
void CALLBACK onPressure(void* context, BOOLEAN) {
    PostMessageW(static_cast<HWND>(context),lowMemory,0,0);
}
bool sameFile(const WIN32_FILE_ATTRIBUTE_DATA& attributes, const Image& image) {
    const auto& stamp=attributes.ftLastWriteTime;
    return image.modified==((uint64_t(stamp.dwHighDateTime)<<32)|stamp.dwLowDateTime) &&
           image.bytes==((uint64_t(attributes.nFileSizeHigh)<<32)|attributes.nFileSizeLow);
}
}

void App::dropNeighbor() {
    KillTimer(hwnd,prefetchTimer);
    if (waitHandle) {
        UnregisterWaitEx(waitHandle,INVALID_HANDLE_VALUE);
        waitHandle=nullptr;
    }
    if (prefetching) neighbor.cancel();
    prefetching=false;
    prepared.reset();
    neighborPath.clear();
}

void App::scheduleNeighbor() {
    // One shot, never periodic. Key repeat, zoom and direction changes cancel it.
    if (!view.fitted || turns || minimized || !ready() || image.format!=L"JPEG" ||
        listing.index<0 || listing.names.size()<2 || prefetching || prepared) return;
    SetTimer(hwnd,prefetchTimer,160,nullptr);
}

void App::prepareNeighbor() {
    KillTimer(hwnd,prefetchTimer);
    if (minimized || !ready() || !view.fitted || turns || image.format!=L"JPEG" ||
        prepared || prefetching || listing.index<0 || listing.names.size()<2) return;
    int target=listing.index+direction;
    if (target<0 || target>=int(listing.names.size())) target=listing.index-direction;
    if (formatFor(listing.names[target])!=L"JPEG") return;
    auto name=folder(path)+listing.names[target];
    WIN32_FILE_ATTRIBUTE_DATA attr{};
    if (!GetFileAttributesExW(ioPath(name).c_str(),GetFileExInfoStandard,&attr) ||
        attr.nFileSizeHigh || attr.nFileSizeLow>12*1024*1024 ||
        (attr.dwFileAttributes&(FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_REPARSE_POINT))) return;
    MEMORYSTATUSEX state{sizeof(state)};
    if (!GlobalMemoryStatusEx(&state) || state.ullAvailPhys<512ull*1024*1024) return;
    if (!pressure) pressure=CreateMemoryResourceNotification(LowMemoryResourceNotification);
    BOOL low=TRUE;
    if (!pressure || !QueryMemoryResourceNotification(pressure,&low) || low) return;
    if (!RegisterWaitForSingleObject(&waitHandle,pressure,onPressure,hwnd,INFINITE,WT_EXECUTEONLYONCE)) return;
    if (!prefetchStarted) {
        try {
            neighbor.start(hwnd,neighborReady,[](Images& worker) {
                SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
                decodeLoop(worker);
            });
            prefetchStarted=true;
        } catch (...) { dropNeighbor(); return; }
    }
    neighborPath=std::move(name);
    neighborWidth=width;
    neighborHeight=barTop;
    prefetching=true;
    neighbor.submit({{.path=neighborPath,.width=width,.height=barTop,.jpegOnly=true},Kind::open});
}

void App::gotNeighbor() {
    auto result=neighbor.take();
    if (!result) return;
    prefetching=false;
    auto& im=result->image;
    if (im.error!=Error::none || im.pixels.data.size()>3500000 ||
        (im.pixels.w==im.width && im.pixels.h==im.height) ||
        !view.fitted || turns || width!=neighborWidth || barTop!=neighborHeight) {
        dropNeighbor();
        return;
    }
    prepared=std::move(im);
}

bool App::useNeighbor(const std::wstring& file) {
    WIN32_FILE_ATTRIBUTE_DATA attr{};
    bool available=prepared && file==neighborPath && width==neighborWidth && barTop==neighborHeight &&
        GetFileAttributesExW(ioPath(file).c_str(),GetFileExInfoStandard,&attr) &&
        !(attr.dwFileAttributes&(FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_REPARSE_POINT)) &&
        sameFile(attr,*prepared);
    if (available) {
        auto result=std::move(*prepared);
        dropNeighbor();
        images.cancel();
        display(std::move(result));
    } else dropNeighbor();
    return available;
}

} // namespace iv
