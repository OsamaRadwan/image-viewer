#include "workers.hpp"
#include "long_paths.hpp"
#include <chrono>
#include <cstdio>
#include <psapi.h>
#include <cstdlib>

using namespace iv;
using namespace std;
int failures{};
#define CHECK(expr) do { if (!(expr)) { std::printf("FAIL line %d: %s\n",__LINE__,#expr); ++failures; } } while(false)
static double elapsed(chrono::steady_clock::time_point start) {
    return chrono::duration<double,milli>(chrono::steady_clock::now()-start).count();
}
static double privateMb() {
    PROCESS_MEMORY_COUNTERS_EX c{};
    GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&c),sizeof(c));
    return c.PrivateUsage/1048576.;
}

void tests() {
    wchar_t dir[32768];
    GetFullPathNameW(L".build\\fixtures\\",32768,dir,nullptr);
    wstring base=dir;
    Decoder codec;
    auto load=[&](wstring name, int w=1920, int h=1080, Rect region=Rect{}) {
        auto image=codec.open({base+name,w,h,0,region});
        if (image.error!=Error::none)
            printf("Error %d on %ls\n",int(image.error),name.c_str());
        return image;
    };
    View view;
    view.viewport(300,200);
    Pixels out;
    uint32_t red=0xff0000, green=0x00ff00, blue=0x0000ff, white=0xffffff;
    uint32_t corners[][4]={{red,green,blue,white},{green,red,white,blue},{white,blue,green,red},
        {blue,white,red,green},{red,blue,green,white},{blue,red,white,green},
        {white,green,blue,red},{green,white,red,blue}};
    for (int i=1;i<=8;++i) {
        auto im=load(L"orientation"+to_wstring(i)+L".jpg");
        CHECK(im.orientation==i);
        CHECK(im.width==160 && im.height==100);
        view.reset(im.width,im.height,im.orientation);
        view.render(out,im.pixels,im.region,0,0,8);
        CHECK(view.scale==1.0);
        CHECK(out.w==(i>=5?100:160));
        if (out.data.empty()) continue;
        for (int j=0;j<4;++j) {
            auto c=out.data[(j>=2 ? out.h-5 : 5)*out.w+((j&1)?out.w-5:5)];
            CHECK((c&0xf0f0f0)==(corners[i-1][j]&0xf0f0f0));
        }
        for (int j=0;j<4;++j) view.rotate();
        CHECK(view.imageW()==out.w);
    }
    for (auto name:{L"portrait.png",L"portrait.webp"}) {
        auto im=load(name,100,80);
        CHECK(im.orientation==6);
        CHECK(im.pixels.w==80 && im.pixels.h==50);
    }
    for (auto name:{L"four.bmp",L"profile.png",L"bad-profile.png",L"صورة ٢.png",L"single.gif",L"progressive.jpg",L"cmyk.jpg"}) {
        auto im=load(name);
        CHECK(im.error==Error::none && im.duration==0);
        CHECK(im.width==160 && im.height==100);
        CHECK(!im.pixels.data.empty());
        if (!im.pixels.data.empty()) {
            auto c=im.pixels.data[0];
            // Untagged CMYK is mapped through Windows' default print gamut.
            if (!wcscmp(name,L"cmyk.jpg")) CHECK((c>>16&255)>185 && (c>>8&255)<80 && (c&255)<80);
            else CHECK((c&0xf0f0f0)==0xf00000);
        }
    }
    for (auto name:{L"linear.png",L"linear.jpg",L"linear.webp",L"gray.png"}) {
        auto im=load(name);
        // Linear-light 0.5 corresponds to about 188, not 128, in sRGB.
        CHECK(im.error==Error::none && !im.pixels.data.empty());
        if (!im.pixels.data.empty()) {
            int value=im.pixels.data[0]&255;
            if (value<185 || value>191) printf("Profile %ls mapped to %d\n",name,value);
            CHECK(value>=185 && value<=191);
        }
    }
    auto print=load(L"print.jpg");
    auto reference=load(L"print-reference.bmp");
    CHECK(!print.pixels.data.empty() && !reference.pixels.data.empty());
    if (!print.pixels.data.empty() && !reference.pixels.data.empty()) {
        auto c=print.pixels.data[0], r=reference.pixels.data[0];
        printf("CMYK mapped to %08x, reference %08x\n",c,r);
        for (int sh:{0,8,16}) CHECK(std::abs(int(c>>sh&255)-int(r>>sh&255))<=3);
    }
    for (auto name:{L"alpha.png",L"alpha.webp"}) {
        auto im=load(name);
        CHECK(im.error==Error::none);
        if (im.pixels.data.empty()) continue;
        CHECK(im.pixels.data[0]==0);
        CHECK(im.pixels.data[45*120+50]==0x80802800);
        view.reset(120,80,1);
        view.render(out,im.pixels,im.region,0,white,10);
        CHECK((out.data[0]&0xffffff)==white);
        CHECK((out.data[11]&0xffffff)==0);
    }
    for (auto name:{L"motion.gif",L"motion.webp",L"once.gif",L"loop.gif",L"loop.webp"}) {
        auto im=load(name);
        int frames=wstring(name)==L"motion.gif" ? 9 : wstring(name)==L"motion.webp" ? 6 :
                   wstring(name)==L"once.gif" ? 3 : 0;
        for (int i=0;i<(frames?frames:10);++i) {
            if (i) im=codec.next();
            CHECK(im.error==Error::none && im.duration>0);
            if (frames>3) CHECK(im.duration==80+40*(i%3));
            if (im.pixels.data.empty()) break;
            uint32_t c=im.pixels.data[0]&0xffffff;
            CHECK(c==(i%3==0?red:i%3==1?0x008000:blue));
            CHECK(im.last==(i+1==frames));
        }
    }
    if (GetFileAttributesW((base+L"sample.avif").c_str())!=INVALID_FILE_ATTRIBUTES) {
        auto avif=codec.open({base+L"sample.avif",1920,1080});
        printf("AVIF decoder: %s\n",avif.error==Error::none ? "available" : "unavailable");
        CHECK(avif.error==Error::none && avif.width==160 && avif.height==100);
        auto disguised=codec.open({base+L"mixed\\Photo8.jpg",1920,1080});
        CHECK(disguised.format==L"AVIF" && disguised.error==avif.error && disguised.pixels.data==avif.pixels.data);
    }
    // A supported but misleading extension must not change pixels, sizing,
    // orientation or animation behavior. Also exercise the crop decoder.
    auto samePicture=[&](wstring original,wstring disguised,Rect crop=Rect{}) {
        auto expected=load(original,90,70,crop);
        auto actual=load(L"mixed\\"+disguised,90,70,crop);
        CHECK(expected.error==Error::none && actual.error==Error::none);
        CHECK(actual.format==expected.format && actual.orientation==expected.orientation);
        CHECK(actual.width==expected.width && actual.height==expected.height && actual.region==expected.region);
        CHECK(actual.pixels.w==expected.pixels.w && actual.pixels.h==expected.pixels.h);
        CHECK(actual.pixels.data==expected.pixels.data && actual.duration==expected.duration);
        if (actual.duration) {
            auto next=codec.next();
            CHECK(next.error==Error::none && next.duration==120 && next.pixels.data!=actual.pixels.data);
        }
    };
    samePicture(L"alpha.png",L"Photo2.jpg");
    samePicture(L"alpha.png",L"Photo2.jpg",{10,5,85,60});
    samePicture(L"orientation6.jpg",L"Photo3.png");
    samePicture(L"motion.webp",L"Photo4.jpg");
    samePicture(L"motion.gif",L"Photo5.webp");
    samePicture(L"four.bmp",L"Photo6.gif");
    samePicture(L"portrait.png",L"Photo7.JPG");
    auto skipped=codec.open({.path=base+L"mixed\\Photo4.jpg",.width=80,.height=60,.jpegOnly=true});
    CHECK(skipped.format==L"WebP" && skipped.error==Error::unsupported && skipped.pixels.data.empty());
    auto truncated=codec.open({base+L"mixed\\truncated.jpg",300,200});
    CHECK(truncated.format==L"PNG" && truncated.error==Error::damaged && truncated.pixels.data.empty());
    CHECK(codec.open({base+L"damaged.jpg",300,200}).error==Error::damaged);
    CHECK(codec.open({base+L"empty.png",300,200}).error==Error::damaged);
    CHECK(codec.open({base+L"missing.png",300,200}).error==Error::missing);
    CHECK(codec.open({base+L"file.tiff",300,200}).error==Error::missing);
    CHECK(!localPath(L"\\\\server\\share\\remote.png"));
    CHECK(!localPath(LR"(\\?\UNC\server\share\remote.png)"));
    CHECK(!localPath(LR"(\\?\GLOBALROOT\Device\HarddiskVolume1\image.png)"));
    CHECK(!localPath(LR"(\\.\C:\image.png)"));
    CHECK(!localPath(L"1:\\image.png"));
    const auto deep=base+deepFolder+L"Frame10.png";
    const auto extended=L"\\\\?\\"+deep;
    CHECK(folder(deep).size()>MAX_PATH && localPath(deep) && localPath(extended));
    CHECK(ioPath(deep)==extended && ioPath(extended)==extended);
    CHECK(absolutePhotoPath(extended)==deep && absolutePhotoPath(folder(deep)+L".\\Frame10.png")==deep);
    auto slashes=deep;
    std::replace(slashes.begin(),slashes.end(),L'\\',L'/');
    CHECK(absolutePhotoPath(slashes)==deep && ioPath(slashes)==extended);
    for (size_t length:{259u,260u,261u}) {
        auto path=base.substr(0,3)+std::wstring(125,L'x')+L"\\"+std::wstring(length-133,L'y')+L".jpg";
        CHECK(path.size()==length && ioPath(path)==(length<MAX_PATH?path:L"\\\\?\\"+path));
    }
    auto normalImage=codec.open({deep,320,240});
    auto extendedImage=codec.open({extended,320,240});
    CHECK(normalImage.error==Error::none && normalImage.identified && extendedImage.error==Error::none);
    CHECK(static_cast<const FileIdentity&>(normalImage)==extendedImage);
    CHECK(codec.open({base+deepFolder+L"missing.png",320,240}).error==Error::missing);
    wchar_t alias[32768]{};
    DWORD aliasSize=GetShortPathNameW(extended.c_str(),alias,32768);
    if (aliasSize && aliasSize<32768 && wstring(alias).find(L'~')!=wstring::npos)
        CHECK(absolutePhotoPath(alias)==deep);
    CHECK(supported(L"vector.svg") && supported(L"photo.TIFF") && !supported(L"notes.txt"));
    atomic<uint64_t> n=1;
    auto list=scan(base+L"browse\\Photo2.png",n,1);
    CHECK(list.names.size()==4 && list.index==1);
    CHECK(list.names.size()==4 && list.names.back()==L"Photo10.png");
    CHECK(scan(base+L"browse\\Photo2.png",n,0).names.empty());
    auto deepList=scan(deep,n,1);
    CHECK(deepList.names.size()==4 && deepList.index==2 && deepList.names[3]==L"Frame20.gif");

    view.viewport(1920,1000);
    view.reset(4000,3000,1);
    CHECK(view.drawW==1333 && view.drawH==1000);
    double u=double(600-view.left)/view.drawW;
    view.zoom(1,600,500);
    CHECK(std::abs((600-view.left)-u*4000)<1);
    view.pan(30000,30000);
    CHECK(view.left==0 && view.top==0);
    view.pan(-30000,-30000);
    CHECK(view.left==-2080 && view.top==-2000);

    for (auto name:{L"standard\\Photo1.jpg",L"large.jpg"}) {
        auto start=chrono::steady_clock::now();
        auto im=load(name,1920,1000);
        CHECK(im.error==Error::none && im.pixels.w==1333 && im.pixels.h==1000);
        view.reset(im.width,im.height,im.orientation);
        auto decoded=elapsed(start);
        view.render(out,im.pixels,im.region,0,0,10);
        printf("%ls fit decode %.2f ms, including render %.2f ms, private %.1f MiB\n",name,decoded,elapsed(start),privateMb());
        view.zoom(1,960,500);
        for (int i=0;i<4;++i) {
            view.pan(i&1?-99999:99999,i&2?-99999:99999);
            auto crop=view.detailRegion();
            CHECK(crop.contains(view.visible()));
            auto before=chrono::steady_clock::now();
            auto full=load(name,1920,1000,crop);
            CHECK(full.error==Error::none);
            view.render(out,full.pixels,crop,0,0,10);
            CHECK(out.w==1920 && out.h==1000);
            int index=(i&2?990:10)*out.w+(i&1?1910:10);
            if (out.w==1920 && out.h==1000) {
                CHECK((out.data[index]&255)>220 && (out.data[index+1]&255)<35);
            }
            printf("  corner %d %.2f ms, private %.1f MiB\n",i,elapsed(before),privateMb());
        }
    }
}
int wmain() {
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    tests();
    CoUninitialize();
    printf("Failures: %d\n",failures);
    return failures?1:0;
}
