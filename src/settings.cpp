#include "style.hpp"
#include "update.hpp"
#include "../assets/dialog_ids.h"
#include <commdlg.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <windowsx.h>

namespace iv {
namespace {
using namespace style;
using update::State;
using std::wstring;
constexpr UINT updateDone=WM_APP+16;
constexpr int settingsWidth=456,settingsHeight=306,settingsFooter=230;

constexpr wchar_t defaultsUri[]=L"ms-settings:defaultapps";
constexpr wchar_t viewerDefaultsUri[]=L"ms-settings:defaultapps?registeredAppUser=ImageViewer.Native";

bool registeredForPictures() {
    wchar_t path[128]{};
    DWORD size=sizeof(path);
    return RegGetValueW(HKEY_CURRENT_USER,L"Software\\RegisteredApplications",L"ImageViewer.Native",
                        RRF_RT_REG_SZ,nullptr,path,&size)==ERROR_SUCCESS &&
           lstrcmpiW(path,L"Software\\ImageViewer.Native\\Capabilities")==0;
}

void openDefaultApps(HWND owner) {
    auto open=[owner](const wchar_t* uri) {
        return INT_PTR(ShellExecuteW(owner,L"open",uri,nullptr,nullptr,SW_SHOWNORMAL))>32;
    };
    if (registeredForPictures() && open(viewerDefaultsUri)) return;
    if (!open(defaultsUri))
        MessageBoxW(owner,L"Open Windows Settings, choose Apps, then Default apps and search for Image Viewer.",
                    L"Default apps",MB_OK|MB_ICONINFORMATION);
}

struct SettingsDialog {
    HWND window{},hot{};
    UINT dpi{96};
    Theme theme{};
    Fonts fonts{};
    std::optional<update::Version> version=update::installedVersion();
    std::optional<update::Offer> offer;
    Worker<update::Request,update::Result> worker;
    bool started{},busy{},error{};

    ~SettingsDialog() { worker.stop(); fonts.release(); }
    HWND item(int id) const { return GetDlgItem(window,id); }
    int px(int v) const { return MulDiv(v,int(dpi),96); }
    RECT rect(int x,int y,int w,int h) const { return {px(x),px(y),px(x+w),px(y+h)}; }
    void colors() {
        theme=currentTheme();
        BOOL dark=!theme.contrast;
        DWORD corner=DWMWCP_ROUND;
        DwmSetWindowAttribute(window,DWMWA_USE_IMMERSIVE_DARK_MODE,&dark,sizeof(dark));
        DwmSetWindowAttribute(window,DWMWA_WINDOW_CORNER_PREFERENCE,&corner,sizeof(corner));
        DwmSetWindowAttribute(window,DWMWA_BORDER_COLOR,&theme.edge,sizeof(theme.edge));
    }
    void layout(UINT newDpi,const RECT* suggested=nullptr) {
        dpi=newDpi;
        HWND owner=GetWindow(window,GW_OWNER);
        auto monitor=suggested?MonitorFromRect(suggested,MONITOR_DEFAULTTONEAREST):
                               MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{sizeof(info)};
        GetMonitorInfoW(monitor,&info);
        auto work=info.rcWork,parent=work;
        if (owner) GetWindowRect(owner,&parent);
        int w=px(settingsWidth),h=px(settingsHeight);
        int x=suggested?suggested->left:(parent.left+parent.right-w)/2;
        int y=suggested?suggested->top:(parent.top+parent.bottom-h)/2;
        x=std::clamp(x,int(work.left),std::max(int(work.left),int(work.right)-w));
        y=std::clamp(y,int(work.top),std::max(int(work.top),int(work.bottom)-h));
        SetWindowPos(window,nullptr,x,y,w,h,SWP_NOZORDER|SWP_NOACTIVATE);
        auto old=fonts;
        fonts=makeFonts(dpi,21,19);
        auto place=[&](int id,RECT r,HFONT font) {
            SendMessageW(item(id),WM_SETFONT,WPARAM(font),FALSE);
            SetWindowPos(item(id),nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);
        };
        place(IDC_HEADING,rect(24,18,335,32),fonts.title);
        place(IDCANCEL,rect(402,12,40,36),fonts.symbol);
        place(IDC_APP_TITLE,rect(90,72,202,21),fonts.medium);
        place(IDC_APP_VERSION,rect(90,94,202,21),fonts.small);
        place(IDC_DEFAULT_APPS,rect(300,75,118,36),fonts.normal);
        place(IDC_UPDATE_TITLE,rect(24,145,408,22),fonts.medium);
        place(IDC_UPDATE_STATUS,rect(24,170,408,54),fonts.normal);
        place(IDOK,rect(258,249,174,38),fonts.medium);
        place(IDC_UPDATE_FILE,rect(24,249,146,38),fonts.normal);
        old.release();
        RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
    }
    void paint(HDC dc) {
        auto body=rect(0,0,settingsWidth,settingsHeight);
        fill(dc,body,theme.bar);
        fill(dc,rect(0,settingsFooter,settingsWidth,settingsHeight-settingsFooter),theme.canvas);
        fill(dc,{0,px(settingsFooter),px(settingsWidth),px(settingsFooter)+1},theme.edge);
        SetDCBrushColor(dc,theme.edge);
        FrameRect(dc,&body,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        auto card=rect(24,60,408,66);
        rounded(dc,card,theme.edge,px(9));
        InflateRect(&card,-1,-1);
        rounded(dc,card,theme.menu,px(8));
        auto icon=static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1),
                                              IMAGE_ICON,px(38),px(38),LR_SHARED));
        if (icon) DrawIconEx(dc,px(38),px(74),icon,px(38),px(38),0,nullptr,DI_NORMAL);
    }
    void button(const DRAWITEMSTRUCT& draw) {
        bool close=draw.CtlID==IDCANCEL,primary=draw.CtlID==IDOK && !busy;
        bool down=draw.itemState&ODS_SELECTED,hover=hot==draw.hwndItem;
        bool disabled=draw.itemState&ODS_DISABLED;
        HDC dc=draw.hDC;
        auto r=draw.rcItem;
        bool defaults=draw.CtlID==IDC_DEFAULT_APPS;
        auto bg=close?theme.bar:defaults?theme.menu:theme.canvas;
        fill(dc,r,bg);
        if ((draw.itemState&ODS_FOCUS) && !(draw.itemState&ODS_NOFOCUSRECT)) {
            rounded(dc,r,theme.text,px(8));
            InflateRect(&r,-px(2),-px(2));
        }
        auto face=primary?style::primary(theme,down,hover):down?theme.press:hover?theme.hover:
                  close?bg:defaults?theme.bar:theme.menu;
        auto ink=primary?theme.ink:theme.text;
        if (theme.contrast && (hover || down)) { face=theme.accent; ink=theme.ink; }
        rounded(dc,r,disabled?theme.menu:face,px(6));
        wchar_t title[64]{};
        GetWindowTextW(draw.hwndItem,title,64);
        label(dc,r,close?fonts.symbol:primary?fonts.medium:fonts.normal,disabled?theme.muted:ink,close?L"\xe711":title);
    }
    static LRESULT CALLBACK track(HWND child,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data) {
        auto self=reinterpret_cast<SettingsDialog*>(data);
        if (msg==WM_GETDLGCODE && wp==VK_RETURN)
            return DefSubclassProc(child,msg,wp,lp)|DLGC_WANTMESSAGE;
        if (msg==WM_KEYDOWN && wp==VK_RETURN) {
            if (!(lp&(1L<<30))) SendMessageW(child,BM_CLICK,0,0);
            return 0;
        }
        if (msg==WM_MOUSEMOVE && self->hot!=child) {
            self->hot=child;
            TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,child,0};
            TrackMouseEvent(&t);
            InvalidateRect(child,nullptr,FALSE);
        } else if (msg==WM_MOUSELEAVE && self->hot==child) {
            self->hot=nullptr;
            InvalidateRect(child,nullptr,FALSE);
        }
        return DefSubclassProc(child,msg,wp,lp);
    }

    void status(const wstring& title,const wstring& message,bool failed=false) {
        error=failed;
        SetDlgItemTextW(window,IDC_UPDATE_TITLE,title.c_str());
        SetDlgItemTextW(window,IDC_UPDATE_STATUS,message.c_str());
        SetDlgItemTextW(window,IDOK,busy?L"Cancel":offer?L"Install and restart":L"Update app");
        SetDlgItemTextW(window,IDC_UPDATE_FILE,offer?L"Not now":L"From file…");
        ShowWindow(item(IDC_UPDATE_FILE),busy?SW_HIDE:SW_SHOWNA);
        InvalidateRect(item(IDOK),nullptr,FALSE);
        NotifyWinEvent(EVENT_OBJECT_NAMECHANGE,item(IDC_UPDATE_STATUS),OBJID_CLIENT,CHILDID_SELF);
    }
    void idle() {
        offer.reset();
        busy=false;
        status(L"App updates",L"Check GitHub for a newer version or open a signed update file.");
    }
    void init(HWND hwnd) {
        window=hwnd;
        SetWindowTextW(window,L"Settings — Image Viewer");
        for (int id:{IDOK,IDC_UPDATE_FILE,IDC_DEFAULT_APPS,IDCANCEL}) SetWindowSubclass(item(id),track,id,DWORD_PTR(this));
        colors();
        layout(GetDpiForWindow(hwnd));
        auto subtitle=version?L"Version "+version->text()+L"  ·  Windows x64":L"Version unavailable";
        SetDlgItemTextW(window,IDC_APP_VERSION,subtitle.c_str());
        idle();
        if (!version) {
            EnableWindow(item(IDOK),FALSE);
            EnableWindow(item(IDC_UPDATE_FILE),FALSE);
            status(L"Updates unavailable",L"Windows couldn’t read the current app version.",true);
        }
        SetFocus(item(version?IDOK:IDCANCEL));
    }
    void submit(const wstring& file={}) {
        if (busy || !version) return;
        if (!started) {
            try {
                worker.start(window,updateDone,[](auto& thread){thread.run(update::run);});
                started=true;
            } catch (...) {
                status(L"Couldn’t start the update",L"Close Settings and try again.",true);
                return;
            }
        }
        bool install=offer.has_value();
        update::Request request{*version,install?offer->file:file,std::move(offer)};
        offer.reset();
        busy=true;
        SetFocus(item(IDOK));
        if (install) status(L"Preparing the update",request.file.empty()?
            L"Downloading and verifying the installer…":L"Verifying the installer…");
        else status(L"Checking for updates",file.empty()?
            L"Looking for a newer version on GitHub…":L"Checking the update file…");
        worker.submit(std::move(request));
    }
    void choose() {
        if (busy || !version) return;
        if (offer) { idle(); SetFocus(item(IDOK)); return; }
        wchar_t path[32768]{};
        OPENFILENAMEW dialog{sizeof(dialog)};
        dialog.hwndOwner=window;
        dialog.lpstrFilter=L"Image Viewer update (*.ivupdate)\0*.ivupdate\0";
        dialog.lpstrTitle=L"Open an Image Viewer update";
        dialog.lpstrFile=path;
        dialog.nMaxFile=32768;
        dialog.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT|OFN_EXPLORER;
        if (GetOpenFileNameW(&dialog)) submit(path);
        else if (CommDlgExtendedError()) status(L"Couldn’t open the file picker",L"Try choosing the update file again.",true);
    }
    void done(update::Result result) {
        busy=false;
        if (result.state!=State::available) offer.reset();
        switch (result.state) {
            case State::current:
                status(L"You’re up to date",L"No newer version of Image Viewer is available from this source.");
                break;
            case State::available: {
                offer.emplace(std::move(result.offer));
                auto& release=offer->release;
                unsigned tenths=unsigned((10ULL*release.size+524288)/1048576);
                auto size=std::to_wstring(tenths/10)+L"."+std::to_wstring(tenths%10)+L" MB";
                status(L"Version "+release.version.text()+L" is available",offer->file.empty()?
                    L"Download "+size+L" and restart Image Viewer to finish the update.":
                    L"Install this update from your file and restart Image Viewer.");
                // A repeated Enter after checking must never approve an install.
                SetFocus(item(IDC_UPDATE_FILE));
                break;
            }
            case State::ready:
                if (result.installer && update::launch(*result.installer)) { EndDialog(window,IDOK); return; }
                status(L"Couldn’t start the installer",L"Check that Windows allows this app to run, then try again.",true);
                break;
            case State::cancelled: idle(); break;
            case State::connection:
                status(L"Couldn’t reach GitHub",L"Check your internet connection and try again, or choose a signed .ivupdate file.",true);
                break;
            case State::invalid:
                status(L"Update couldn’t be verified",L"Nothing was installed. Get a fresh signed update and try again.",true);
                break;
            case State::fileError:
                status(L"Couldn’t read the update",L"Check that the file is available and try again.",true);
                break;
            case State::writeError:
                status(L"Couldn’t save the update",L"Check your free space and temporary folder permissions, then try again.",true);
                break;
        }
    }
    void primary() {
        if (busy) { worker.cancel(); idle(); return; }
        submit();
    }
    static INT_PTR CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
        auto self=reinterpret_cast<SettingsDialog*>(GetWindowLongPtrW(hwnd,DWLP_USER));
        if (msg==WM_INITDIALOG) {
            self=reinterpret_cast<SettingsDialog*>(lp);
            SetWindowLongPtrW(hwnd,DWLP_USER,lp);
            self->init(hwnd);
            return FALSE;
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
            case WM_DRAWITEM: self->button(*reinterpret_cast<DRAWITEMSTRUCT*>(lp)); return TRUE;
            case WM_CTLCOLORSTATIC: {
                int id=GetDlgCtrlID(HWND(lp));
                auto& c=self->theme;
                bool card=id==IDC_APP_TITLE || id==IDC_APP_VERSION;
                HDC dc=HDC(wp);
                SetTextColor(dc,(id==IDC_UPDATE_TITLE && self->error)?c.error:
                             id==IDC_APP_VERSION || id==IDC_UPDATE_STATUS?c.secondary:c.text);
                SetBkColor(dc,card?c.menu:c.bar);
                SetDCBrushColor(dc,card?c.menu:c.bar);
                return INT_PTR(GetStockObject(DC_BRUSH));
            }
            case WM_DPICHANGED: self->layout(HIWORD(wp),reinterpret_cast<RECT*>(lp)); return TRUE;
            case WM_SETTINGCHANGE: case WM_SYSCOLORCHANGE: case WM_THEMECHANGED:
                self->colors();
                RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
                break;
            case WM_LBUTTONDOWN:
                if (GET_Y_LPARAM(lp)<self->px(60)) SendMessageW(hwnd,WM_NCLBUTTONDOWN,HTCAPTION,GetMessagePos());
                return TRUE;
            case WM_CLOSE: self->worker.cancel(); EndDialog(hwnd,IDCANCEL); return TRUE;
            case WM_COMMAND:
                if (HIWORD(wp)!=BN_CLICKED) break;
                switch (LOWORD(wp)) {
                    case IDCANCEL: SendMessageW(hwnd,WM_CLOSE,0,0); return TRUE;
                    case IDOK: self->primary(); return TRUE;
                    case IDC_UPDATE_FILE: self->choose(); return TRUE;
                    case IDC_DEFAULT_APPS: openDefaultApps(hwnd); return TRUE;
                }
                break;
            case updateDone:
                if (auto result=self->worker.take()) self->done(std::move(*result));
                return TRUE;
        }
        return FALSE;
    }
};
}

void App::showSettings() {
    bool resume=playing;
    if (resume) { pauseClock(); playing=false; labels(); }
    SettingsDialog dialog;
    auto result=DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(IDD_SETTINGS),hwnd,
                                SettingsDialog::proc,LPARAM(&dialog));
    if (result==IDOK) { PostMessageW(hwnd,WM_CLOSE,0,0); return; }
    if (resume && animated()) { playing=true; labels(); resumeClock(); }
    mouseActivity();
}
} // namespace iv
