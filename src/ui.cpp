#include "style.hpp"
#include <dwmapi.h>
#include <windowsx.h>
#include <uxtheme.h>
#include <cmath>

namespace iv {
using std::wstring;
using std::max;
using std::min;

namespace style {
void fill(HDC dc,RECT r,COLORREF color) {
    SetDCBrushColor(dc,color);
    FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}
void rounded(HDC dc,RECT r,COLORREF color,int radius) {
    auto brush=SelectObject(dc,GetStockObject(DC_BRUSH));
    auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
    SetDCBrushColor(dc,color);
    RoundRect(dc,r.left,r.top,r.right+1,r.bottom+1,radius*2,radius*2);
    SelectObject(dc,brush); SelectObject(dc,pen);
}
void label(HDC dc,RECT r,HFONT font,COLORREF color,const wchar_t* s,UINT align) {
    auto old=SelectObject(dc,font);
    SetTextColor(dc,color);
    SetBkMode(dc,TRANSPARENT);
    DrawTextW(dc,s,-1,&r,align|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
    SelectObject(dc,old);
}
}

using namespace style;

namespace {
uint32_t rgb(COLORREF c) { return RGB(GetBValue(c),GetGValue(c),GetRValue(c)); }

LRESULT CALLBACK childProc(HWND child,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data) {
    auto& app=*reinterpret_cast<App*>(data);
    auto& b=app.buttons[id];
    if (msg==WM_MOUSEMOVE) {
        app.mouseActivity();
        if (!b.hot) {
            b.hot=true;
            TRACKMOUSEEVENT event{sizeof(event),TME_LEAVE,child,0};
            TrackMouseEvent(&event);
            InvalidateRect(child,nullptr,FALSE);
        }
    } else if (msg==WM_MOUSELEAVE) {
        b.hot=false;
        InvalidateRect(child,nullptr,FALSE);
    } else if (msg==WM_SETFOCUS || msg==WM_KILLFOCUS) {
        InvalidateRect(child,nullptr,FALSE);
    } else if (msg==WM_LBUTTONDOWN) {
        app.keyboard=false;
    } else if (msg==WM_MOUSEWHEEL) {
        return SendMessageW(app.hwnd,msg,wp,lp);
    }
    return DefSubclassProc(child,msg,wp,lp);
}

void setText(HWND control,const wstring& text) {
    wchar_t previous[512]{};
    GetWindowTextW(control,previous,512);
    if (text!=previous) SetWindowTextW(control,text.c_str());
}

wstring errorText(const Image& image) {
    switch (image.error) {
        case Error::missing: return L"The file is no longer available here.";
        case Error::codec: return L"The "+image.format+L" reader is unavailable. Reinstall Image Viewer or extract the entire ZIP.";
        case Error::tooLarge: return L"This picture is too large to open safely.";
        case Error::unsupported: return L"This file type isn’t supported.";
        case Error::changed: return L"The picture changed on disk. Open it again.";
        default: return L"This picture may be damaged.";
    }
}
}

void Fonts::release() {
    for (auto f:{normal,medium,small,title,symbol,large}) if (f) DeleteObject(f);
    *this={};
}

void App::initialize() {
    dpi=GetDpiForWindow(hwnd);
    images.start(hwnd,imageReady,decodeLoop);
    if (!path.empty()) {
        // Start decoding in parallel with creation of the toolbar.
        RECT r{};
        GetClientRect(hwnd,&r);
        needScan=loading=true;
        images.submit({{path,int(r.right),std::max(1,int(r.bottom)-px(56))},Kind::open});
        SetTimer(hwnd,loadingTimer,140,nullptr);
    }
    tooltip=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,
                             0,0,0,0,hwnd,nullptr,nullptr,nullptr);
    SendMessageW(tooltip,TTM_SETDELAYTIME,TTDT_INITIAL,400);
    auto add=[&](Action id,const wchar_t* name,const wchar_t* tip,const wchar_t* glyph,
                 const wchar_t* text=nullptr,const wchar_t* key=nullptr) {
        HWND h=CreateWindowExW(0,L"BUTTON",name,WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,
                               0,0,0,0,hwnd,reinterpret_cast<HMENU>(INT_PTR(id)),nullptr,nullptr);
        buttons[id]={h,name,tip,glyph,text,key};
        SetWindowSubclass(h,childProc,id,reinterpret_cast<DWORD_PTR>(this));
        TOOLINFOW ti{sizeof(ti)};
        ti.uFlags=TTF_IDISHWND|TTF_SUBCLASS;
        ti.hwnd=hwnd;
        ti.uId=UINT_PTR(h);
        ti.lpszText=const_cast<wchar_t*>(tip);
        SendMessageW(tooltip,TTM_ADDTOOLW,0,reinterpret_cast<LPARAM>(&ti));
    };
    add(openMain,L"Open image",L"Open image (Ctrl+O)",L"\xe8e5",L"Open image");
    add(retry,L"Retry",L"Try opening this picture again",L"\xe72c",L"Retry");
    add(openBar,L"Open image",L"Open image (Ctrl+O)",L"\xe8e5",L"Open");
    add(copyImage,L"Copy image",L"Copy image (Ctrl+C)",L"\xe8c8",L"Copy");
    add(trash,L"Delete",L"Move to Recycle Bin (Delete)",L"\xe74d",L"Delete");
    add(previous,L"Previous image",L"Previous image (Left arrow)",L"\xe76b");
    add(next,L"Next image",L"Next image (Right arrow)",L"\xe76c");
    add(play,L"Play",L"Play (Space)",L"\xe768",L"Play");
    add(minus,L"Zoom out",L"Zoom out (Ctrl+Minus)",L"\xe738");
    add(plus,L"Zoom in",L"Zoom in (Ctrl+Plus)",L"\xe710");
    add(fit,L"Fit",L"Fit to window (Ctrl+0)",L"\xe9a6",L"Fit");
    add(actual,L"Actual size, 100 percent",L"Actual size (Ctrl+1)",nullptr,L"100%");
    add(fullscreen,L"Full screen",L"Full screen (F11)",L"\xe740");
    add(settingsHome,L"Settings",L"Settings and app updates (Ctrl+,)",L"\xe713",L"Settings");
    add(more,L"More",L"More actions",L"\xe712",L"More");
    add(openMenu,L"Open image",L"Open image (Ctrl+O)",L"\xe8e5",L"Open image",L"Ctrl+O");
    add(rotate,L"Rotate view",L"Rotate clockwise for this visit (Ctrl+R)",L"\xe7ad",L"Rotate view",L"Ctrl+R");
    add(details,L"File details",L"File details (Ctrl+I)",L"\xe946",L"File details",L"Ctrl+I");
    add(background,L"Solid background",L"Replace checkerboard with a solid background",L"\xe790",L"Solid background");
    add(reveal,L"Show in folder",L"Select the picture in File Explorer",L"\xe8b7",L"Show in folder");
    add(restorePrompt,L"Restore delete prompt",L"Ask for confirmation before moving pictures to the Recycle Bin",L"\xe7a7",L"Restore delete prompt");
    add(settings,L"Settings",L"Settings and app updates (Ctrl+,)",L"\xe713",L"Settings",L"Ctrl+,");
    add(shortcuts,L"Shortcuts",L"Keyboard shortcuts (F1)",L"\xe765",L"Shortcuts",L"F1");
    auto text=[&] {
        return CreateWindowExW(0,L"STATIC",L"",WS_CHILD|SS_CENTER|SS_CENTERIMAGE|SS_NOPREFIX|SS_ENDELLIPSIS,
                               0,0,0,0,hwnd,nullptr,nullptr,nullptr);
    };
    zoomText=text(); positionText=text(); statusText=text();
    appearance();
    DragAcceptFiles(hwnd,TRUE);

}

Theme style::currentTheme() {
    Theme theme{};
    HIGHCONTRASTW hc{sizeof(hc)};
    bool high=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0) && (hc.dwFlags&HCF_HIGHCONTRASTON);
    auto sys=GetSysColor;
    if (high) {
        auto bg=sys(COLOR_WINDOW), fg=sys(COLOR_WINDOWTEXT), hl=sys(COLOR_HIGHLIGHT);
        theme={bg,bg,fg,hl,hl,fg,fg,sys(COLOR_GRAYTEXT),hl,sys(COLOR_HIGHLIGHTTEXT),hl,bg,fg,true};
    } else {
        theme={RGB(22,23,26),RGB(34,35,39),RGB(57,59,64),RGB(53,55,61),RGB(65,67,74),
               RGB(245,246,249),RGB(194,198,207),RGB(109,112,122),RGB(130,195,255),
               RGB(9,35,57),RGB(45,66,88),RGB(42,43,48),RGB(255,195,119),false};
    }
    return theme;
}

Fonts style::makeFonts(UINT dpi,int titleSize,int largeIconSize) {
    auto make=[&](int size,int weight=400,bool icon=false) {
        return CreateFontW(-MulDiv(size,dpi,96),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,icon?L"Segoe Fluent Icons":L"Segoe UI");
    };
    return {make(14),make(14,600),make(13),make(titleSize,600),make(16,400,true),make(largeIconSize,400,true)};
}

void App::appearance() {
    theme=currentTheme();
    BOOL animations=TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animations,0);
    reduced=!animations;
    if (reduced && playing) { playing=false; pauseClock(); }
    BOOL dark=!theme.contrast;
    DwmSetWindowAttribute(hwnd,20,&dark,sizeof(dark));
    auto old=fonts;
    fonts=makeFonts(dpi);
    for (auto h:{positionText,zoomText,statusText})
        SendMessageW(h,WM_SETFONT,WPARAM(h==statusText?fonts.title:fonts.small),TRUE);
    old.release();
    dirty=true;
    layout();
}

void App::labels() {
    auto dynamic=[&](Action id,const wchar_t* name,const wchar_t* key,const wchar_t* glyph,const wchar_t* text) {
        auto& b=buttons[id];
        if (b.tip!=key) {
            b.tip=key;
            TOOLINFOW ti{sizeof(ti)};
            ti.uFlags=TTF_IDISHWND|TTF_SUBCLASS;
            ti.hwnd=hwnd; ti.uId=UINT_PTR(b.window); ti.lpszText=const_cast<wchar_t*>(key);
            SendMessageW(tooltip,TTM_UPDATETIPTEXTW,0,reinterpret_cast<LPARAM>(&ti));
        }
        b.glyph=glyph; b.label=text;
        if (b.name!=name) {
            b.name=name;
            setText(b.window,name);
            InvalidateRect(b.window,nullptr,FALSE);
        }
    };
    if (full) dynamic(fullscreen,L"Exit full screen",L"Exit full screen (F11)",L"\xe73f",L"Exit full screen");
    else dynamic(fullscreen,L"Full screen",L"Full screen (F11)",L"\xe740",nullptr);
    if (copying) dynamic(copyImage,L"Copying image",L"Copying image…",L"\xe823",L"Copying");
    else if (copied) dynamic(copyImage,L"Image copied",L"Image copied to the clipboard",L"\xe73e",L"Copied");
    else dynamic(copyImage,L"Copy image",L"Copy image (Ctrl+C)",L"\xe8c8",L"Copy");
    if (playing) dynamic(play,L"Pause",L"Pause (Space)",L"\xe769",L"Pause");
    else dynamic(play,L"Play",L"Play (Space)",L"\xe768",L"Play");
    if (solid) dynamic(background,L"Checkerboard background",L"Show transparency as checks",L"\xe790",L"Checkerboard background");
    else dynamic(background,L"Solid background",L"Replace checkerboard with a solid background",L"\xe790",L"Solid background");
    wstring position=listing.index>=0 ? std::to_wstring(listing.index+1)+L" of "+std::to_wstring(listing.names.size()):L"…";
    setText(positionText,position);
    wchar_t percent[32]{};
    if (ready()) {
        double value=view.scale*100;
        if (value<10) swprintf(percent,32,L"%.1f%%",value);
        else swprintf(percent,32,L"%.0f%%",value);
    }
    if (!loading || !preview || showLoading) setText(zoomText,percent);
    setText(statusText,empty()?L"Drop a picture here":failed()?errorText(image):L"");
}

void App::refresh() {
    labels();
    auto enable=[&](Action id,bool state) {
        if (bool(IsWindowEnabled(button(id)))!=state) {
            if (!state && GetFocus()==button(id)) SetFocus(hwnd);
            EnableWindow(button(id),state);
        }
    };
    enable(copyImage,ready() && !copying);
    enable(trash,canRecycle());
    enable(previous,listing.index>0);
    enable(next,listing.index>=0 && listing.index+1<int(listing.names.size()));
    for (auto id:{fit,actual,rotate,minus,plus}) enable(id,ready());
    enable(details,!empty() && !loading);
    enable(reveal,!empty() && localPath(path));
    for (auto id:{fit,actual}) InvalidateRect(button(id),nullptr,FALSE);
}

void App::layout() {
    RECT client{};
    GetClientRect(hwnd,&client);
    width=client.right; height=client.bottom;
    if (width<=0 || height<=0 || !statusText) return;
    barTop=toolbar() ? max(1,height-px(56)) : height;
    if (width!=view.width || barTop!=view.height) {
        view.viewport(width,barTop);
        dirty=true;
    }
    centerY=barTop/2;
    std::array<RECT,Action::count> places{};
    auto place=[&](Action id,int x,int y,int w,int h,bool compact=false) {
        places[id]={x,y,x+w,y+h};
        buttons[id].compact=compact;
    };
    int middle=centerY+px(48);
    if (empty() && !menu) {
        place(openMain,(width-px(166))/2,middle,px(166),px(42));
        if (!toolbar()) place(settingsHome,width-px(122),px(14),px(108),px(36));
    }
    else if (failed() && !menu) {
        bool again=image.error==Error::missing;
        int start=(width-px(again?252:148))/2;
        if (again) place(retry,start,middle,px(94),px(38));
        place(openMain,start+px(again?104:0),middle,px(148),px(38));
    }
    dividers.clear();
    positionRect=zoomRect={};
    if (toolbar()) {
        int y=barTop+px(10), h=px(36);
        bool compact=width<px((full?1030:920)+(animated()?92:0));
        bool tight=width<px(740);
        int icon=px(tight?28:38), gap=px(tight?1:4), end=width-px(12);
        auto right=[&](Action id,int w,bool small) {
            end-=w; place(id,end,y,w,h,small); end-=gap;
        };
        right(more,compact?icon:px(80),compact);
        right(fullscreen,full && !compact?px(146):icon,compact);
        int start=px(12);
        if (!empty() && width>=px(580)) {
            int openW=compact?icon:px(82);
            place(openBar,start,y,openW,h,compact);
            start+=openW+gap;
        }
        if (!empty()) {
            int copyW=compact?icon:px(94);
            place(copyImage,start,y,copyW,h,compact);
            start+=copyW+gap;
            int deleteW=compact?icon:px(86);
            place(trash,start,y,deleteW,h,compact);
            start+=deleteW+gap;
            int positionW=px(listing.names.size()>9999?100:listing.names.size()>999?86:68);
            int zoomW=px(tight?52:54), fitW=compact?icon:px(60), actualW=px(tight?48:60);
            int space=px(tight?8:23), playback=animated()?(compact?icon:px(88))+gap:0;
            int total=4*icon+positionW+zoomW+fitW+actualW+2*space+gap+playback;
            int x=max(start,min(end-total,(width-total)/2));
            auto item=[&](Action id,int length,bool small=false) {
                place(id,x,y,length,h,small); x+=length;
            };
            auto split=[&] { dividers.push_back(x+space/2); x+=space; };
            item(previous,icon);
            positionRect={x,y,x+positionW,y+h}; x+=positionW;
            item(next,icon);
            if (playback) { x+=gap; item(play,playback-gap,compact); }
            if (ready() || loading) {
                split(); item(minus,icon);
                zoomRect={x,y,x+zoomW,y+h}; x+=zoomW;
                item(plus,icon); split(); item(fit,fitW,compact); x+=gap; item(actual,actualW);
            }
        }
    }
    int rows=shortcuts-openMenu+1-int(!offerRestore);
    int row=min(px(39),max(px(26),(barTop-px(30))/rows));
    menuRect={width-px(292),barTop-px(20)-rows*row,width-px(12),barTop-px(8)};
    if (menu) {
        int y=menuRect.top+px(6);
        for (int id=openMenu;id<=shortcuts;++id) {
            if (id==restorePrompt && !offerRestore) continue;
            place(Action(id),menuRect.left+px(6),y,px(268),row);
            y+=row;
        }
    }
    auto move=[&](HWND control, RECT r) {
        if (r.right<=r.left) {
            if (GetFocus()==control) SetFocus(hwnd);
            ShowWindow(control,SW_HIDE);
        } else SetWindowPos(control,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,
                            SWP_NOACTIVATE|SWP_NOZORDER|SWP_SHOWWINDOW);
    };
    for (int i=1;i<Action::count;++i) move(button(Action(i)),places[i]);
    move(positionText,positionRect); move(zoomText,zoomRect);
    int titleTop=centerY+px(empty()?-11:-24);
    move(statusText,!menu && (empty()||failed())?RECT{px(12),titleTop,width-px(12),titleTop+px(36)}:RECT{});
    refresh();
    InvalidateRect(hwnd,nullptr,FALSE);
}


void App::drawButton(const DRAWITEMSTRUCT& draw) {
    auto id=Action(draw.CtlID);
    if (id<=none || id>=Action::count) return;
    auto& b=buttons[id];
    bool primary=id==openMain, popup=id>=openMenu;
    bool down=draw.itemState&ODS_SELECTED, disabled=draw.itemState&ODS_DISABLED;
    bool selected=(id==fit && view.fitted && ready()) || (id==actual && !view.fitted && view.scale==1.0)
                  || (id==more && menu);
    bool hovered=(b.hot || down) && !disabled;
    auto& c=theme;
    auto r=draw.rcItem;
    HDC dc=draw.hDC;
    COLORREF bg=popup?c.menu:(primary || id==retry || id==settingsHome)?c.canvas:c.bar;
    fill(dc,r,bg);
    bool focus=GetFocus()==draw.hwndItem && keyboard;
    if (focus) {
        rounded(dc,r,c.text,px(8));
        InflateRect(&r,-px(2),-px(2));
    }
    COLORREF face=primary ? style::primary(c,down,hovered)
                     :down?c.press:hovered?c.hover:selected?c.selected:id==retry?c.edge:bg;
    COLORREF fg=disabled ? c.muted : primary?c.ink:selected?c.accent:c.text;
    if (id==copyImage && copied && !c.contrast) fg=c.accent;
    if (id==trash && hovered && !c.contrast) { face=deleteFace; fg=deleteInk; }
    if (c.contrast && (primary || selected || hovered)) { face=c.accent; fg=c.ink; }
    rounded(dc,r,face,px(6));
    auto text=b.compact?nullptr:b.label;
    int w=r.right-r.left;
    if (popup) {
        auto box=r; box.left+=px(6); box.right=box.left+px(32);
        label(dc,box,fonts.symbol,fg,b.glyph);
        box=r; box.left+=px(43); box.right-=px(9);
        if (b.key) {
            label(dc,box,fonts.small,disabled?c.muted:c.contrast?fg:c.secondary,b.key,DT_RIGHT);
            box.right-=px(58);
        }
        label(dc,box,fonts.normal,fg,text,DT_LEFT);
    } else if (text && b.glyph) {
        auto font=primary?fonts.medium:fonts.normal;
        auto old=SelectObject(dc,font);
        SIZE size{};
        GetTextExtentPoint32W(dc,text,int(wcslen(text)),&size);
        SelectObject(dc,old);
        int x=r.left+(w-size.cx-px(24))/2;
        label(dc,{x,r.top,x+px(18),r.bottom},fonts.symbol,fg,b.glyph);
        label(dc,{x+px(24),r.top,r.right,r.bottom},font,fg,text,DT_LEFT);
    } else {
        label(dc,r,text?fonts.normal:fonts.symbol,fg,text?text:b.glyph);
    }
}

void App::paint() {
    PAINTSTRUCT ps{};
    auto dc=BeginPaint(hwnd,&ps);
    paintContent(dc,ps.rcPaint);
    EndPaint(hwnd,&ps);
}

void App::paintContent(HDC dc, RECT invalidated) {
    auto& c=theme;
    RECT canvas{0,0,width,barTop};
    RECT invalid{};
    if (IntersectRect(&invalid,&canvas,&invalidated)) {
        if (ready() || (loading && preview && !showLoading)) {
            if (dirty && ready()) {
                auto& src=detail && detail->region.contains(view.visible()) ? *detail : image;
                auto a=solid || c.contrast ? rgb(c.canvas):0x414349;
                auto b=solid || c.contrast ? rgb(c.canvas):0x303238;
                view.render(surface,src.pixels,src.region,a,b,max(1,px(10)),
                            image.format==L"JPEG",detailPending && !detail);
                dirty=false;
            }
            int x=max(0,view.left), y=max(0,view.top);
            int save=SaveDC(dc);
            ExcludeClipRect(dc,x,y,x+surface.w,y+surface.h);
            fill(dc,canvas,c.canvas);
            RestoreDC(dc,save);
            BITMAPINFO info{};
            auto& head=info.bmiHeader;
            head.biSize=sizeof(head);
            head.biWidth=surface.w; head.biHeight=-surface.h; head.biPlanes=1; head.biBitCount=32;
            SetDIBitsToDevice(dc,x,y,surface.w,surface.h,0,0,0,surface.h,surface.data.data(),&info,DIB_RGB_COLORS);
        } else {
            fill(dc,canvas,c.canvas);
            if (empty() && !menu) {
                int n=px(100);
                HICON icon=static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1),
                                                        IMAGE_ICON,n,n,LR_SHARED));
                DrawIconEx(dc,(width-n)/2,centerY-px(127),icon,n,n,0,nullptr,DI_NORMAL);
                label(dc,{0,centerY+px(100),width,centerY+px(124)},fonts.small,c.secondary,L"or press Ctrl+O");
            } else if (failed()) {
                label(dc,{0,centerY-px(90),width,centerY-px(34)},fonts.large,c.error,L"\xe7ba");
                label(dc,{px(30),centerY+px(12),width-px(30),centerY+px(36)},
                      fonts.normal,c.secondary,filename(path).c_str());
            } else if (showLoading) {
                label(dc,canvas,fonts.normal,c.secondary,L"Opening image…");
            }
        }
        if (menu) {
            auto r=menuRect;
            rounded(dc,r,c.edge,px(10));
            InflateRect(&r,-1,-1);
            rounded(dc,r,c.menu,px(9));
        }
    }
    if (toolbar() && invalidated.bottom>barTop) {
        fill(dc,{0,barTop,width,height},c.bar);
        fill(dc,{0,barTop,width,barTop+1},c.edge);
        for (int x:dividers) fill(dc,{x,barTop+px(17),x+1,barTop+px(39)},c.edge);
    }
}

void App::setMenu(bool visible) {
    if (menu==visible) return;
    menu=visible;
    offerRestore=menu && skipsDeletePrompt();
    layout();
    if (menu) {
        keyboard=true;
        SetFocus(button(openMenu));
    } else {
        SetFocus(keyboard?button(more):hwnd);
        mouseActivity();
    }
    InvalidateRect(button(more),nullptr,FALSE);
}

void App::focusStep(int direction) {
    if (hidden) { hidden=false; layout(); }
    keyboard=true;
    int first=menu?openMenu:openMain, last=menu?shortcuts:more;
    int idx=GetDlgCtrlID(GetFocus());
    if (idx<first || idx>last) idx=direction>0?last:first;
    for (int j=0;j<=last-first;++j) {
        idx+=direction;
        if (idx<first) idx=last;
        if (idx>last) idx=first;
        HWND h=button(Action(idx));
        if (IsWindowVisible(h) && IsWindowEnabled(h)) {
            SetFocus(h);
            InvalidateRect(h,nullptr,FALSE);
            break;
        }
    }
}

} // namespace iv
