#include "app.hpp"
#include "animations.hpp"
#include "long_paths.hpp"
#include <shellapi.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <cstdio>
#include <shlobj.h>
#include <map>

using namespace iv;
using Microsoft::WRL::ComPtr;
using std::wstring;

// Replace only the system clipboard transport and modal error UI. Exercise the
// actual preparation and ownership transfer without reading or replacing user data.
namespace {
std::map<UINT,ClipboardBlock> blocks;
DWORD sequence=1;
int errors{};
bool busy{},opened{};
BOOL testOpen(HWND hwnd) { return hwnd && !busy && !opened && (opened=true); }
BOOL testEmpty() {
    if (!opened) return FALSE;
    ++sequence;
    blocks.clear();
    return TRUE;
}
HANDLE testSet(UINT format,HANDLE block) {
    if (!opened || !block) return nullptr;
    blocks[format].reset(block);
    ++sequence;
    return block;
}
void testClose() { opened=false; }
DWORD testSequence() { return sequence; }
void testError(HWND,HINSTANCE,LPCWSTR,LPCWSTR,LPCWSTR,TASKDIALOG_COMMON_BUTTON_FLAGS,LPCWSTR,int*) { ++errors; }
} // namespace

#define OpenClipboard testOpen
#define EmptyClipboard testEmpty
#define SetClipboardData testSet
#define CloseClipboard testClose
#define GetClipboardSequenceNumber testSequence
#define TaskDialog testError
#include "../src/clipboard.cpp"
#undef TaskDialog
#undef GetClipboardSequenceNumber
#undef CloseClipboard
#undef SetClipboardData
#undef EmptyClipboard
#undef OpenClipboard

namespace {
int failures{};
#define EXPECT(expr) do { if (!(expr)) {printf("FAIL clipboard line %d: %s\n",__LINE__,#expr); ++failures;} } while (false)

template<class Done>
bool waitUntil(Done done) {
    auto end=GetTickCount64()+15000;
    while (!done()) {
        if (GetTickCount64()>=end) { EXPECT(false); return false; }
        MSG m{};
        if (PeekMessageW(&m,nullptr,0,0,PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        } else MsgWaitForMultipleObjects(0,nullptr,FALSE,20,QS_ALLINPUT);
    }
    return true;
}

struct Clipboard {
    HGLOBAL dib{};
    BITMAPV5HEADER* header{};
    Clipboard(int w,int h,const wstring& expectedFile) {
        EXPECT(!opened);
        dib=blocks[CF_DIBV5].get();
        if (dib) header=static_cast<BITMAPV5HEADER*>(GlobalLock(dib));
        EXPECT(header && header->bV5Size==sizeof(*header) && header->bV5Width==w && header->bV5Height==h &&
               header->bV5BitCount==32 && header->bV5AlphaMask==0xff000000 &&
               header->bV5SizeImage==DWORD(w*h*4) && GlobalSize(dib)>=sizeof(*header)+size_t(w)*h*4);
        auto files=static_cast<HDROP>(blocks[CF_HDROP].get());
        auto effect=blocks[RegisterClipboardFormatW(CFSTR_PREFERREDDROPEFFECT)].get();
        if (expectedFile.empty()) EXPECT(!files && !effect);
        else {
            auto preference=effect?static_cast<DWORD*>(GlobalLock(effect)):nullptr;
            EXPECT(preference && *preference==DROPEFFECT_COPY);
            if (preference) GlobalUnlock(effect);
            wchar_t path[32768]{};
            EXPECT(files && DragQueryFileW(files,0xffffffff,nullptr,0)==1 &&
                   DragQueryFileW(files,0,path,32768)==expectedFile.size() && expectedFile==path);
        }
    }
    ~Clipboard() {
        if (header) GlobalUnlock(dib);
    }
    uint32_t at(int x,int y) const {
        if (!header || x<0 || y<0 || x>=header->bV5Width || y>=header->bV5Height) return 0;
        auto pixels=reinterpret_cast<uint32_t*>(header+1);
        return pixels[(header->bV5Height-1-y)*header->bV5Width+x];
    }
    void checkBitmap() const {
        if (!header) return;
        auto dc=GetDC(nullptr);
        auto memory=CreateCompatibleDC(dc);
        auto bitmap=CreateDIBitmap(dc,reinterpret_cast<BITMAPINFOHEADER*>(header),CBM_INIT,header+1,
                                   reinterpret_cast<BITMAPINFO*>(header),DIB_RGB_COLORS);
        EXPECT(bitmap);
        if (bitmap) {
            auto old=SelectObject(memory,bitmap);
            EXPECT(GetPixel(memory,0,0)==RGB(255,0,0) && GetPixel(memory,0,99)==RGB(0,0,255));
            SelectObject(memory,old);
            DeleteObject(bitmap);
        }
        DeleteDC(memory);
        ReleaseDC(nullptr,dc);
    }
    void checkPng() const {
        HGLOBAL block=blocks[RegisterClipboardFormatW(L"PNG")].get();
        EXPECT(block);
        if (!block) return;
        ComPtr<IStream> stream;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> converter;
        uint32_t center{};
        WICRect rect{60,40,1,1};
        EXPECT(SUCCEEDED(CreateStreamOnHGlobal(block,FALSE,&stream)) &&
               SUCCEEDED(CoCreateInstance(CLSID_WICPngDecoder,nullptr,CLSCTX_INPROC_SERVER,
                                          IID_PPV_ARGS(decoder.GetAddressOf()))) &&
               SUCCEEDED(decoder->Initialize(stream.Get(),WICDecodeMetadataCacheOnLoad)) &&
               SUCCEEDED(decoder->GetFrame(0,&frame)) &&
               SUCCEEDED(CoCreateInstance(CLSID_WICDefaultFormatConverter,nullptr,CLSCTX_INPROC_SERVER,
                                          IID_PPV_ARGS(converter.GetAddressOf()))) &&
               SUCCEEDED(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppBGRA,
                                               WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)) &&
               SUCCEEDED(converter->CopyPixels(&rect,4,4,reinterpret_cast<BYTE*>(&center))) &&
               center==0x80ff5000);
    }
};
} // namespace


int testClipboard(App& app,const wstring& root) {
    auto load=[&](const wchar_t* name) {
        app.open(root+name);
        EXPECT(!IsWindowEnabled(app.button(copyImage)));
        waitUntil([&] { return !app.loading; });
        EXPECT(app.ready() && IsWindowEnabled(app.button(copyImage)));
    };
    auto shortcut=[&](bool control,LPARAM flags=1) {
        // SetKeyboardState is local to this hidden test thread's input queue.
        BYTE saved[256]{},keys[256]{};
        EXPECT(GetKeyboardState(saved));
        if (control) keys[VK_CONTROL]=0x80;
        EXPECT(SetKeyboardState(keys));
        app.handle(WM_KEYDOWN,'C',flags);
        EXPECT(SetKeyboardState(saved));
    };
    auto waitCopy=[&] {
        EXPECT(app.copying && !IsWindowEnabled(app.button(copyImage)));
        waitUntil([&] { return !app.copying; });
        EXPECT(app.copied && IsWindowEnabled(app.button(copyImage)));
        EXPECT(!wcscmp(app.buttons[copyImage].label,L"Copied"));
    };
    auto copy=[&] {
        SendMessageW(app.button(copyImage),BM_CLICK,0,0);
        waitCopy();
    };
    EXPECT(!IsWindowEnabled(app.button(copyImage)));
    shortcut(true);
    EXPECT(!app.copying && blocks.empty());
    load(L"صورة ٢.png");
    shortcut(false);
    EXPECT(!app.copying && blocks.empty());
    copy();
    {
        Clipboard clip(160,100,app.path);
        EXPECT(clip.at(0,0)==0xffff0000 && clip.at(159,99)==0xffffffff);
        clip.checkBitmap();
    }
    app.handle(WM_TIMER,copyTimer,0);
    EXPECT(!app.copied && !wcscmp(app.buttons[copyImage].label,L"Copy"));
    shortcut(true,(1L<<30)|1);
    EXPECT(!app.copying);
    app.command(rotate);
    app.view.zoom(24.0,100,100);
    app.view.pan(-70,50);
    shortcut(true);
    waitCopy();
    {
        Clipboard clip(100,160,L"");
        EXPECT(clip.at(0,0)==0xff0000ff && clip.at(99,0)==0xffff0000 && clip.at(0,159)==0xffffffff);
    }
    load((deepFolder+L"Frame10.png").c_str());
    copy();
    {
        Clipboard clip(160,100,root+deepFolder+L"Frame10.png");
        clip.checkBitmap();
    }
    load(L"alpha.png");
    app.command(background);
    copy();
    {
        Clipboard clip(120,80,app.path);
        EXPECT(clip.at(0,0)==0 && clip.at(60,40)==0x80ff5000);
        clip.checkPng();
    }
    load(L"portrait.webp");
    copy();
    {
        Clipboard clip(100,160,app.path);
        EXPECT(clip.at(0,0)==0xff0000ff && clip.at(99,0)==0xffff0000);
    }
    for (auto name:animations) {
        load((std::wstring(L"format-cases\\")+name).c_str());
        EXPECT(app.animated());
        if (!app.animated()) continue;
        if (!app.playing) app.command(play);
        auto first=app.image.pixels.data.front();
        waitUntil([&] { return !app.ready() || app.image.pixels.data.front()!=first; });
        EXPECT(app.ready());
        if (!app.ready()) continue;
        auto frame=app.image.pixels.data.front();
        shortcut(true);
        waitCopy();
        Clipboard clip(app.image.width,app.image.height,app.path);
        EXPECT(clip.at(0,0)==frame);
    }
    EXPECT(errors==0);

    // The original clipboard entry must survive invalid, busy and stale requests.
    DWORD before=sequence;
    app.open(root+L"damaged.jpg");
    waitUntil([&] { return !app.loading; });
    shortcut(true);
    EXPECT(app.failed() && !app.copying && !app.copied && sequence==before);
    load(L"four.bmp");
    busy=true;
    shortcut(true);
    waitUntil([&] { return !app.copying; });
    busy=false;
    EXPECT(errors==1 && !app.copied && sequence==before);
    shortcut(true);
    ++sequence;
    waitUntil([&] { return !app.copying; });
    EXPECT(errors==1 && !app.copied && sequence==before+1);

    load(L"standard\\Photo1.jpg");
    EXPECT(app.image.pixels.w<4000);
    app.image.fileId^=1;
    shortcut(true);
    waitUntil([&] { return !app.copying; });
    EXPECT(errors==2 && !app.copied && sequence==before+1);
    app.image.fileId^=1;
    auto start=GetTickCount64();
    copy();
    printf("12 MP copy %llu ms\n",GetTickCount64()-start);
    {
        Clipboard clip(4000,3000,app.path);
        EXPECT((clip.at(0,0)&255)>235 && (clip.at(1,0)&255)<20);
    }
    load(L"large.jpg");
    app.command(rotate);
    EXPECT(app.image.pixels.w<8000);
    start=GetTickCount64();
    shortcut(true);
    waitCopy();
    printf("48 MP rotated copy %llu ms\n",GetTickCount64()-start);
    {
        Clipboard clip(6000,8000,L"");
        for (int x:{0,5999}) for (int y:{0,7998}) {
            EXPECT((clip.at(x,y)&255)>235 && (clip.at(x,y+1)&255)<20);
        }
    }
    EXPECT(!opened && errors==2);
    blocks.clear();
    if (!failures) puts("Copy button, Ctrl+C, GDI bitmap, PNG, Unicode file, rotation, animation, full size and error cases passed");
    return failures;
}
