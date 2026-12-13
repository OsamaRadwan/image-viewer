#include "delete_dialog.hpp"
#include "style.hpp"
#include "../assets/dialog_ids.h"
#include <dwmapi.h>
#include <windowsx.h>

namespace iv {
namespace {
using namespace style;
constexpr int dialogWidth=448, dialogHeight=288, footer=214;
constexpr int controls[]={IDC_HEADING,IDC_SUMMARY,IDC_IMAGE_NAME,IDC_LOCATION,
                          IDYES,IDCANCEL,IDC_REMEMBER,IDC_DISMISS};

// Keep the distinguishing number and file extension visible. The full name
// remains in the native control and its tooltip for accessibility.
std::wstring compactName(HDC dc,const std::wstring& name,int width) {
    auto fits=[&](const std::wstring& s) {
        SIZE size{};
        return GetTextExtentPoint32W(dc,s.data(),int(s.size()),&size) && size.cx<=width;
    };
    if (fits(name)) return name;
    std::wstring result=L"…";
    size_t low=0, high=name.size();
    while (low<high) {
        size_t keep=(low+high)/2;
        size_t left=keep/2, right=name.size()-(keep-left);
        if (left && IS_HIGH_SURROGATE(name[left-1])) --left;
        if (right<name.size() && IS_LOW_SURROGATE(name[right])) ++right;
        auto candidate=name.substr(0,left)+L"…"+name.substr(right);
        if (fits(candidate)) { result=std::move(candidate); low=keep+1; }
        else high=keep;
    }
    return result;
}

struct DeleteDialog {
    HWND window{}, tips{}, hot{};
    Theme theme{};
    Fonts fonts{};
    UINT dpi{96};
    bool remember{};
    std::wstring name, directory;
    Pixels preview;

    explicit DeleteDialog(const App& app, const std::wstring& path)
        : name(filename(path)), directory(folder(path)) {
        if (directory.size()>3 && directory.back()==L'\\') directory.pop_back();
        if (!app.ready()) return;
        // Use the full fitted source even if the user is currently inspecting
        // a corner at 100%. Keep the visit's orientation, including rotation.
        View view=app.view;
        view.viewport(224,224);
        view.fit();
        view.render(preview,app.image.pixels,app.image.region,0x414349,0x303238,16);
    }
    ~DeleteDialog() { fonts.release(); }

    int px(int size) const { return MulDiv(size,dpi,96); }
    RECT rect(int x,int y,int w,int h) const { return {px(x),px(y),px(x+w),px(y+h)}; }
    HWND item(int id) const {return GetDlgItem(window,id);}

    void colors() {
        theme=currentTheme();
        BOOL dark=!theme.contrast;
        DwmSetWindowAttribute(window,DWMWA_USE_IMMERSIVE_DARK_MODE,&dark,sizeof(dark));
        DWORD corner=DWMWCP_ROUND;
        DwmSetWindowAttribute(window,DWMWA_WINDOW_CORNER_PREFERENCE,&corner,sizeof(corner));
        DwmSetWindowAttribute(window,DWMWA_BORDER_COLOR,&theme.edge,sizeof(theme.edge));
    }

    void layout(UINT newDpi, const RECT* suggested=nullptr) {
        dpi=newDpi;
        int width=px(dialogWidth), height=px(dialogHeight);
        HWND owner=GetWindow(window,GW_OWNER);
        auto mon=suggested ? MonitorFromRect(suggested,MONITOR_DEFAULTTONEAREST) :
                             MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST);
        MONITORINFO screen{sizeof(screen)};
        GetMonitorInfoW(mon,&screen);
        const RECT& work=screen.rcWork;
        RECT parent=work;
        if (owner) GetWindowRect(owner,&parent);
        int x=suggested?suggested->left:(parent.left+parent.right-width)/2;
        int y=suggested?suggested->top:(parent.top+parent.bottom-height)/2;
        x=std::clamp(x,int(work.left),std::max(int(work.left),int(work.right)-width));
        y=std::clamp(y,int(work.top),std::max(int(work.top),int(work.bottom)-height));
        SetWindowPos(window,nullptr,x,y,width,height,SWP_NOACTIVATE|SWP_NOZORDER);
        auto old=fonts;
        fonts=makeFonts(dpi,21,21);
        auto place=[&](int id,RECT r,HFONT font) {
            HWND control=item(id);
            SendMessageW(control,WM_SETFONT,WPARAM(font),FALSE);
            SetWindowPos(control,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,
                         SWP_NOZORDER|SWP_NOACTIVATE);
        };
        place(IDC_HEADING,rect(80,17,310,30),fonts.title);
        place(IDC_SUMMARY,rect(80,46,342,22),fonts.normal);
        place(IDC_IMAGE_NAME,rect(98,98,312,23),fonts.medium);
        place(IDC_LOCATION,rect(98,122,312,21),fonts.small);
        place(IDC_REMEMBER,rect(19,166,211,36),fonts.normal);
        place(IDC_DISMISS,rect(400,14,36,36),fonts.symbol);
        place(IDYES,rect(20,228,203,46),fonts.medium);
        place(IDCANCEL,rect(225,228,203,46),fonts.medium);
        old.release();
        SendMessageW(tips,TTM_SETMAXTIPWIDTH,0,px(440));
        RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
    }

    void tip(int id,const wchar_t* text) {
        TOOLINFOW info{sizeof(info)};
        info.hwnd=window;
        info.uFlags=TTF_IDISHWND|TTF_SUBCLASS;
        info.uId=UINT_PTR(item(id));
        info.lpszText=const_cast<wchar_t*>(text);
        SendMessageW(tips,TTM_ADDTOOLW,0,LPARAM(&info));
    }

    void paintPreview(HDC dc) const {
        RECT box=rect(34,96,50,50);
        rounded(dc,box,theme.canvas,px(5));
        if (preview.data.empty()) {
            label(dc,box,fonts.large,theme.secondary,L"\xeb9f");
            return;
        }
        int side=box.right-box.left;
        int extent=std::max(preview.w,preview.h);
        int w=std::max(1,MulDiv(side,preview.w,extent));
        int h=std::max(1,MulDiv(side,preview.h,extent));
        int save=SaveDC(dc);
        HRGN clip=CreateRoundRectRgn(box.left,box.top,box.right+1,box.bottom+1,px(10),px(10));
        ExtSelectClipRgn(dc,clip,RGN_AND);
        DeleteObject(clip);
        BITMAPINFO info{};
        info.bmiHeader={sizeof(BITMAPINFOHEADER),preview.w,-preview.h,1,32,BI_RGB};
        SetStretchBltMode(dc,HALFTONE);
        SetBrushOrgEx(dc,0,0,nullptr);
        StretchDIBits(dc,box.left+(side-w)/2,box.top+(side-h)/2,w,h,0,0,preview.w,preview.h,
                      preview.data.data(),&info,DIB_RGB_COLORS,SRCCOPY);
        RestoreDC(dc,save);
    }

    void paint(HDC dc) const {
        const auto& c=theme;
        RECT body=rect(0,0,dialogWidth,dialogHeight);
        fill(dc,body,c.bar);
        fill(dc,rect(0,footer,dialogWidth,dialogHeight-footer),c.canvas);
        fill(dc,{0,px(footer),px(dialogWidth),px(footer)+1},c.edge);
        SetDCBrushColor(dc,c.edge);
        FrameRect(dc,&body,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        auto icon=rect(24,22,42,42);
        rounded(dc,icon,c.contrast?c.bar:deleteFace,px(10));
        label(dc,icon,fonts.large,c.contrast?c.text:deleteInk,L"\xe74d");
        auto card=rect(24,86,400,70);
        rounded(dc,card,c.edge,px(9));
        InflateRect(&card,-1,-1);
        rounded(dc,card,c.menu,px(8));
        paintPreview(dc);
    }

    void paintControl(HWND child,HDC dc) const {
        int id=GetDlgCtrlID(child);
        RECT r{};
        GetClientRect(child,&r);
        const auto& c=theme;
        bool file=id==IDC_IMAGE_NAME || id==IDC_LOCATION;
        bool action=id==IDYES || id==IDCANCEL;
        auto bg=file?c.menu:action?c.canvas:c.bar;
        fill(dc,r,bg);
        if (file || id==IDC_HEADING || id==IDC_SUMMARY) {
            auto font=reinterpret_cast<HFONT>(SendMessageW(child,WM_GETFONT,0,0));
            auto color=id==IDC_HEADING || id==IDC_IMAGE_NAME ? c.text : c.secondary;
            auto old=SelectObject(dc,font);
            SetBkMode(dc,TRANSPARENT);
            SetTextColor(dc,color);
            std::wstring shortName;
            if (id==IDC_IMAGE_NAME) shortName=compactName(dc,name,r.right-r.left);
            wchar_t caption[128]{};
            if (!file) GetWindowTextW(child,caption,128);
            auto value=id==IDC_LOCATION?directory.c_str():file?shortName.c_str():caption;
            DrawTextW(dc,value,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|
                      DT_END_ELLIPSIS|(id==IDC_LOCATION?DT_PATH_ELLIPSIS:0));
            SelectObject(dc,old);
            return;
        }
        bool focus=GetFocus()==child;
        bool pressed=SendMessageW(child,BM_GETSTATE,0,0)&BST_PUSHED;
        bool hover=hot==child;
        if (focus) {
            rounded(dc,r,c.text,px(9));
            InflateRect(&r,-px(1),-px(1));
            rounded(dc,r,bg,px(8));
            InflateRect(&r,px(1),px(1));
        }
        if (id==IDC_REMEMBER) {
            bool checked=SendMessageW(child,BM_GETCHECK,0,0)==BST_CHECKED;
            RECT box=rect(5,9,18,18);
            rounded(dc,box,checked?c.accent:hover?c.text:c.secondary,px(4));
            if (checked) label(dc,box,fonts.symbol,c.ink,L"\xe73e");
            else {
                InflateRect(&box,-px(1),-px(1));
                rounded(dc,box,(hover || pressed)?c.hover:c.bar,px(3));
            }
            r.left=px(33);
            label(dc,r,fonts.normal,c.text,L"Don't show this again",DT_LEFT);
            return;
        }
        InflateRect(&r,-px(4),-px(4));
        if (id==IDC_DISMISS) {
            if (hover || pressed) rounded(dc,r,pressed?c.press:c.hover,px(5));
            label(dc,r,fonts.symbol,c.contrast && hover?c.ink:c.secondary,L"\xe8bb");
            return;
        }
        bool confirm=id==IDYES;
        auto face=(pressed || hover)?c.press:c.hover;
        if (confirm) {
            face=c.contrast?c.accent:pressed?RGB(85,155,217):hover?c.accent:RGB(106,176,239);
        }
        auto ink=confirm?c.ink:c.text;
        if (c.contrast && !confirm) {
            face=(hover || pressed)?c.accent:c.bar;
            ink=(hover || pressed)?c.ink:c.text;
            rounded(dc,r,c.text,px(6));
            InflateRect(&r,-px(1),-px(1));
        }
        rounded(dc,r,face,px(6));
        wchar_t caption[64]{};
        GetWindowTextW(child,caption,64);
        label(dc,r,fonts.medium,ink,caption);
    }

    static LRESULT CALLBACK controlProc(HWND child,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data) {
        auto& self=*reinterpret_cast<DeleteDialog*>(data);
        switch (msg) {
            case WM_PAINT: {
                PAINTSTRUCT ps{};
                auto dc=BeginPaint(child,&ps);
                self.paintControl(child,dc);
                EndPaint(child,&ps);
                return 0;
            }
            case WM_PRINTCLIENT: self.paintControl(child,HDC(wp)); return 0;
            case WM_ERASEBKGND: return TRUE;
            case WM_MOUSEMOVE:
                if (self.hot!=child) {
                    self.hot=child;
                    TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,child,0};
                    TrackMouseEvent(&t);
                    InvalidateRect(child,nullptr,FALSE);
                }
                break;
            case WM_MOUSELEAVE:
                if (self.hot==child) self.hot=nullptr;
                InvalidateRect(child,nullptr,FALSE);
                break;
            case WM_SETFOCUS: case WM_KILLFOCUS: case BM_SETSTATE: case BM_SETCHECK:
            case BM_SETSTYLE: case WM_ENABLE: {
                auto result=DefSubclassProc(child,msg,wp,lp);
                InvalidateRect(child,nullptr,FALSE);
                return result;
            }
        }
        return DefSubclassProc(child,msg,wp,lp);
    }

    void init(HWND handle) {
        window=handle;
        SetDialogDpiChangeBehavior(window,DDC_DISABLE_ALL,DDC_DISABLE_ALL);
        SetWindowTextW(window,L"Delete picture?");
        SetWindowTextW(item(IDC_IMAGE_NAME),name.c_str());
        SetWindowTextW(item(IDC_LOCATION),directory.c_str());
        for (auto id:controls)
            SetWindowSubclass(item(id),controlProc,1,reinterpret_cast<DWORD_PTR>(this));
        tips=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,
                              0,0,0,0,window,nullptr,nullptr,nullptr);
        tip(IDC_IMAGE_NAME,name.c_str());
        tip(IDC_LOCATION,directory.c_str());
        tip(IDC_DISMISS,L"Close (Esc)");
        tip(IDYES,L"Move this picture to the Recycle Bin");
        tip(IDCANCEL,L"Keep this picture (Esc)");
        tip(IDC_REMEMBER,L"Skip future prompts. Use More to restore them.");
        colors();
        HWND owner=GetWindow(window,GW_OWNER);
        layout(GetDpiForWindow(owner?owner:window));
        SendMessageW(window,DM_SETDEFID,IDYES,0);
        SetFocus(item(IDYES));
    }

    static INT_PTR CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
        auto self=reinterpret_cast<DeleteDialog*>(GetWindowLongPtrW(hwnd,DWLP_USER));
        if (msg==WM_INITDIALOG) {
            self=reinterpret_cast<DeleteDialog*>(lp);
            SetWindowLongPtrW(hwnd,DWLP_USER,lp);
            self->init(hwnd);
            return FALSE; // The default action already has focus.
        }
        if (!self) return FALSE;
        switch (msg) {
            case WM_ERASEBKGND: return TRUE;
            case WM_PAINT: {
                PAINTSTRUCT ps{};
                auto dc=BeginPaint(hwnd,&ps);
                self->paint(dc);
                EndPaint(hwnd,&ps);
                return TRUE;
            }
            case WM_PRINTCLIENT: self->paint(HDC(wp)); return TRUE;
            case WM_DPICHANGED:
                self->layout(HIWORD(wp),reinterpret_cast<RECT*>(lp));
                return TRUE;
            case WM_SETTINGCHANGE: case WM_SYSCOLORCHANGE: case WM_THEMECHANGED:
                self->colors();
                RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
                break;
            case WM_LBUTTONDOWN:
                if (GET_Y_LPARAM(lp)<self->px(80))
                    SendMessageW(hwnd,WM_NCLBUTTONDOWN,HTCAPTION,GetMessagePos());
                return TRUE;
            case WM_CLOSE: EndDialog(hwnd,IDCANCEL); return TRUE;
            case WM_COMMAND:
                if (HIWORD(wp)!=BN_CLICKED) return FALSE;
                switch (LOWORD(wp)) {
                    case IDYES:
                        self->remember=IsDlgButtonChecked(hwnd,IDC_REMEMBER)==BST_CHECKED;
                        EndDialog(hwnd,IDYES);
                        return TRUE;
                    case IDCANCEL: case IDC_DISMISS:
                        EndDialog(hwnd,IDCANCEL);
                        return TRUE;
                    case IDC_REMEMBER:
                        InvalidateRect(self->item(IDC_REMEMBER),nullptr,FALSE);
                        return TRUE;
                }
                break;
        }
        return FALSE;
    }
};
} // namespace

bool confirmRecycle(const App& app,const std::wstring& path,BOOL& remember) {
    remember=FALSE;
    DeleteDialog dialog(app,path);
    auto result=DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(IDD_RECYCLE),
                                app.hwnd,DeleteDialog::proc,LPARAM(&dialog));
    if (result!=IDYES) return false;
    remember=dialog.remember;
    return true;
}
} // namespace iv
