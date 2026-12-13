// Isolated native dialog exercise. It runs the real modal on a dummy App
// without opening, deleting or changing a picture or any preference.
#include "app.hpp"
#include <wincodec.h>
#include <wrl/client.h>
#include <cstdio>

namespace {
enum class Case { confirm, remember, cancel, close, escape, contrast };
constexpr UINT_PTR probeTimer=919;
Case scenario{};
int failures{};
UINT requestedDpi{};
DLGPROC original{};
void inspect(HWND hwnd);

#define CHECK_DIALOG(test) do { if (!(test)) { ++failures; printf("Failed at %d: %s\n",__LINE__,#test); } } while(false)

INT_PTR CALLBACK probe(HWND window,UINT message,WPARAM wp,LPARAM lp) {
    if (message==WM_INITDIALOG) {
        auto result=original(window,message,wp,lp);
        SetWindowPos(window,nullptr,-32000,-32000,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER);
        if (!SetTimer(window,probeTimer,75,nullptr)) EndDialog(window,IDCANCEL);
        return result;
    }
    if (message==WM_TIMER && wp==probeTimer) {
        KillTimer(window,probeTimer);
        inspect(window);
        return TRUE;
    }
    if (message==WM_TIMER && wp==probeTimer+1) {
        ++failures;
        EndDialog(window,IDCANCEL);
        return TRUE;
    }
    return original(window,message,wp,lp);
}

INT_PTR testDialog(HINSTANCE instance,LPCWSTR resource,HWND owner,DLGPROC callback,LPARAM data) {
    original=callback;
    return DialogBoxParamW(instance,resource,owner,probe,data);
}
} // namespace

#define DialogBoxParamW testDialog
#include "../src/delete_dialog.cpp"
#undef DialogBoxParamW

namespace {
using Microsoft::WRL::ComPtr;
using namespace iv;

bool encode(HBITMAP source,const wchar_t* file) {
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmap> bitmap;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromFilename(file,GENERIC_WRITE)) ||
        FAILED(factory->CreateBitmapFromHBITMAP(source,nullptr,WICBitmapIgnoreAlpha,&bitmap)) ||
        FAILED(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder)) ||
        FAILED(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache)) ||
        FAILED(encoder->CreateNewFrame(&frame,nullptr)) || FAILED(frame->Initialize(nullptr))) return false;
    return SUCCEEDED(frame->WriteSource(bitmap.Get(),nullptr)) && SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit());
}

void capture(HWND window,const wchar_t* file) {
    RECT r{};
    GetClientRect(window,&r);
    auto screen=GetDC(window);
    auto dc=CreateCompatibleDC(screen);
    auto bitmap=CreateCompatibleBitmap(screen,r.right,r.bottom);
    auto old=SelectObject(dc,bitmap);
    SendMessageW(window,WM_PRINTCLIENT,WPARAM(dc),PRF_CLIENT);
    for (auto id:iv::controls) {
        auto item=GetDlgItem(window,id);
        RECT child{};
        GetWindowRect(item,&child);
        MapWindowPoints(nullptr,window,reinterpret_cast<POINT*>(&child),2);
        CHECK_DIALOG(child.left>=0 && child.top>=0 && child.right<=r.right && child.bottom<=r.bottom);
        int state=SaveDC(dc);
        SetViewportOrgEx(dc,child.left,child.top,nullptr);
        IntersectClipRect(dc,0,0,child.right-child.left,child.bottom-child.top);
        SendMessageW(item,WM_PRINTCLIENT,WPARAM(dc),PRF_CLIENT);
        RestoreDC(dc,state);
    }
    SelectObject(dc,old);
    CHECK_DIALOG(encode(bitmap,file));
    DeleteObject(bitmap);
    DeleteDC(dc);
    ReleaseDC(window,screen);
}

void inspect(HWND window) {
    auto dialog=reinterpret_cast<iv::DeleteDialog*>(GetWindowLongPtrW(window,DWLP_USER));
    CHECK_DIALOG(dialog);
    if (!dialog) { EndDialog(window,IDCANCEL); return; }
    if (requestedDpi!=dialog->dpi) dialog->layout(requestedDpi);
    SetWindowPos(window,nullptr,-32000,-32000,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER);
    auto yes=GetDlgItem(window,IDYES);
    auto check=GetDlgItem(window,IDC_REMEMBER);
    RECT client{};
    GetClientRect(window,&client);
    CHECK_DIALOG(client.right==dialog->px(iv::dialogWidth) && client.bottom==dialog->px(iv::dialogHeight));
    auto text=[&](int id) {
        wchar_t value[512]{};
        GetDlgItemTextW(window,id,value,512);
        return std::wstring(value);
    };
    CHECK_DIALOG(GetFocus()==yes);
    CHECK_DIALOG(text(IDYES)==L"Confirm Delete" && text(IDCANCEL)==L"Cancel");
    CHECK_DIALOG(text(IDC_REMEMBER)==L"Don't show this again");
    CHECK_DIALOG(text(IDC_IMAGE_NAME)==dialog->name && text(IDC_LOCATION)==dialog->directory);
    CHECK_DIALOG((GetWindowLongW(yes,GWL_STYLE)&BS_TYPEMASK)==BS_DEFPUSHBUTTON);
    CHECK_DIALOG(LOWORD(SendMessageW(window,DM_GETDEFID,0,0))==IDYES);
    CHECK_DIALOG(IsDlgButtonChecked(window,IDC_REMEMBER)==BST_UNCHECKED);
    CHECK_DIALOG(GetNextDlgTabItem(window,yes,FALSE)==GetDlgItem(window,IDCANCEL));
    CHECK_DIALOG(GetNextDlgTabItem(window,GetDlgItem(window,IDCANCEL),FALSE)==check);
    if (scenario==Case::remember || scenario==Case::escape || scenario==Case::contrast) {
        SendMessageW(check,BM_CLICK,0,0);
        CHECK_DIALOG(IsDlgButtonChecked(window,IDC_REMEMBER)==BST_CHECKED);
        SetFocus(yes);
    }
    if (scenario==Case::contrast) {
        auto black=RGB(0,0,0),white=RGB(255,255,255),accent=RGB(255,255,0);
        dialog->theme={black,black,white,accent,accent,white,white,white,accent,black,accent,black,white,true};
    }
    const wchar_t* images[]={L".build\\delete-100.png",L".build\\delete-150.png",L".build\\delete-200.png",
        L".build\\delete-error.png",L".build\\delete-long.png",L".build\\delete-contrast.png"};
    capture(window,images[int(scenario)]);
    SetTimer(window,probeTimer+1,1000,nullptr);
    if (scenario==Case::cancel) SendMessageW(GetDlgItem(window,IDCANCEL),BM_CLICK,0,0);
    else if (scenario==Case::close) SendMessageW(GetDlgItem(window,IDC_DISMISS),BM_CLICK,0,0);
    else PostMessageW(yes,WM_KEYDOWN,scenario==Case::escape?VK_ESCAPE:VK_RETURN,1);
}

void syntheticPicture(App& app) {
    auto& im=app.image;
    im.width=640; im.height=480; im.region={0,0,640,480};
    im.pixels.resize(640,480);
    app.view.viewport(800,640);
    app.view.reset(640,480,1);
    for (int y=0;y<480;++y) for (int x=0;x<640;++x) {
        int r=72+y/3, g=111+y/4, b=194+y/10;
        if ((x-440)*(x-440)+(y-140)*(y-140)<2500) {r=255;g=235;b=183;}
        if (y>180+std::abs(x-195)*.47) {r=82;g=112;b=169;}
        if (y>200+std::abs(x-495)*.32) {r=47;g=77;b=126;}
        if (y>320) {r=104;g=170;b=210;}
        if (y>362+x*.34 || y>395+(640-x)*.21) {r=17;g=53;b=70;}
        im.pixels.data[y*640+x]=0xff000000u|uint32_t(r<<16|g<<8|b);
    }
}
} // namespace

int wmain() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX common{sizeof(common),ICC_STANDARD_CLASSES|ICC_WIN95_CLASSES};
    InitCommonControlsEx(&common);
    for (Case mode:{Case::confirm,Case::remember,Case::cancel,Case::close,Case::escape,Case::contrast}) {
        scenario=mode;
        requestedDpi=mode==Case::remember?144:mode==Case::cancel?192:96;
        App app;
        if (mode!=Case::close) syntheticPicture(app);
        if (mode==Case::cancel) app.view.rotate();
        auto path=mode==Case::escape?
            L"D:\\Pictures\\Travel\\December 2026\\Family trips\\Winter collection\\صور الرحلة\\The lake at sunrise with mountains in the background 003 - original.jpeg":
            L"D:\\Pictures\\Travel\\Lake at sunrise.jpg";
        BOOL remember=FALSE;
        bool confirmed=confirmRecycle(app,path,remember);
        bool yes=mode==Case::confirm || mode==Case::remember || mode==Case::contrast;
        CHECK_DIALOG(confirmed==yes);
        CHECK_DIALOG(bool(remember)==(mode==Case::remember || mode==Case::contrast));
        printf("Case %d, %u dpi, accepted %d, opt-out %d, failures %d\n",int(mode),requestedDpi,confirmed,remember,failures);
    }
    CoUninitialize();
    return failures?1:0;
}
