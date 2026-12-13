#pragma once
#include "decode.hpp"
namespace iv {
enum class RecycleStatus { moved, changed, unavailable, canceled };
// Recheck the object the viewer opened. Never substitute another file at the same path.
RecycleStatus recyclePhoto(const std::wstring& path, const Image& expected);
}
