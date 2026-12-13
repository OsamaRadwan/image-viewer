#pragma once
#include "workers.hpp"
#include <type_traits>

namespace iv {
constexpr UINT copyReady = WM_APP+5;

struct CopyRequest {
    std::wstring path;
    FileIdentity original;
    int width{},height{};
    Orientation orientation;
    bool includeFile{};
    DWORD sequence{};
    Pixels frame;
};

struct FreeGlobal {
    void operator()(HGLOBAL h) const { GlobalFree(h); }
};
using ClipboardBlock=std::unique_ptr<std::remove_pointer_t<HGLOBAL>,FreeGlobal>;
struct CopyResult {
    ClipboardBlock bitmap,png,file,dropEffect;
    DWORD sequence{};
    Error error{};
};
using Copies=Worker<CopyRequest,CopyResult>;
} // namespace iv
