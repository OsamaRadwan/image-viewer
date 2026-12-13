#include "formats.hpp"
#include "animations.hpp"
#include "workers.hpp"
#include <cstdio>
#include <set>
#include <array>
#include <cwctype>
#include <cstdlib>
#include <fstream>
#include <algorithm>

using namespace iv;
using namespace std;
namespace {
int failures=0,checked=0;
wstring current;
void expect(bool condition,int line) {
    if (!condition) { printf("FAIL %ls line %d\n",current.c_str(),line); ++failures; }
}
#define EXPECT(test) expect((test),__LINE__)
bool match(uint32_t pixel,uint32_t value,int tolerance=16) {
    for (int i=0;i<32;i+=8)
        if (abs(int(pixel>>i&255)-int(value>>i&255))>tolerance) return false;
    return true;
}
uint32_t at(const Image& image,int x,int y) {
    auto& p=image.pixels;
    if (x<0 || y<0 || x>=p.w || y>=p.h) return 0;
    return p.data.at(size_t(y)*p.w+x);
}
constexpr uint32_t red=0xffff0000,green=0xff00ff00,blue=0xff0000ff,white=0xffffffff,black=0xff000000;
void quadrants(const Image& im,bool mono,bool invert=false,bool raw=false) {
    auto w=im.pixels.w,h=im.pixels.h;
    uint32_t colors[]={at(im,w/4,h/4),at(im,w*3/4,h/4),at(im,w/4,h*3/4),at(im,w*3/4,h*3/4)};
    uint32_t wanted[]={red,green,blue,white};
    bool ok=true;
    for (int i=0;i<4;++i) {
        uint32_t expected=mono?(((i%2==1)!=invert)?white:black):wanted[i];
        ok&=match(colors[i],expected,raw?64:18);
    }
    if (!ok) printf("  BGRA quadrants %08x %08x %08x %08x\n",colors[0],colors[1],colors[2],colors[3]);
    EXPECT(ok);
}

void run(const wstring& root) {
    const wstring samples=root+L"formats\\";
    const wstring cases=root+L"format-cases\\";
    set<wstring> registered;
    Decoder decoder;
    for (auto type:fileTypes) forEachExtension(type,[&](wstring_view suffix) {
        wstring ext(suffix);
        current=L"sample."+ext;
        auto path=samples+current;
        auto prior=failures;
        EXPECT(supported(current));
        auto upper=ext;
        for (auto& c:upper) c=wchar_t(towupper(c));
        EXPECT(formatFor(L"C:\\with.dots\\X."+upper)==type.name);
        if (type.group==L"Camera images" && ext!=L"dng") return;
        EXPECT(registered.insert(current).second);
        auto image=decoder.open({path,2048,2048});
        if (image.error!=Error::none) {
            printf("FAIL .%-9ls %ls error %d\n",ext.c_str(),type.name.data(),int(image.error));
            ++failures; return;
        }
        bool icon=ext==L"ico" || ext==L"icns" || ext==L"cur" || ext==L"ani";
        bool moving=ext==L"apng" || ext==L"avifs" || ext==L"ani" || ext==L"heics" || ext==L"heifs" ||
                    ext==L"mng" || ext==L"mjpg" || ext==L"mjpeg" || ext==L"lot" || ext==L"lottie" || ext==L"tgs";
        bool mono=ext==L"pgm" || ext==L"pbm" || ext==L"xbm" || ext==L"bw";
        EXPECT(image.width==(ext==L"tgs"?512:icon?64:96) && image.height==(ext==L"tgs"?512:64));
        EXPECT(image.pixels.w==image.width && image.pixels.h==image.height);
        EXPECT(image.format==(ext==L"apng"?L"APNG":ext==L"pnm"?L"PPM":type.name));
        EXPECT(image.identified && image.bytes>0 && image.duration>=0);
        EXPECT((image.duration>0)==moving);
        if (moving) {
            EXPECT(match(at(image,10,10),red));
            auto second=decoder.next();
            EXPECT(second.error==Error::none && match(at(second,10,10),ext==L"ani"?blue:green));
        } else {
            quadrants(image,mono,ext==L"xbm",ext==L"dng");
            auto small=decoder.open({path,24,16});
            EXPECT(small.error==Error::none && small.pixels.w==(icon?16:24) && small.pixels.h==16);
            if (small.error==Error::none) quadrants(small,mono,ext==L"xbm",ext==L"dng");
            auto crop=decoder.open({path,120,90,0,{8,8,24,16}});
            EXPECT(crop.error==Error::none && crop.pixels.w==24 && crop.pixels.h==16);
            EXPECT(at(crop,7,7)==at(image,15,15));
        }
        printf("%s .%-9ls %-12ls %d x %d %s\n",failures==prior?"PASS":"FAIL",ext.c_str(),
               image.format.c_str(),image.width,image.height,moving?"animation":"pixels, fit, crop");
        ++checked;
    });
    current=L"folder navigation";
    atomic<uint64_t> id=5;
    auto list=scan(samples+L"sample.jxl",id,5);
    EXPECT(list.index>=0 && list.names.at(list.index)==L"sample.jxl");
    EXPECT(set<wstring>(list.names.begin(),list.names.end())==registered);

    // Read through complete plays, the wraparound, and a manual replay after
    // the final frame. The stored delay belongs to the frame being displayed.
    for (auto file:animations) {
        current=file;
        int prior=failures;
        bool ani=current==L"motion.ani";
        auto im=decoder.open({cases+current,12,8});
        for (int i=0;i<9;++i) {
            if (i) im=decoder.next();
            if (im.error!=Error::none) {
                printf("Frame %d error %d\n",i,int(im.error));
                EXPECT(false); break;
            }
            int k=i%3;
            auto expected=k==0?red:(k==1)!=ani?green:blue;
            EXPECT(match(at(im,4,4),expected));
            int delay=ani?100+k*50:current==L"motion.mjpeg"?40:80+k*40;
            if (current.ends_with(L".lot") || current.ends_with(L".lottie") || current.ends_with(L".json"))
                delay=100;
            if (current.ends_with(L".tgs")) delay=k==1?16:17;
            EXPECT(im.duration==delay);
            EXPECT(im.last==(current==L"motion.heic"?k==2:current==L"disguised.jpg" && i==5));
            EXPECT(im.pixels.w==im.width && im.pixels.h==im.height);
        }
        printf("%s playback %-18ls 9 frames, timing, repeats\n",prior==failures?"PASS":"FAIL",file);
    }
    current=L"patches.png";
    auto f=decoder.open({cases+current,200,200});
    EXPECT(f.format==L"APNG" && at(f,0,0)==red && f.duration==100 && !f.last);
    f=decoder.next();
    EXPECT(at(f,0,0)==0xff7f0080 && at(f,7,0)==red);
    f=decoder.next();
    EXPECT(at(f,0,0)==red && at(f,7,0)==white);
    f=decoder.next();
    EXPECT(at(f,0,0)==0 && at(f,2,0)==red && at(f,7,0)==0 && f.last);
    EXPECT(at(decoder.next(),3,0)==red);
    for (auto name:{L"ultra.png",L"ultra.webp"}) {
        current=name;
        f=decoder.open({cases+current,640,360});
        EXPECT(f.error==Error::none && f.duration==100 && !f.last);
        EXPECT(f.width==3840 && f.height==2160 && at(f,3839,2159)==red);
        f=decoder.next();
        EXPECT(f.error==Error::none && f.duration==100 && f.last && at(f,3839,2159)==blue);
        EXPECT(at(f,0,0)==(current==L"ultra.png"?red:blue));
        EXPECT(at(decoder.next(),3839,2159)==red);
    }
    if (!failures) puts("PASS 3840 x 2160 APNG and WebP, final frame, restart and patch position");
    current=L"extensionless";
    f=decoder.open({cases+current,120,90});
    EXPECT(f.error==Error::none && f.format==L"JPEG XL" && match(at(f,4,4),red));
    EXPECT(decoder.next().error!=Error::none);
    current=L"real-name.JPG";
    f=decoder.open({cases+current,120,90});
    EXPECT(f.error==Error::none && f.format==L"HEIC" && match(at(f,4,4),red));
    current=L"checker.pnm";
    f=decoder.open({cases+current,120,90});
    EXPECT(at(f,0,0)==red && at(f,1,0)==blue);
    current=L"color.svg";
    f=decoder.open({cases+current,120,90});
    EXPECT(match(at(f,5,5),0x80800000,1));
    current=L"flipped.tiff";
    f=decoder.open({cases+current,120,90});
    EXPECT(f.orientation==6);
    current=L"classic.ico";
    f=decoder.open({cases+current,120,90});
    EXPECT(f.error==Error::none && f.width==64 && f.height==64);
    quadrants(f,false);
    for (auto name:{L"broken.apng",L"large.apng",L"badcrc.png",L"bad-index.ani",L"missing.ani",
                    L"incomplete.mng",L"broken.mjpeg",L"missing.ora",L"truncated.kra",
                    L"bad.lottie",L"bad.lot",L"bad.tgs",L"large.lot",L"asset.lot",
                    L"incomplete.xcf",
                    L"unsafe.svg",L"external.svg",L"url.svg",L"broken.psd",L"broken.jxl",L"broken.heic",
                    L"bad.ico",L"broken.exr",L"nonimage.txt"}) {
        current=name;
        auto bad=decoder.open({cases+current,1920,1080});
        EXPECT(bad.error!=Error::none && bad.pixels.data.empty() && bad.duration==0);
        if (current==L"large.apng") EXPECT(bad.error==Error::tooLarge);
        EXPECT(decoder.next().error!=Error::none);
    }
    int before=failures,invalid=0;
    for (auto type:fileTypes) forEachExtension(type,[&](wstring_view ext) {
        current=L"incomplete."+wstring(ext);
        auto active=decoder.open({cases+L"motion.png",96,64});
        EXPECT(active.error==Error::none && active.duration>0);
        auto bad=decoder.open({root+L"damaged-formats\\"+current,96,64});
        EXPECT(bad.identified && bad.bytes==3 && bad.error!=Error::none && bad.error!=Error::missing);
        EXPECT(bad.pixels.data.empty() && !bad.duration && decoder.next().error!=Error::none);
        ++invalid;
    });
    if (failures==before) printf("PASS malformed input and playback reset for %d extensions\n",invalid);
    current=L"recovery after malformed input";
    f=decoder.open({samples+L"sample.png",1920,1080});
    EXPECT(f.error==Error::none && match(at(f,5,5),red));
}

void cameras(const wstring& root) {
    set<wstring> expected;
    for (auto type:fileTypes) if (type.group==L"Camera images") forEachExtension(type,[&](wstring_view suffix) {
        if (suffix!=L"dng") expected.emplace(suffix);
    });
    wifstream manifest(".build/camera-matrix.txt");
    Decoder decoder;
    wstring suffix;
    int id,width,height,preview;
    while (manifest>>suffix>>id>>width>>height>>preview) {
        int prior=failures;
        current=to_wstring(id)+L"."+suffix;
        EXPECT(expected.erase(suffix)==1);
        EXPECT(supported(current));
        auto path=root+L"..\\camera-originals\\"+current;
        auto im=decoder.open({path,1280,960});
        EXPECT(im.error==Error::none && !im.duration && im.identified);
        EXPECT(im.format==(preview?L"Embedded JPEG preview":L"Camera RAW"));
        EXPECT(im.width==width && im.height==height);
        EXPECT(im.pixels.w>0 && im.pixels.h>0 && im.pixels.w<=1280 && im.pixels.h<=960);
        auto& pixels=im.pixels.data;
        EXPECT(!pixels.empty());
        if (!pixels.empty()) {
            auto [a,b]=minmax_element(pixels.begin(),pixels.end());
            EXPECT(*a!=*b && (*a>>24)==255);
        }
        printf("%s .%-9ls %-21ls %d x %d, fit %d x %d, source #%d, error %d\n",
            prior==failures?"PASS":"FAIL",suffix.c_str(),im.format.c_str(),im.width,im.height,
            im.pixels.w,im.pixels.h,id,int(im.error));
        ++checked;
    }
    current=L"camera registry";
    EXPECT(manifest.eof() && expected.empty());
}
} // namespace
int wmain(int argc,wchar_t** argv) {
    setvbuf(stdout,nullptr,_IONBF,0);
    if (FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))) return 1;
    wchar_t root[32768]{};
    if (!GetFullPathNameW(L".build\\fixtures\\",32768,root,nullptr)) return 1;
    run(root);
    if (argc==2 && wstring_view(argv[1])==L"--cameras") cameras(root);
    CoUninitialize();
    printf("Tested %d extensions. Failures: %d\n",checked,failures);
    return failures?1:0;
}
