#pragma once
#include "app.hpp"

namespace iv::style {
Theme currentTheme();
Fonts makeFonts(UINT dpi, int titleSize=23, int largeIconSize=36);
void fill(HDC dc,RECT r,COLORREF color);
void rounded(HDC dc,RECT r,COLORREF color,int radius);
void label(HDC dc,RECT r,HFONT font,COLORREF color,const wchar_t* s,UINT align=DT_CENTER);
inline COLORREF primary(const Theme& theme,bool pressed,bool hovered) {
    if (theme.contrast) return theme.accent;
    return pressed?RGB(101,170,234):hovered?RGB(156,208,255):theme.accent;
}
constexpr COLORREF deleteFace=RGB(76,44,50);
constexpr COLORREF deleteInk=RGB(255,163,165);
} // namespace iv::style
