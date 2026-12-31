// Exercise the real App, workers and renderer in a private hidden test window.
// No input is injected into the desktop. Timings end at the GDI memory DC,
// not at physical display scanout.
#include "app.hpp"
#include "formats.hpp"
#include "animations.hpp"
#include "long_paths.hpp"
#include <fstream>
#include <psapi.h>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <numeric>

extern int deletePrompts, invalidPrompts, recycleAttempts, dialogChoice;
extern BOOL checkSkip;
extern bool cancelShell;
int testClipboard(iv::App& app,const std::wstring& root);
namespace iv { LRESULT CALLBACK windowProc(HWND,UINT,WPARAM,LPARAM); }

namespace {
using namespace iv;
using Clock = std::chrono::steady_clock;
using std::wstring;
using std::vector;
int failures{};
#define EXPECT(expr) do{ if (!(expr)) {printf("FAIL line %d: %s\n",__LINE__,#expr);++failures;} }while(false)
double ms(Clock::time_point start) {
    return std::chrono::duration<double,std::milli>(Clock::now()-start).count();
}
double p95(vector<double> v) {
    std::sort(v.begin(),v.end());
    return v[size_t(std::ceil(v.size()*0.95))-1];
}
double memory() {
    PROCESS_MEMORY_COUNTERS_EX m{};
    GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m),sizeof(m));
    return m.PrivateUsage/1048576.;
}
double cpu() {
    FILETIME born,exit,k,u;
    GetProcessTimes(GetCurrentProcess(),&born,&exit,&k,&u);
    return ((uint64_t(k.dwHighDateTime)<<32)+k.dwLowDateTime+(uint64_t(u.dwHighDateTime)<<32)+u.dwLowDateTime)/10000.;
}
uint64_t reads() {
    IO_COUNTERS io{};
    GetProcessIoCounters(GetCurrentProcess(),&io);
    return io.ReadOperationCount;
}
template<typename Predicate>
void pump(Predicate done,DWORD timeout=8000) {
    auto start=Clock::now();
    while (!done()) {
        MSG msg{};
        while (PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
            TranslateMessage(&msg); DispatchMessageW(&msg);
            if (done()) return;
        }
        if (ms(start)>timeout) { printf("FAIL message loop timeout\n"); ++failures; return; }
        MsgWaitForMultipleObjects(0,nullptr,FALSE,30,QS_ALLINPUT);
    }
}
void settle(int delay) {
    auto start=Clock::now();
    while (ms(start)<delay) {
        MSG msg{};
        while (PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
        double left=delay-ms(start);
        if (left>0) MsgWaitForMultipleObjects(0,nullptr,FALSE,DWORD(std::ceil(left)),QS_ALLINPUT);
    }
}

struct Bench {
    App app;
    HDC dc{};
    HBITMAP bitmap{};
    HGDIOBJ saved{};
    wstring root;
    Bench(const wchar_t* initial=nullptr) {
        root=std::filesystem::absolute(L".build\\fixtures").wstring()+L"\\";
        if (initial) app.path=root+initial;
        auto instance=GetModuleHandleW(nullptr);
        WNDCLASSW wc{};
        wc.lpszClassName=L"Viewer.TestWindow"; wc.lpfnWndProc=iv::windowProc; wc.hInstance=instance;
        RegisterClassW(&wc);
        auto window=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,wc.lpszClassName,L"Viewer tests",
             WS_POPUP|WS_CLIPCHILDREN,0,0,1920,1080,nullptr,nullptr,instance,&app);
        if (!window) throw std::runtime_error("test window");
        auto screen=GetDC(nullptr);
        dc=CreateCompatibleDC(screen);
        bitmap=CreateCompatibleBitmap(screen,1920,1080);
        saved=SelectObject(dc,bitmap);
        ReleaseDC(nullptr,screen);
        app.layout();
    }
    ~Bench() {
        SelectObject(dc,saved); DeleteObject(bitmap); DeleteDC(dc);
        auto start=Clock::now();
        DestroyWindow(app.hwnd);
        printf("Close window and join workers %.2f ms\n",ms(start));
    }
    void paint() {
        app.paintContent(dc,{0,0,app.width,app.height});
        GdiFlush();
    }
    void waitImage() {
        pump([&]{return !app.loading;});
        paint();
    }
    void waitList() {
        pump([&]{return app.listing.index>=0;});
    }
    void file(const wstring& relative) {
        app.open(root+relative);
        waitImage();
    }
    // Read-only diagnostic for a supplied folder. Never log filenames, copy
    // images to the system clipboard or run the fixture modification tests.
    void browse(const wstring& initial,int expected) {
        app.reduced=true;
        app.open(initial);
        waitImage();
        waitList();
        const auto& list=app.listing;
        printf("Selection %d of %zu, %zu characters, ready=%d\n",
               list.index+1,list.names.size(),app.path.size(),int(app.ready()));
        EXPECT(expected>0 && int(list.names.size())==expected && list.index>=0);
        if (expected<=0 || int(list.names.size())!=expected || list.index<0) return;
        EXPECT(app.ready() && app.image.identified);
        const auto selected=app.path;
        int start=list.index,rendered=0;
        auto check=[&](int i) {
            waitImage();
            EXPECT(list.index==i && filename(app.path)==list.names[i]);
            EXPECT(bool(IsWindowEnabled(app.button(previous)))==(i>0));
            EXPECT(bool(IsWindowEnabled(app.button(next)))==(i+1<expected));
            if (i==start) EXPECT(app.path==selected);
            if (app.ready() && app.image.identified && !app.surface.data.empty()) ++rendered;
        };
        app.step(-expected);
        check(0);
        for (int i=1;i<expected;++i) {
            app.command(next);
            check(i);
        }
        for (int i=expected-2;i>=0;--i) {
            app.command(previous);
            check(i);
        }
        printf("Rendered %d of %d visits across %d pictures, forward and back\n",
               rendered,2*expected-1,expected);
        EXPECT(rendered==2*expected-1);
    }
    void layoutTest() {
        auto names=app.listing.names;
        app.listing.names.resize(10000);
        for (int scale:{96,120,144,168,192}) {
            app.dpi=scale; app.appearance();
            for (int logical:{534,579,580,690,739,740,780,919,920,1011,1012,1029,1030,1104,1121,1122}) {
                int w=app.px(logical), h=app.px(350);
                SetWindowPos(app.hwnd,nullptr,0,0,w,h,SWP_NOZORDER|SWP_NOACTIVATE);
                for (bool full:{false,true}) {
                    app.full=full;
                    app.layout();
                    vector<RECT> boxes;
                    auto add=[&](HWND child) {
                        if (!(GetWindowLongW(child,GWL_STYLE)&WS_VISIBLE)) return;
                        RECT r{};
                        GetWindowRect(child,&r);
                        MapWindowPoints(nullptr,app.hwnd,reinterpret_cast<POINT*>(&r),2);
                        EXPECT(r.left>=0 && r.top>=0 && r.right<=w && r.bottom<=h);
                        for (auto other:boxes) {
                            RECT overlap{};
                            EXPECT(!IntersectRect(&overlap,&r,&other));
                        }
                        boxes.push_back(r);
                    };
                    for (int i=1;i<Action::count;++i) add(app.button(Action(i)));
                    add(app.positionText); add(app.zoomText);
                    EXPECT(boxes.size()>=10);
                    EXPECT(GetWindowLongW(app.button(copyImage),GWL_STYLE)&WS_VISIBLE);
                    EXPECT(GetWindowLongW(app.button(trash),GWL_STYLE)&WS_VISIBLE);
                    EXPECT(IsWindowEnabled(app.button(copyImage)));
                }
            }
        }
        app.listing.names=std::move(names);
        app.full=false;
        app.dpi=96;
        SetWindowPos(app.hwnd,nullptr,0,0,1920,1080,SWP_NOZORDER|SWP_NOACTIVATE);
        app.appearance();
    }
    void formatCoverage() {
        bool previousReduced=app.reduced;
        app.reduced=true;
        size_t expected=0;
        for (auto type:fileTypes) forEachExtension(type,[&](std::wstring_view ext) {
            if (type.group!=L"Camera images" || ext==L"dng") ++expected;
        });
        file(L"formats\\sample.jpg");
        waitList();
        EXPECT(app.listing.names.size()==expected);
        app.step(-10000);
        for (size_t i=0;i<app.listing.names.size();++i) {
            if (i) app.step(1);
            waitImage();
            if (!app.ready()) printf("Opening %ls failed with %d\n",filename(app.path).c_str(),int(app.image.error));
            EXPECT(app.ready() && filename(app.path)==app.listing.names[i]);
            EXPECT(app.view.fitted && !app.surface.data.empty() && !app.playing);
            EXPECT(IsWindowEnabled(app.button(copyImage)) && app.canRecycle());
        }
        printf("Browsed and rendered %zu formats in a hidden viewer window\n",app.listing.names.size());
        for (auto name:animations) {
            file(wstring(L"format-cases\\")+name);
            EXPECT(app.animated() && !app.playing && IsWindowEnabled(app.button(play)));
            if (!app.animated()) continue;
            auto first=app.image.pixels.data.front();
            app.command(play);
            pump([&]{return !app.ready() || app.image.pixels.data.front()!=first;});
            EXPECT(app.ready() && app.playing);
            if (!app.ready()) continue;
            paint();
            app.command(play);
            auto paused=app.image.pixels.data.front();
            settle(180);
            EXPECT(!app.playing && app.ready() && app.image.pixels.data.front()==paused);
            app.command(play);
            pump([&]{return !app.ready() || app.image.pixels.data.front()!=paused;});
            EXPECT(app.ready() && !app.surface.data.empty());
            printf("Play, pause and resume %ls\n",name);
        }
        for (auto name:{L"format-cases\\ultra.png",L"format-cases\\ultra.webp"}) {
            file(name);
            EXPECT(app.animated() && app.view.fitted && app.image.width==3840 && app.image.height==2160);
            app.command(play);
            pump([&]{return !app.playing;});
            paint();
            EXPECT(app.ready() && app.image.last && app.image.pixels.data.back()==0xff0000ff);
        }
        app.reduced=previousReduced;
    }
    void cameras() {
        std::wifstream manifest(".build/camera-matrix.txt");
        wstring suffix;
        int id,w,h,preview,loaded=0;
        while (manifest>>suffix>>id>>w>>h>>preview) {
            wstring name=std::to_wstring(id)+L"."+suffix;
            app.open(root+L"..\\camera-originals\\"+name);
            pump([&]{return !app.loading;},90000);
            paint();
            // The viewer starts folder enumeration after the first paint.
            waitList();
            EXPECT(app.ready() && !app.animated() && !app.surface.data.empty());
            EXPECT(app.image.width==w && app.image.height==h);
            EXPECT(app.image.format==(preview?L"Embedded JPEG preview":L"Camera RAW"));
            EXPECT(IsWindowEnabled(app.button(copyImage)) && app.canRecycle());
            printf("Rendered %ls in the viewer at %d x %d\n",name.c_str(),app.surface.w,app.surface.h);
            ++loaded;
        }
        EXPECT(manifest.eof() && loaded>0);
    }
    void longPaths() {
        bool reduced=app.reduced;
        browse(root+deepFolder+L"Frame2.jpg",4);
        app.reduced=reduced;
        app.open(L"\\\\?\\"+root+deepFolder+L"Frame10.png");
        waitImage(); waitList();
        EXPECT(app.ready() && app.listing.index==2 && app.path==root+deepFolder+L"Frame10.png");
        BYTE savedKeys[256]{},keys[256]{};
        EXPECT(GetKeyboardState(savedKeys));
        EXPECT(SetKeyboardState(keys));
        EXPECT(app.key(VK_RIGHT));
        waitImage();
        EXPECT(app.animated() && app.listing.index==3 && !IsWindowEnabled(app.button(next)));
        EXPECT(app.key(VK_LEFT));
        EXPECT(SetKeyboardState(savedKeys));
        waitImage();
        EXPECT(app.ready() && app.image.format==L"PNG" && app.listing.index==2);
        EXPECT(IsWindowEnabled(app.button(previous)) && IsWindowEnabled(app.button(next)));
    }
    void functional() {
        EXPECT(app.empty() && (GetWindowLongW(app.button(settingsHome),GWL_STYLE)&WS_VISIBLE));
        EXPECT(!(GetWindowLongW(app.button(settings),GWL_STYLE)&WS_VISIBLE));
        formatCoverage();
        longPaths();
        file(L"browse\\Photo1.png"); waitList();
        EXPECT(!(GetWindowLongW(app.button(settingsHome),GWL_STYLE)&WS_VISIBLE));
        app.setMenu(true);
        EXPECT(GetWindowLongW(app.button(settings),GWL_STYLE)&WS_VISIBLE);
        EXPECT(IsWindowEnabled(app.button(settings)));
        EXPECT(!wcscmp(app.buttons[settings].key,L"Ctrl+,"));
        app.setMenu(false);
        EXPECT(!IsWindowEnabled(app.button(previous)) && IsWindowEnabled(app.button(next)));
        app.step(1); waitImage();
        EXPECT(filename(app.path)==L"Photo2.png" && app.ready());
        app.step(1); waitImage();
        EXPECT(app.failed() && IsWindowEnabled(app.button(next)));
        EXPECT(!IsWindowEnabled(app.button(copyImage)));
        app.step(1); waitImage();
        EXPECT(app.ready() && !IsWindowEnabled(app.button(next)));
        app.step(-1);app.step(-1);app.step(1);app.step(1);app.step(-2);
        waitImage();
        EXPECT(app.ready() && filename(app.path)==L"Photo2.png");
        // Simulate the result of a successful shell operation; actual recycling
        // is covered separately with an expendable copy in tests/recycle.cpp.
        // Pin the modifiers for each synthetic keystroke on this test thread,
        // including when a user is holding Ctrl or Shift in another program.
        auto pressDelete=[&](LPARAM flags=1,int modifier=0) {
            BYTE saved[256]{},keys[256]{};
            EXPECT(GetKeyboardState(saved));
            if (modifier) keys[modifier]=0x80;
            EXPECT(SetKeyboardState(keys));
            if (flags) app.handle(WM_KEYDOWN,VK_DELETE,flags);
            else EXPECT(app.key(VK_DELETE));
            EXPECT(SetKeyboardState(saved));
        };
        EXPECT(app.canRecycle() && IsWindowEnabled(app.button(trash)));
        auto originalIndex=app.listing.index;
        EXPECT(!App::skipsDeletePrompt());
        checkSkip=TRUE;
        pressDelete(1,VK_SHIFT);
        pressDelete(1,VK_CONTROL);
        EXPECT(deletePrompts==0 && recycleAttempts==0);
        pressDelete();
        EXPECT(deletePrompts==1 && app.ready() && app.listing.index==originalIndex);
        pressDelete((1L<<30)|1);
        EXPECT(deletePrompts==1);
        app.handle(WM_COMMAND,MAKEWPARAM(trash,BN_CLICKED),LPARAM(app.button(trash)));
        EXPECT(deletePrompts==2 && invalidPrompts==0 && app.ready() && app.listing.index==originalIndex);
        EXPECT(!App::skipsDeletePrompt() && recycleAttempts==0);
        // Even a checked confirmation must not be saved if the shell cancels.
        dialogChoice=IDYES;
        cancelShell=true;
        pressDelete();
        EXPECT(deletePrompts==3 && recycleAttempts==1 && !App::skipsDeletePrompt());
        cancelShell=false;
        checkSkip=FALSE;
        app.command(trash); waitImage();
        EXPECT(deletePrompts==4 && recycleAttempts==2 && !App::skipsDeletePrompt());
        EXPECT(app.listing.index==originalIndex && filename(app.path)==L"Photo3.jpg" && app.failed());
        file(L"browse\\Photo2.png"); waitList();
        checkSkip=TRUE;
        app.command(trash); waitImage();
        EXPECT(deletePrompts==5 && recycleAttempts==3 && App::skipsDeletePrompt());
        EXPECT(app.listing.index==originalIndex && filename(app.path)==L"Photo3.jpg" && app.failed());
        app.step(1); waitImage();
        pressDelete(); waitImage();
        EXPECT(deletePrompts==5 && recycleAttempts==4 && App::skipsDeletePrompt());
        EXPECT(app.listing.index==1 && filename(app.path)==L"Photo3.jpg");
        app.setMenu(true);
        EXPECT((GetWindowLongW(app.button(restorePrompt),GWL_STYLE)&WS_VISIBLE)!=0);
        EXPECT(GetWindowLongW(app.button(settings),GWL_STYLE)&WS_VISIBLE);
        app.command(restorePrompt);
        EXPECT(!app.menu && !App::skipsDeletePrompt());
        app.setMenu(true);
        EXPECT(!(GetWindowLongW(app.button(restorePrompt),GWL_STYLE)&WS_VISIBLE));
        app.setMenu(false);
        dialogChoice=IDCANCEL;
        checkSkip=FALSE;
        file(L"browse\\Photo2.png"); waitList();
        app.command(trash);
        EXPECT(deletePrompts==6 && recycleAttempts==4 && invalidPrompts==0 && app.ready());
        printf("Delete key and toolbar, default confirmation, checkbox, cancel, suppression and reset passed\n");
        app.afterRecycle(); waitImage();
        app.step(1); waitImage();
        app.afterRecycle(); waitImage();
        app.afterRecycle(); waitImage();
        EXPECT(app.ready() && app.listing.names.size()==1);
        app.afterRecycle();
        EXPECT(app.empty() && !app.canRecycle() && app.listing.index==-1);
        EXPECT(!IsWindowEnabled(app.button(copyImage)));
        pressDelete(0);
        EXPECT(app.empty());
        file(L"missing.png"); waitList();
        EXPECT(!app.canRecycle() && !IsWindowEnabled(app.button(trash)));
        EXPECT(app.image.error==Error::missing);
        file(L"loop.webp"); waitList();
        EXPECT(app.animated());
        layoutTest();
        if (!app.playing) app.command(play);
        auto original=app.image.pixels.data.front();
        pump([&]{return app.image.pixels.data[0]!=original;});
        app.handle(WM_SIZE,SIZE_MINIMIZED,0);
        auto paused=app.image.pixels.data[0]; settle(410);
        EXPECT(app.image.pixels.data[0]==paused && !app.running());
        app.handle(WM_SIZE,SIZE_RESTORED,0);
        pump([&]{return app.image.pixels.data[0]!=paused;});
        app.command(play); paused=app.image.pixels.data[0]; settle(250);
        EXPECT(!app.playing && app.image.pixels.data[0]==paused);
        app.reduced=true;
        file(L"loop.gif");
        EXPECT(app.animated() && !app.playing);
        app.reduced=false;
        file(L"once.gif");
        pump([&]{return !app.playing;});
        EXPECT(app.image.last && (app.image.pixels.data[0]&0xffffff)==255);
        auto path=root+L"browse\\Photo1.png";
        auto name=path+L".rename-test";
        file(L"browse\\Photo1.png");
        app.command(rotate);
        EXPECT(app.view.imageW()==100 && app.view.imageH()==160);
        if (MoveFileW(path.c_str(),name.c_str())) {
            paint();
            EXPECT(app.ready() && MoveFileW(name.c_str(),path.c_str()));
        } else EXPECT(false);
        file(L"browse\\Photo1.png");
        EXPECT(app.view.imageW()==160 && app.view.imageH()==100);
        file(L"portrait.webp");
        EXPECT(app.view.imageW()==100 && app.view.imageH()==160);
        file(L"alpha.png");
        auto checker=app.surface.data[0];
        app.command(background); paint();
        EXPECT(checker!=app.surface.data[0]);
        app.command(background);
        file(L"mixed\\Photo1.jpg"); waitList();
        app.step(1); waitImage();
        EXPECT(app.ready() && app.image.format==L"PNG" && filename(app.path)==L"Photo2.jpg");
        EXPECT(app.surface.w==120 && app.surface.h==80 && app.surface.data[0]==checker);
        EXPECT(IsWindowEnabled(app.button(copyImage)) && app.canRecycle());
        app.step(1); waitImage();
        EXPECT(app.ready() && app.image.format==L"JPEG" && app.view.imageW()==100 && app.view.imageH()==160);
        app.step(1); waitImage();
        EXPECT(app.animated() && app.image.format==L"WebP");
        file(L"standard\\Photo1.jpg"); waitList();
        if (app.pressure || !app.prefetchStarted) {
            settle(550);
            if (app.prepared) {
                EXPECT(app.prepared->pixels.w<app.prepared->width);
                app.step(1);
                EXPECT(!app.loading && filename(app.path)==L"Photo2.jpg");
                settle(550);
                app.handle(lowMemory,0,0);
                EXPECT(!app.prepared && !app.prefetching);
            }
        }
        file(L"large.jpg");
        app.command(actual); paint();
        for (int i=0;i<4;++i) {
            app.view.pan(i&1?-100000:100000,i&2?-100000:100000);
            app.changeView();
            pump([&]{return !app.detailPending;}); paint();
            EXPECT(app.detail && app.detail->region.contains(app.view.visible()));
            int k=(i&2?app.surface.h-10:10)*app.surface.w+(i&1?app.surface.w-10:10);
            EXPECT((app.surface.data[k]&255)>220 && (app.surface.data[k+1]&255)<35);
        }
        app.command(fit);
        EXPECT(!app.detail && app.view.fitted);
        printf("Navigation, recovery, playback, scale, rename and detail checks finished\n");
    }
    void performance(bool quick=false) {
        if (!quick) {
        paint(); settle(5000);
        printf("Empty after 5s %.2f MiB\n",memory());
        file(L"standard\\Photo1.jpg"); waitList(); settle(5000);
        printf("Fit after 5s %.2f MiB\n",memory()); fflush(stdout);
        double t=cpu(); auto io=reads();
        settle(60000);
        auto readDelta=reads()-io;
        printf("Idle 60s %.2f ms CPU, %llu read operations\n",cpu()-t,(unsigned long long)readDelta);
        } else { file(L"standard\\Photo1.jpg"); waitList(); }
        vector<double> nav,zoom,pan;
        int by=1;
        double peak=memory();
        for (int i=0;i<30;++i) {
            if (app.listing.index==5) by=-1;
            if (app.listing.index==0) by=1;
            auto start=Clock::now();
            app.step(by); waitImage();
            nav.push_back(ms(start));
            EXPECT(app.ready() && app.view.fitted);
            start=Clock::now();
            app.command(actual); paint();
            zoom.push_back(ms(start));
            pump([&]{return !app.detailPending;}); paint();
            peak=std::max(peak,memory());
            start=Clock::now();
            app.view.pan(65,-55);app.changeView();paint();
            pan.push_back(ms(start));
            if (quick) printf("%2d nav %6.2f zoom %6.2f pan %6.2f\n",i,nav.back(),zoom.back(),pan.back());
            app.command(fit);paint();
        }
        printf("30 trials p95 navigation %.2f ms, zoom %.2f ms, pan %.2f ms, sampled peak %.2f MiB\n",
             p95(nav),p95(zoom),p95(pan),peak);
        vector<double> paced;
        int hits=0;
        for (int i=0; i<30; ++i) {
            settle(350);
            if (app.listing.index==0) by=1;
            else if (app.listing.index==5) by=-1;
            else if (i%7==3) by=-by;
            auto initial=Clock::now();
            app.step(by);
            if (!app.loading) ++hits;
            waitImage();
            paced.push_back(ms(initial));
            EXPECT(app.ready() && app.view.fitted);
        }
        printf("30 mixed-direction trials with 350 ms dwell, p95 %.2f ms, %d prepared hits\n",p95(paced),hits);
        auto start=Clock::now(); file(L"large.jpg");
        printf("Large fit %.2f ms, private %.2f MiB\n",ms(start),memory());
    }
    void stress() {
        auto start=Clock::now();
        file(L"stress\\Photo1.jpg"); double first=ms(start); waitList();
        printf("Large folder first photo %.2f ms, list settled %.2f ms\n",first,ms(start));
        EXPECT(app.listing.names.size()==10000 && app.listing.index==0);
        for (int i=0;i<200;++i) app.step(1);
        for (int i=0;i<137;++i) app.step(-1);
        waitImage();
        EXPECT(filename(app.path)==L"Photo64.jpg" && app.ready());
        app.step(-63); waitImage();
        settle(5000);
        auto baseline=memory();
        for (int i=0;i<1000;++i) {
            app.step(1); waitImage(); EXPECT(app.ready());
            if (i%200==199) {printf("Processed %d images, %.2f MiB\n",i+1,memory()); fflush(stdout);}
        }
        app.step(-1000);waitImage();settle(5000);
        auto final=memory();
        printf("After 1000 images %.2f MiB baseline, %.2f MiB final, growth %.2f MiB\n",baseline,final,final-baseline);
        EXPECT(final-baseline<=10.0 && filename(app.path)==L"Photo1.jpg");
    }
};

} // namespace
int wmain(int argc,wchar_t** argv) {
    bool clipboard=argc==2 && !wcscmp(argv[1],L"clipboard");
    bool browse=argc>=2 && !wcscmp(argv[1],L"browse");
    if (browse && argc!=4) return 2;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_STANDARD_CLASSES|ICC_WIN95_CLASSES};
    InitCommonControlsEx(&controls);
    {
        Bench test(argc==3 ? argv[2] : nullptr);
        if (browse) test.browse(argv[2],_wtoi(argv[3]));
        else if (clipboard) failures+=testClipboard(test.app,test.root);
        else if (argc==2 && !wcscmp(argv[1],L"cameras")) test.cameras();
        else if (argc==2 && !wcscmp(argv[1],L"perf")) test.performance();
        else if (argc==2 && !wcscmp(argv[1],L"quick")) test.performance(true);
        else if (argc==2 && !wcscmp(argv[1],L"stress")) test.stress();
        else if (argc==3 && !wcscmp(argv[1],L"launch")) {
            test.waitImage();
            EXPECT(test.app.ready() && test.app.view.fitted);
            puts("Painted"); fflush(stdout);
        }
        else test.functional();
    }
    CoUninitialize();
    printf("Integration failures: %d\n",failures);
    return failures?1:0;
}
