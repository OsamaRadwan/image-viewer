#include "app.hpp"
#include "formats.hpp"
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wrl/client.h>
#include <cmath>
#include <cstdio>

namespace iv {
using std::wstring;
using std::to_wstring;
using std::max;
using std::min;
using Microsoft::WRL::ComPtr;

namespace {
constexpr auto appName=L"Image Viewer";

wstring absolute(const wstring& name) {
    DWORD n=GetFullPathNameW(name.c_str(),0,nullptr,nullptr);
    if (!n || n>32768) return name;
    wstring path(n,L'\0');
    DWORD got=GetFullPathNameW(name.c_str(),n,path.data(),nullptr);
    if (!got || got>=n) return name;
    path.resize(got);
    return path;
}
void message(HWND window,const wchar_t* title,const wstring& text) {
    TaskDialog(window,nullptr,appName,title,text.c_str(),TDCBF_OK_BUTTON,nullptr,nullptr);
}
wstring amount(uint64_t bytes) {
    wchar_t temp[100];
    double n=double(bytes);
    if (bytes<1024) return to_wstring(bytes)+L" bytes";
    swprintf(temp,100,L"%.2f %ls (%llu bytes)",n>=1048576?n/1048576:n/1024,
             n>=1048576 ? L"MiB" : L"KiB",static_cast<unsigned long long>(bytes));
    return temp;
}
void showInFolder(HWND window,const wstring& path) {
    PIDLIST_ABSOLUTE id=nullptr;
    HRESULT hr=SHParseDisplayName(path.c_str(),nullptr,&id,0,nullptr);
    if (SUCCEEDED(hr)) {
        hr=SHOpenFolderAndSelectItems(id,0,nullptr,0);
        CoTaskMemFree(id);
    }
    if (FAILED(hr)) message(window,L"Show in folder",L"The file is no longer available here.");
}
}

void App::choose() {
    ComPtr<IFileOpenDialog> dialog;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(dialog.GetAddressOf())))) {
        message(hwnd,L"Open image",L"Drop a picture into this window to open it.");
        return;
    }
    std::vector<std::pair<wstring,wstring>> groups{{L"All pictures",L""}};
    for (const auto& type:fileTypes) {
        if (groups.back().first!=type.group) groups.emplace_back(type.group,L"");
        forEachExtension(type,[&](std::wstring_view ext) {
            for (auto* pattern:{&groups.front().second,&groups.back().second}) {
                if (!pattern->empty()) *pattern+=L';';
                pattern->append(L"*.").append(ext);
            }
        });
    }
    groups.emplace_back(L"All files",L"*.*");
    std::vector<COMDLG_FILTERSPEC> types;
    for (const auto& [name,pattern]:groups) types.push_back({name.c_str(),pattern.c_str()});
    dialog->SetFileTypes(UINT(types.size()),types.data());
    dialog->SetTitle(L"Open image");
    DWORD flags=0;
    dialog->GetOptions(&flags);
    dialog->SetOptions(flags|FOS_FILEMUSTEXIST|FOS_FORCEFILESYSTEM|FOS_DONTADDTORECENT|FOS_NOCHANGEDIR);
    if (SUCCEEDED(dialog->Show(hwnd))) {
        ComPtr<IShellItem> item;
        PWSTR name=nullptr;
        if (SUCCEEDED(dialog->GetResult(&item)) && SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&name))) {
            wstring file=name;
            CoTaskMemFree(name);
            open(file);
        }
    }
}

void App::open(wstring name,bool newFolder) {
    if (name.empty()) return;
    clearCopyFeedback();
    if (menu) setMenu(false);
    if (dragging) { dragging=false; ReleaseCapture(); }
    KillTimer(hwnd,animationTimer);
    KillTimer(hwnd,resizeTimer);
    playing=awaitingFrame=frameDue=detailPending=refitPending=false;
    upcoming.reset();
    detail.reset();
    requested={};
    preview=!surface.data.empty() && (ready() || (loading && preview));
    image={};
    remaining=0;
    turns=0;
    loading=true; showLoading=false;
    path=absolute(name);
    if (newFolder) {
        direction=1;
        folders.cancel();
        listing={};
        needScan=true; pendingSteps=0;
    }
    if (newFolder) dropNeighbor();
    auto title=filename(path)+L"  —  "+appName;
    if (!newFolder && prepared && path==neighborPath) {
        SetWindowTextW(hwnd,title.c_str());
        if (useNeighbor(path)) return;
    } else if (!newFolder) dropNeighbor();
    images.submit({{path,width,toolbar()?max(1,height-px(56)):height},Kind::open});
    SetWindowTextW(hwnd,title.c_str());
    // Avoid blanking the zoom label and rebuilding controls on every key repeat.
    if (!preview || newFolder) layout();
    else { labels(); EnableWindow(button(copyImage),FALSE); EnableWindow(button(trash),FALSE); }
    SetTimer(hwnd,loadingTimer,140,nullptr);
}

void App::step(int by) {
    if (empty()) return;
    if (listing.index<0) {
        pendingSteps=std::clamp(pendingSteps+by,-1000000,1000000);
        return;
    }
    int target=std::clamp(listing.index+by,0,int(listing.names.size())-1);
    if (target==listing.index) return;
    direction=target>listing.index?1:-1;
    listing.index=target;
    open(folder(path)+listing.names[target],false);
}

void App::gotFolder() {
    auto result=folders.take();
    if (!result) return;
    listing=std::move(*result);
    layout();
    if (pendingSteps) step(std::exchange(pendingSteps,0));
    scheduleNeighbor();
}

void App::gotImage() {
    auto result=images.take();
    if (!result || result->kind==Kind::clear) return;
    auto& incoming=result->image;
    if (result->kind==Kind::frame) {
        awaitingFrame=false;
        upcoming=std::move(incoming);
        if (frameDue && running()) tick();
        return;
    }
    if (result->kind!=Kind::open) {
        refitPending=detailPending=false;
        if (incoming.error!=Error::none || incoming.width!=image.width || incoming.height!=image.height ||
            incoming.bytes!=image.bytes || incoming.modified!=image.modified) {
            // Explorer may have moved or replaced the file. Never mix sources.
            dirty=true;
            InvalidateRect(hwnd,nullptr,FALSE);
            return;
        }
        if (result->kind==Kind::detail) detail=std::move(incoming);
        else image=std::move(incoming);
        dirty=true;
        InvalidateRect(hwnd,nullptr,FALSE);
        return;
    }
    display(std::move(incoming));
}

void App::display(Image incoming) {
    KillTimer(hwnd,loadingTimer);
    loading=showLoading=preview=false;
    image=std::move(incoming);
    view.reset(image.width,image.height,image.orientation);
    dirty=true;
    if (failed()) { surface={}; view.reset(0,0,1); }
    playing=animated() && !reduced;
    layout();
    UpdateWindow(hwnd);
    // Enumeration begins only after painting the selected file or its error.
    if (needScan) {
        needScan=false;
        if (!folderStarted) { folders.start(hwnd,folderReady,folderLoop); folderStarted=true; }
        folders.submit(path);
    } else scheduleNeighbor();
    if (playing) resumeClock();
    if (ready() && !animated() && view.scale*image.width>image.pixels.w+1)
        SetTimer(hwnd,resizeTimer,90,nullptr);
}

void App::pauseClock() {
    KillTimer(hwnd,animationTimer);
    auto now=GetTickCount64();
    remaining=deadline>now?UINT(deadline-now):1;
}
void App::resumeClock() {
    if (!running()) return;
    if (image.last) {
        image.last=false;
        remaining=1;
    }
    UINT ms=remaining?std::exchange(remaining,0u):UINT(image.duration);
    deadline=GetTickCount64()+ms;
    frameDue=false;
    SetTimer(hwnd,animationTimer,max(1u,ms),nullptr);
    if (!upcoming && !awaitingFrame) {
        awaitingFrame=true;
        images.submit({{},Kind::frame});
    }
}
void App::tick() {
    KillTimer(hwnd,animationTimer);
    if (!running()) return;
    if (!upcoming) { frameDue=true; return; }
    auto frame=std::move(*upcoming);
    upcoming.reset();
    frameDue=false;
    if (frame.error!=Error::none) {
        playing=false;
        image.error=frame.error; image.pixels={};
        layout();
        return;
    }
    image.pixels=std::move(frame.pixels);
    image.duration=frame.duration;
    image.last=frame.last;
    dirty=true;
    if (image.last) { playing=false; labels(); }
    else {
        auto now=GetTickCount64();
        deadline+=image.duration;
        if (deadline<now) deadline=now;
        remaining=UINT(max<ULONGLONG>(1,deadline-now));
        resumeClock();
    }
    InvalidateRect(hwnd,nullptr,FALSE);
}

void App::changeView() {
    if (!ready()) return;
    dirty=true;
    refresh();
    InvalidateRect(hwnd,nullptr,FALSE);
    if (!animated()) sharpen();
}
void App::sharpen() {
    if (!ready() || animated()) return;
    if (!view.fitted || turns || width!=neighborWidth || barTop!=neighborHeight) dropNeighbor();
    if (view.fitted) scheduleNeighbor();
    if (view.fitted || view.scale*image.width<=image.pixels.w+1) {
        if (detailPending) { images.cancel(); detailPending=false; }
        detail.reset();
        requested={};
        if (view.fitted && !refitPending &&
            (view.scale*image.width>image.pixels.w+1 || view.scale*image.height>image.pixels.h+1)) startRefit();
        return;
    }
    auto visible=view.visible();
    if (detail && detail->region.contains(visible)) return;
    if (detailPending && requested.contains(visible)) return;
    auto region=view.detailRegion();
    if (int64_t(region.w)*region.h>18000000) {
        if (!refitPending) startRefit();
        return;
    }
    detail.reset();
    detailPending=true;
    refitPending=false;
    requested=region;
    images.submit({{path,width,barTop,turns,region},Kind::detail});
}
void App::startRefit() {
    if (!ready() || animated()) return;
    refitPending=true;
    detailPending=false;
    images.submit({{path,view.drawW,view.drawH,turns},Kind::refit});
}

void App::zoomBy(double factor,int x,int y) {
    if (!ready()) return;
    double target=view.scale*factor;
    if ((view.scale<1 && target>1) || (view.scale>1 && target<1)) target=1;
    view.zoom(target,x,y);
    changeView();
}

void App::mouseActivity() {
    if (!full || menu) return;
    if (hidden) { hidden=false; layout(); changeView(); }
    SetTimer(hwnd,idleTimer,2000,nullptr);
}
void App::hideBar() {
    KillTimer(hwnd,idleTimer);
    if (!full || menu || (keyboard && IsChild(hwnd,GetFocus()))) return;
    hidden=true;
    layout();
    changeView();
}
void App::toggleFull() {
    if (menu) setMenu(false);
    SetFocus(hwnd);
    hidden=false;
    full=!full;
    if (full) {
        savedStyle=DWORD(GetWindowLongPtrW(hwnd,GWL_STYLE));
        GetWindowPlacement(hwnd,&saved);
        MONITORINFO screen{sizeof(screen)};
        GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&screen);
        auto r=screen.rcMonitor;
        SetWindowLongPtrW(hwnd,GWL_STYLE,(savedStyle&~WS_OVERLAPPEDWINDOW)|WS_POPUP);
        SetWindowPos(hwnd,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED|SWP_NOOWNERZORDER);
        mouseActivity();
    } else {
        KillTimer(hwnd,idleTimer);
        SetWindowLongPtrW(hwnd,GWL_STYLE,savedStyle);
        SetWindowPlacement(hwnd,&saved);
        SetWindowPos(hwnd,nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOOWNERZORDER);
    }
    layout();
    changeView();
}


void App::command(Action id) {
    if (menu && id!=more) setMenu(false);
    if (!keyboard && id!=more) SetFocus(hwnd);
    switch (id) {
        case openMain: case openMenu: case openBar: choose(); break;
        case retry: open(path); break;
        case copyImage: copyPicture(); break;
        case trash: askToRecycle(); break;
        case previous: step(-1); break;
        case next: step(1); break;
        case minus: zoomBy(0.8,width/2,barTop/2); break;
        case plus: zoomBy(1.25,width/2,barTop/2); break;
        case fit: if (ready()) { view.fit(); changeView(); } break;
        case actual: if (ready()) { view.zoom(1,width/2,barTop/2); changeView(); } break;
        case fullscreen: toggleFull(); break;
        case more: setMenu(!menu); break;
        case rotate:
            if (ready()) {
                clearCopyFeedback();
                turns=(turns+1)%4;
                view.rotate();
                changeView();
            }
            break;
        case play:
            if (animated()) {
                playing=!playing;
                if (playing) resumeClock(); else pauseClock();
                labels();
            }
            break;
        case details:
            if (!empty() && !loading) {
                bool swap=Orientation::fromExif(image.orientation).swap;
                auto dims=image.width && image.height ?
                    to_wstring(swap?image.height:image.width)+L" × "+to_wstring(swap?image.width:image.height)+L" pixels":L"Unknown";
                message(hwnd,L"File details",L"Name   "+filename(path)+L"\n\nFolder   "+folder(path)+
                    L"\n\nFormat   "+image.format+L"\n\nDimensions   "+dims+L"\n\nSize   "+
                    (image.error==Error::missing?L"Unknown":amount(image.bytes)));
            }
            break;
        case reveal: if (!empty() && localPath(path)) showInFolder(hwnd,path); break;
        case background: solid=!solid; labels(); changeView(); break;
        case restorePrompt: setSkipDeletePrompt(false); break;
        case settingsHome: case settings: showSettings(); break;
        case shortcuts:
            message(hwnd,L"Keyboard shortcuts",
                L"Ctrl+O                 Open image\n"
                L"Ctrl+C                 Copy image\n"
                L"← / →                  Previous / next image\n"
                L"Ctrl+Plus             Zoom in\n"
                L"Ctrl+Minus          Zoom out\n"
                L"Ctrl+0                 Fit to window\n"
                L"Ctrl+1                 Actual size (100%)\n"
                L"Shift+arrows       Pan\n"
                L"Ctrl+R                 Rotate view clockwise\n"
                L"Ctrl+I                  File details\n"
                L"Ctrl+,                  Settings and app updates\n"
                L"Delete                 Move to Recycle Bin\n"
                L"Space                  Play or pause animation\n"
                L"F11                      Toggle full screen\n"
                L"Tab / Shift+Tab    Move focus\n"
                L"Enter                   Activate control\n"
                L"Esc                      Close menu, exit full screen or quit\n\n"
                L"Scroll to zoom around the pointer. Double-click a detail to switch between Fit and 100%.");
            break;
        default: break;
    }
}

bool App::key(WPARAM k) {
    bool ctrl=GetKeyState(VK_CONTROL)<0, shift=GetKeyState(VK_SHIFT)<0;
    if (k==VK_ESCAPE) {
        if (menu) setMenu(false);
        else if (full) toggleFull();
        else DestroyWindow(hwnd);
        return true;
    }
    if (k==VK_TAB) { focusStep(shift?-1:1); return true; }
    if (menu && (k==VK_DOWN || k==VK_UP)) { focusStep(k==VK_UP?-1:1); return true; }
    if ((k==VK_RETURN || k==VK_SPACE) && IsChild(hwnd,GetFocus())) {
        SendMessageW(GetFocus(),BM_CLICK,0,0);
        return true;
    }
    if (ctrl) {
        switch (k) {
            case 'O': command(openMain); return true;
            case 'C': if (!shift) { command(copyImage); return true; } break;
            case 'I': command(details); return true;
            case 'R': command(rotate); return true;
            case VK_OEM_COMMA: if (!shift) { command(settings); return true; } break;
            case VK_OEM_PLUS: case VK_ADD: command(plus); return true;
            case VK_OEM_MINUS: case VK_SUBTRACT: command(minus); return true;
            case '0': case VK_NUMPAD0: command(fit); return true;
            case '1': case VK_NUMPAD1: command(actual); return true;
        }
    }
    if (k==VK_DELETE && !ctrl && !shift && !menu) { command(trash); return true; }
    if (k==VK_F11) { command(fullscreen); return true; }
    if (k==VK_F1) { command(shortcuts); return true; }
    if (menu) return false;
    if (shift && k>=VK_LEFT && k<=VK_DOWN && ready()) {
        view.pan((int(k==VK_LEFT)-int(k==VK_RIGHT))*px(64),(int(k==VK_UP)-int(k==VK_DOWN))*px(64));
        changeView();
        return true;
    }
    if (k==VK_LEFT || k==VK_RIGHT) { step(k==VK_LEFT?-1:1); return true; }
    if (k==VK_SPACE && animated()) { command(play); return true; }
    return false;
}

LRESULT App::handle(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: initialize(); return 0;
        case WM_ERASEBKGND: return TRUE;
        case WM_PAINT: paint(); return 0;
        case WM_DRAWITEM: drawButton(*reinterpret_cast<DRAWITEMSTRUCT*>(lp)); return TRUE;
        case WM_CTLCOLORSTATIC: {
            auto dc=reinterpret_cast<HDC>(wp);
            bool center=reinterpret_cast<HWND>(lp)==statusText;
            auto bg=center?theme.canvas:theme.bar;
            SetBkColor(dc,bg);
            SetTextColor(dc,center?theme.text:theme.secondary);
            SetDCBrushColor(dc,bg);
            return LRESULT(GetStockObject(DC_BRUSH));
        }
        case WM_THEMECHANGED: case WM_SETTINGCHANGE: case WM_SYSCOLORCHANGE:
            if (statusText) appearance();
            break;
        case WM_DPICHANGED: {
            dpi=HIWORD(wp);
            auto r=reinterpret_cast<RECT*>(lp);
            SetWindowPos(hwnd,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOACTIVATE|SWP_NOZORDER);
            appearance();
            return 0;
        }
        case WM_GETMINMAXINFO: {
            auto limits=reinterpret_cast<MINMAXINFO*>(lp);
            limits->ptMinTrackSize={px(550),px(390)};
            return 0;
        }
        case WM_SIZE:
            if (wp==SIZE_MINIMIZED) {
                if (running()) pauseClock();
                minimized=true;
                dropNeighbor();
            } else {
                bool was=minimized;
                minimized=false;
                layout();
                if (was && running()) resumeClock();
                if (ready() && !animated()) SetTimer(hwnd,resizeTimer,110,nullptr);
            }
            return 0;
        case WM_DROPFILES: {
            HDROP drop=reinterpret_cast<HDROP>(wp);
            UINT n=DragQueryFileW(drop,0,nullptr,0);
            wstring file(n+1,L'\0');
            DragQueryFileW(drop,0,file.data(),n+1);
            DragFinish(drop);
            file.resize(n);
            open(file);
            return 0;
        }
        case imageReady: gotImage(); return 0;
        case copyReady: gotCopy(); return 0;
        case folderReady: gotFolder(); return 0;
        case neighborReady: gotNeighbor(); return 0;
        case lowMemory: dropNeighbor(); return 0;
        case WM_TIMER:
            if (wp==copyTimer && copied) { clearCopyFeedback(); labels(); }
            if (wp==idleTimer) hideBar();
            if (wp==prefetchTimer) prepareNeighbor();
            if (wp==animationTimer) tick();
            if (wp==loadingTimer) {
                KillTimer(hwnd,loadingTimer);
                if (loading) { showLoading=true; layout(); }
            }
            if (wp==resizeTimer) { KillTimer(hwnd,resizeTimer); sharpen(); }
            return 0;
        case WM_COMMAND:
            if (HIWORD(wp)==BN_CLICKED && LOWORD(wp)>0 && LOWORD(wp)<Action::count) {
                command(Action(LOWORD(wp))); return 0;
            }
            break;
        case WM_KEYDOWN:
            if ((wp==VK_DELETE || wp=='C' || wp==VK_OEM_COMMA) && (lp&(1L<<30))) return 0;
            if (key(wp)) return 0;
            break;
        case WM_ACTIVATE:
            if (LOWORD(wp)==WA_INACTIVE && menu) setMenu(false);
            break;
        case WM_LBUTTONDBLCLK:
            if (ready() && GET_Y_LPARAM(lp)<barTop && !menu) {
                if (view.fitted) view.zoom(1,GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
                else view.fit();
                changeView();
            }
            return 0;
        case WM_LBUTTONDOWN:
            keyboard=false;
            SetFocus(hwnd);
            if (menu) { setMenu(false); return 0; }
            if (ready() && view.movable() && GET_Y_LPARAM(lp)<barTop) {
                dragging=true;
                dragPoint={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
                SetCapture(hwnd);
            }
            mouseActivity();
            return 0;
        case WM_LBUTTONUP:
            if (dragging) { dragging=false; ReleaseCapture(); }
            return 0;
        case WM_CAPTURECHANGED: dragging=false; return 0;
        case WM_MOUSEMOVE: {
            POINT point{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            if (point.x==lastMouse.x && point.y==lastMouse.y) return 0;
            lastMouse=point;
            mouseActivity();
            if (dragging) {
                view.pan(point.x-dragPoint.x,point.y-dragPoint.y);
                dragPoint=point;
                changeView();
            }
            return 0;
        }
        case WM_SETCURSOR:
            if (LOWORD(lp)==HTCLIENT && ready() && view.movable() && !menu) {
                POINT cursor{};
                GetCursorPos(&cursor); ScreenToClient(hwnd,&cursor);
                if (cursor.y<barTop) {
                    SetCursor(LoadCursorW(nullptr,IDC_HAND));
                    return TRUE;
                }
            }
            break;
        case WM_MOUSEWHEEL: {
            POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd,&pt);
            if (!menu && pt.y<barTop) zoomBy(std::pow(1.2,GET_WHEEL_DELTA_WPARAM(wp)/120.0),pt.x,pt.y);
            return 0;
        }
        case WM_DESTROY:
            dropNeighbor();
            images.stop(); folders.stop(); neighbor.stop(); copies.stop();
            if (pressure) CloseHandle(pressure);
            fonts.release();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}

LRESULT CALLBACK windowProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    auto app=reinterpret_cast<App*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if (msg==WM_NCCREATE) {
        app=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        app->hwnd=hwnd;
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,LONG_PTR(app));
    }
    if (!app) return DefWindowProcW(hwnd,msg,wp,lp);
    return app->handle(msg,wp,lp);
}

int run(HINSTANCE instance,int show) {
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_STANDARD_CLASSES|ICC_WIN95_CLASSES};
    InitCommonControlsEx(&controls);
    auto cls=L"ImageViewer.Native.Window";
    WNDCLASSEXW wc{sizeof(wc)};
    wc.style=CS_DBLCLKS;
    wc.lpfnWndProc=windowProc;
    wc.hInstance=instance;
    wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));
    wc.hIconSm=static_cast<HICON>(LoadImageW(instance,MAKEINTRESOURCEW(1),IMAGE_ICON,
                                   GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED));
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.lpszClassName=cls;
    if (!RegisterClassExW(&wc)) return 1;
    App app;
    app.dpi=GetDpiForSystem();
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    int w=min(app.px(1120),int(work.right-work.left)*9/10);
    int h=min(app.px(780),int(work.bottom-work.top)*9/10);
    int argc=0;
    auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if (argv && argc>1) app.path=absolute(argv[1]);
    if (argv) LocalFree(argv);
    wstring title=app.path.empty() ? wstring(appName) : filename(app.path)+L"  —  "+appName;
    HWND hwnd=CreateWindowExW(0,cls,title.c_str(),WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        (work.left+work.right-w)/2,(work.top+work.bottom-h)/2,w,h,nullptr,nullptr,instance,&app);
    if (!hwnd) return 1;

    ShowWindow(hwnd,show);
    UpdateWindow(hwnd);
    MSG msg{};
    while (GetMessageW(&msg,nullptr,0,0)>0) {
        if (msg.message==WM_KEYDOWN && (msg.wParam==VK_DELETE || msg.wParam=='C' || msg.wParam==VK_OEM_COMMA) && (msg.lParam&(1L<<30))) continue;
        if (msg.message==WM_KEYDOWN && IsChild(hwnd,msg.hwnd) && app.key(msg.wParam)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return int(msg.wParam);
}
} // namespace iv

#ifndef VIEWER_TEST
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    auto hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    int code=iv::run(instance,show);
    if (SUCCEEDED(hr)) CoUninitialize();
    return code;
}
#endif
