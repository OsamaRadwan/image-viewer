#pragma once
#include "app.hpp"

namespace iv {
// The modal owns only a small preview. It never opens or modifies the file.
bool confirmRecycle(const App& app, const std::wstring& path, BOOL& remember);
}
