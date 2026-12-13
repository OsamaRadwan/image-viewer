#include "image_limits.hpp"
#include "decode.hpp"
#include "formats.hpp"
#include "containers.hpp"
#include "codec_api.hpp"
#include "file_identity.hpp"
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <webp/decode.h>
#include <webp/demux.h>
#include <lcms2.h>
#include <array>
#include <cstring>
#include <span>
#include <string_view>
#include <utility>

namespace iv {
using Microsoft::WRL::ComPtr;
using std::wstring;
using std::min;
using std::max;
using ByteSpan = std::span<const uint8_t>;
using Buffer = std::vector<uint8_t>;

namespace {
constexpr size_t MiB = 1024*1024;
constexpr size_t maxProfile = 8*MiB;

void require(bool condition, Error failure=Error::damaged) {
    if (!condition) throw failure;
}
void check(HRESULT hr) {
    if (hr == E_OUTOFMEMORY) throw Error::tooLarge;
    if (hr == WINCODEC_ERR_COMPONENTNOTFOUND) throw Error::codec;
    require(SUCCEEDED(hr));
}
void dimensions(int w, int h, int64_t cap=maxJpegPixels) {
    require(w>0 && h>0);
    require(w<=100000 && h<=100000 && int64_t(w)*h <= cap,Error::tooLarge);
}
struct Handle {
    HANDLE value;
    ~Handle() { if (value!=INVALID_HANDLE_VALUE) CloseHandle(value); }
};

Buffer readFile(const wstring& path, Image& im) {
    require(localPath(path),Error::missing);
    DWORD attr=GetFileAttributesW(path.c_str());
    constexpr DWORD recall = 0x00400000 | 0x00040000; // recall on data access / open
    require(attr!=INVALID_FILE_ATTRIBUTES && !(attr & (FILE_ATTRIBUTE_OFFLINE|recall|FILE_ATTRIBUTE_DIRECTORY)),Error::missing);
    Handle h{CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                         nullptr,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,nullptr)};
    require(h.value!=INVALID_HANDLE_VALUE && GetFileType(h.value)==FILE_TYPE_DISK, Error::missing);
    BY_HANDLE_FILE_INFORMATION meta{};
    require(GetFileInformationByHandle(h.value,&meta),Error::missing);
    static_cast<FileIdentity&>(im)=fileIdentity(meta);
    require(im.bytes>0);
    require(im.bytes<=maxEncodedBytes,Error::tooLarge);
    Buffer bytes(im.bytes);
    DWORD got=0;
    require(ReadFile(h.value,bytes.data(),DWORD(im.bytes),&got,nullptr) && got==im.bytes,Error::missing);
    return bytes;
}

bool starts(ByteSpan s, const char* text, size_t n) {
    return s.size()>=n && std::memcmp(s.data(),text,n)==0;
}
uint32_t be32(const uint8_t* b) {
    return uint32_t(b[0])<<24|uint32_t(b[1])<<16|uint32_t(b[2])<<8|b[3];
}

// A download can have the wrong extension. Select the decoder, orientation
// handling and pixel limits from the bytes already read for this image.
const wchar_t* headerFormat(ByteSpan bytes, const wstring& hint) {
    if (starts(bytes,"\x89PNG\r\n\x1a\n",8)) return L"PNG";
    if (starts(bytes,"\x8aMNG\r\n\x1a\n",8)) return L"MNG";
    if (starts(bytes,"\x8bJNG\r\n\x1a\n",8)) return L"JNG";
    if (starts(bytes,"\xff\xd8\xff",3))
        return hint==L"Motion JPEG"?L"Motion JPEG":hint==L"MPO"?L"MPO":L"JPEG";
    if (starts(bytes,"GIF87a",6) || starts(bytes,"GIF89a",6)) return L"GIF";
    if (starts(bytes,"BM",2)) return L"BMP";
    if (bytes.size()>=12 && starts(bytes,"RIFF",4) && starts(bytes.subspan(8),"WEBP",4)) return L"WebP";
    if (bytes.size()>=12 && starts(bytes,"RIFF",4) && starts(bytes.subspan(8),"ACON",4)) return L"ANI";
    if (starts(bytes,"II\xbc\x01",4)) return L"JPEG XR";
    if (starts(bytes,"II*\0",4) || starts(bytes,"MM\0*",4)) {
        if (hint==L"Camera RAW" || (bytes.size()>10 && starts(bytes.subspan(8),"CR\2",3))) return L"Camera RAW";
        return L"TIFF";
    }
    if (starts(bytes,"\0\0\1\0",4)) return L"ICO";
    if (starts(bytes,"\0\0\2\0",4) && hint!=L"TGA") return L"CUR";
    if (starts(bytes,"icns",4)) return L"ICNS";
    if (starts(bytes,"\xff\x0a",2) || starts(bytes,"\0\0\0\x0cJXL \r\n\x87\n",12)) return L"JPEG XL";
    if (starts(bytes,"\xff\x4f\xff\x51",4) || starts(bytes,"\0\0\0\x0cjP  \r\n\x87\n",12)) return L"JPEG 2000";
    if (starts(bytes,"8BPS",4)) return L"PSD";
    if (starts(bytes,"gimp xcf ",9)) return L"GIMP";
    if (starts(bytes,"qoif",4)) return L"QOI";
    if (starts(bytes,"DDS ",4)) return L"DDS";
    if (starts(bytes,"v/1\x01",4)) return L"OpenEXR";
    if (starts(bytes,"#?RADIANCE",10) || starts(bytes,"#?RGBE",6)) return L"HDR";
    if (starts(bytes,"farbfeld",8)) return L"Farbfeld";
    if (starts(bytes,"\x59\xa6\x6a\x95",4)) return L"SUN";
    if (starts(bytes,"\x01\xda",2)) return L"SGI";
    if (starts(bytes,"/* XPM */",9)) return L"XPM";
    if (starts(bytes,"#define ",8)) return L"XBM";
    if (bytes.size()>=3 && bytes[0]=='P' && (bytes[2]==' ' || bytes[2]=='\n' || bytes[2]=='\r' || bytes[2]=='\t')) {
        switch (bytes[1]) {
        case '1': case '4':return L"PBM";
        case '2': case '5':return L"PGM";
        case '3': case '6':return L"PPM";
        case '7':return L"PAM";
        case 'F': case 'f':return L"PFM";
        }
    }
    if (starts(bytes,"\x0a",1) && bytes.size()>128 && bytes[1]<=5 && bytes[2]==1 &&
        (bytes[3]==1 || bytes[3]==2 || bytes[3]==4 || bytes[3]==8)) return L"PCX";
    if (bytes.size()>=26 && starts(bytes.last(18),"TRUEVISION-XFILE.\0",18)) return L"TGA";
    if (bytes.size()>=4) {
        std::string_view text(reinterpret_cast<const char*>(bytes.data()),min<size_t>(bytes.size(),4096));
        auto first=text.find_first_not_of("\xef\xbb\xbf \n\t\r");
        if (first<text.size() && text[first]=='<' && text.find("<svg",first)!=text.npos) return L"SVG";
        // Accept Lottie JSON on direct open, without claiming every .json
        // document as a picture in Explorer or in the folder navigation list.
        if (first<text.size() && text[first]=='{' && text.find("\"fr\"")!=text.npos &&
            text.find("\"op\"")!=text.npos && text.find("\"ip\"")!=text.npos) return L"Lottie";
    }
    if (bytes.size()>=16 && starts(bytes.subspan(4),"ftyp",4)) {
        // Check the major and compatible brands, skipping the minor version.
        // An AVIF may also carry the general HEIF compatibility brand.
        size_t size=be32(bytes.data());
        if (size<16 || size>bytes.size() || size%4) return nullptr;
        bool heif=false;
        for (size_t i=8;i<min<size_t>(size,256);i+=4) {
            if (i==12) continue;
            std::string_view brand(reinterpret_cast<const char*>(bytes.data()+i),4);
            if (brand=="crx ") return L"Camera RAW";
            if (brand=="avif" || brand=="avis") return L"AVIF";
            if (brand=="heic" || brand=="heix" || brand=="mif1" || brand=="msf1" ||
                brand=="hevc" || brand=="hevx" || brand=="heim" || brand=="heis") heif=true;
        }
        if (heif) return L"HEIC";
    }
    return nullptr;
}

const codec::Api& codecs() {
    // The extra readers are shipped beside the app. Never search the photo
    // folder or PATH for executable code, even when started from Explorer.
    static const codec::Api* api=[]() -> const codec::Api* {
        wstring path(32768,0);
        auto size=GetModuleFileNameW(nullptr,path.data(),DWORD(path.size()));
        if (size==0 || size>=path.size()) return nullptr;
        path.resize(size);
        path=folder(path)+L"codecs\\ViewerFormats.dll";
        auto module=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!module) return nullptr;
        auto address=GetProcAddress(module,"viewerCodecs");
        codec::Entry entry{};
        static_assert(sizeof(entry)==sizeof(address));
        std::memcpy(&entry,&address,sizeof(entry));
        const auto* result=entry?entry():nullptr;
        return result && result->version==codec::version?result:nullptr;
    }();
    require(api,Error::codec);
    return *api;
}
void checked(codec::Status status) {
    switch (status) {
    case codec::Status::ok: return;
    case codec::Status::invalid: throw Error::damaged;
    case codec::Status::tooLarge: throw Error::tooLarge;
    case codec::Status::unsupported: throw Error::unsupported;
    default: throw Error::codec;
    }
}

int exifOrientation(ByteSpan s) {
    if (starts(s,"Exif\0\0",6)) s=s.subspan(6);
    bool little=starts(s,"II*\0",4);
    if (s.size()<8 || (!little && !starts(s,"MM\0*",4))) return 1;
    auto word = [s,little](size_t k){
        return little ? s[k] | s[k+1]<<8 : s[k]<<8 | s[k+1];
    };
    size_t k=little ? unsigned(word(4))|(unsigned(word(6))<<16) : be32(s.data()+4);
    if (k+2>s.size()) return 1;
    int count=word(k); k+=2;
    for (int i=0; i<count && k+12<=s.size(); ++i,k+=12) {
        if (word(k)==274 && word(k+2)==3) {
            int value=word(k+8);
            return value>=1 && value<=8 ? value : 1;
        }
    }
    return 1;
}
int pngOrientation(ByteSpan data) {
    for (size_t k=8; k+12<=data.size();) {
        size_t length=be32(data.data()+k);
        if (k+length+12>data.size()) break;
        if (starts(data.subspan(k+4),"eXIf",4)) return exifOrientation(data.subspan(k+8,length));
        k+=length+12;
    }
    return 1;
}

int field(IWICMetadataQueryReader* reader, const wchar_t* key, int fallback=0) {
    if (!reader) return fallback;
    PROPVARIANT v{};
    int value=fallback;
    if (SUCCEEDED(reader->GetMetadataByName(key,&v))) {
        if (v.vt==VT_UI1) value=v.bVal;
        else if (v.vt==VT_UI2) value=v.uiVal;
        else if (v.vt==VT_UI4) value=int(v.ulVal);
        else if (v.vt==VT_BOOL) value=v.boolVal!=VARIANT_FALSE;
    }
    PropVariantClear(&v);
    return value;
}

// NETSCAPE stores repeats after the initial play. WebP stores total plays.
int gifPlays(ByteSpan s) {
    require(s.size()>=13);
    auto table = [](uint8_t flags) -> size_t { return (flags&128) ? 6u<<(flags&7) : 0; };
    size_t k=13+table(s[10]);
    while (k<s.size()) {
        uint8_t type=s[k++];
        if (type==0x21 && k<s.size()) {
            uint8_t label=s[k++];
            if (label==0xff && k+16<=s.size() && s[k]==11 &&
                (starts(s.subspan(k+1),"NETSCAPE2.0",11)||starts(s.subspan(k+1),"ANIMEXTS1.0",11)) &&
                s[k+12]==3 && s[k+13]==1) {
                int repeats=s[k+14]|(s[k+15]<<8);
                return repeats ? repeats+1 : 0;
            }
        } else if (type==0x2c && k+10<=s.size()) {
            k+=10+table(s[k+8]);
        } else break;
        while (k<s.size() && s[k]) k+=size_t(s[k])+1;
        ++k;
    }
    return 1;
}

struct Color {
    cmsHTRANSFORM transform{};
    bool cmyk{}, gray{};
    ~Color() { if (transform) cmsDeleteTransform(transform); }
    void init(ByteSpan data, bool allowCmyk=false, bool allowGray=false) {
        if (data.empty() || data.size()>maxProfile) return;
        auto in=cmsOpenProfileFromMem(data.data(),cmsUInt32Number(data.size()));
        if (!in) return;
        auto out=cmsCreate_sRGBProfile();
        auto space=cmsGetColorSpace(in);
        cmyk=allowCmyk && space==cmsSigCmykData;
        gray=allowGray && space==cmsSigGrayData;
        if (out && (space==cmsSigRgbData || cmyk || gray)) {
            auto type=cmyk?TYPE_CMYK_8:gray?TYPE_GRAYA_8:TYPE_BGRA_8;
            transform=cmsCreateTransform(in,type,out,TYPE_BGRA_8,INTENT_PERCEPTUAL,
                                         cmyk?0:cmsFLAGS_COPY_ALPHA);
        }
        if (!transform) cmyk=gray=false;
        if (out) cmsCloseProfile(out);
        cmsCloseProfile(in);
    }
    void fromFrame(IWICImagingFactory* factory, IWICBitmapFrameDecode* frame) {
        UINT n=0;
        ComPtr<IWICColorContext> context;
        if (FAILED(factory->CreateColorContext(&context))) return;
        IWICColorContext* ptr=context.Get();
        if (FAILED(frame->GetColorContexts(1,&ptr,&n)) || !n) return;
        UINT size=0;
        if (FAILED(context->GetProfileBytes(0,nullptr,&size)) || !size || size>maxProfile) return;
        Buffer bytes(size);
        WICPixelFormatGUID format{};
        frame->GetPixelFormat(&format);
        if (SUCCEEDED(context->GetProfileBytes(size,bytes.data(),&size)))
            init(bytes,format==GUID_WICPixelFormat32bppCMYK || format==GUID_WICPixelFormat64bppCMYK,
                 format==GUID_WICPixelFormat8bppGray || format==GUID_WICPixelFormat16bppGray);
    }
    void apply(Pixels& pixels) const {
        if (transform && gray) {
            Buffer row(size_t(pixels.w)*2);
            for (int y=0;y<pixels.h;++y) {
                auto source=pixels.data.data()+size_t(y)*pixels.w;
                for (int x=0;x<pixels.w;++x) {
                    row[2*x]=uint8_t(source[x]);
                    row[2*x+1]=uint8_t(source[x]>>24);
                }
                cmsDoTransform(transform,row.data(),source,pixels.w);
            }
        } else if (transform) {
            cmsDoTransform(transform,pixels.data.data(),pixels.data.data(),cmsUInt32Number(pixels.data.size()));
        }
        if (cmyk) {
            for (auto& c:pixels.data) c|=0xff000000;
            return;
        }
        for (auto& c:pixels.data) {
            unsigned a=c>>24;
            if (a==255) continue;
            if (a==0) { c=0; continue; }
            c=(a<<24)|((((c>>16&255)*a+127)/255)<<16)|((((c>>8&255)*a+127)/255)<<8)|(((c&255)*a+127)/255);
        }
    }
};

void plan(Image& im, const Request& req) {
    dimensions(im.width,im.height);
    if (req.crop.w) {
        const auto& r=req.crop;
        require(r.x>=0 && r.y>=0 && r.w>0 && r.h>0 && r.x<=im.width-r.w && r.y<=im.height-r.h,Error::changed);
        im.region=r;
        dimensions(r.w,r.h,18000000);
        im.pixels.resize(r.w,r.h);
    } else {
        im.region={0,0,im.width,im.height};
        bool swap=Orientation::fromExif(im.orientation).swap != bool(req.turns&1);
        int w=max(1,swap?req.height:req.width), h=max(1,swap?req.width:req.height);
        double f=min({1.0,double(w)/im.width,double(h)/im.height,
                      std::sqrt(12500000.0/(double(im.width)*im.height))});
        im.pixels.resize(max(1,int(std::lround(im.width*f))),max(1,int(std::lround(im.height*f))));
    }
}

void convert(IWICImagingFactory* factory, IWICBitmapSource* src, Pixels& dst,
             const Rect& rect, bool straight, bool crop, bool cmyk=false) {
    ComPtr<IWICBitmapScaler> scaler;
    if (!crop && (dst.w!=rect.w || dst.h!=rect.h)) {
        check(factory->CreateBitmapScaler(&scaler));
        check(scaler->Initialize(src,dst.w,dst.h,WICBitmapInterpolationModeFant));
        src=scaler.Get();
    }
    ComPtr<IWICFormatConverter> converter;
    check(factory->CreateFormatConverter(&converter));
    check(converter->Initialize(src,cmyk?GUID_WICPixelFormat32bppCMYK:straight?GUID_WICPixelFormat32bppBGRA:GUID_WICPixelFormat32bppPBGRA,
                                WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
    WICRect box{rect.x,rect.y,rect.w,rect.h};
    check(converter->CopyPixels(crop?&box:nullptr,dst.w*4,UINT(dst.data.size()*4),
                                reinterpret_cast<BYTE*>(dst.data.data())));
}
} // namespace

wstring filename(const wstring& path) { return path.substr(path.find_last_of(L"\\/")+1); }
wstring folder(const wstring& path) { return path.substr(0,path.find_last_of(L"\\/")+1); }
bool localPath(const wstring& path) {
    if (path.size()<3 || path[1]!=L':' || (path[2]!=L'\\' && path[2]!=L'/')) return false;
    wchar_t root[]{path[0],L':',L'\\',0};
    return GetDriveTypeW(root)!=DRIVE_REMOTE;
}

wstring formatFor(const wstring& path) {
    auto dot=path.find_last_of(L'.');
    if (dot==wstring::npos) return {};
    auto ext=std::wstring_view(path).substr(dot+1);
    for (const auto& type:fileTypes) {
        bool match=false;
        forEachExtension(type,[&](std::wstring_view name) {
            if (name.size()==ext.size() && !_wcsnicmp(ext.data(),name.data(),name.size())) match=true;
        });
        if (match) return wstring(type.name);
    }
    return {};
}
bool supported(const wstring& name) { return !formatFor(name).empty(); }


struct Decoder::Impl {
    struct Animation {
        Buffer bytes;
        ComPtr<IWICStream> stream;
        ComPtr<IWICBitmapDecoder> wic;
        WebPAnimDecoder* web{};
        void* reader{};
        Container container;
        Color color;
        Pixels canvas, restore;
        int w{}, h{}, orientation{1}, index{}, count{}, timestamp{};
        uint32_t play{},plays{};
        Rect previous{};
        int disposal{};
        ~Animation() {
            if (web) WebPAnimDecoderDelete(web);
            if (reader) codecs().close(reader);
        }
    };
    ComPtr<IWICImagingFactory> factory;
    std::unique_ptr<Animation> active;

    void createFactory() {
        if (!factory) check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,
                                             IID_PPV_ARGS(factory.GetAddressOf())));
    }

    void fromCodec(Animation& a,codec::Frame f,const Request& req, Image& im) {
        dimensions(f.width,f.height,f.delay?maxAnimationPixels:maxStillPixels);
        require(f.rgba && f.delay>=0);
        im.width=f.width; im.height=f.height; im.orientation=f.orientation;
        im.duration=f.delay; im.last=f.last;
        if (im.duration) {
            require(!a.w || (a.w==im.width && a.h==im.height));
            a.w=im.width; a.h=im.height;
            im.region={0,0,im.width,im.height};
            im.pixels.resize(im.width,im.height);
        } else plan(im,req);
        if (im.pixels.w==im.region.w && im.pixels.h==im.region.h) {
            const Rect& r=im.region;
            for (int y=0;y<r.h;++y) {
                auto* src=f.rgba+4*(size_t(y+r.y)*im.width+r.x);
                auto* dst=im.pixels.data.data()+size_t(y)*r.w;
                for (int x=0;x<r.w;++x,src+=4)
                    dst[x]=(uint32_t(src[3])<<24)|(src[0]<<16)|(src[1]<<8)|src[2];
            }
        } else {
            createFactory();
            ComPtr<IWICBitmap> bitmap;
            auto& pixelFormat=f.premultiplied ? GUID_WICPixelFormat32bppPRGBA : GUID_WICPixelFormat32bppRGBA;
            check(factory->CreateBitmapFromMemory(im.width,im.height,pixelFormat,im.width*4,
                                                   UINT(im.width*im.height*4),f.rgba,&bitmap));
            convert(factory.Get(),bitmap.Get(),im.pixels,im.region,!f.premultiplied,false);
        }
        if (!f.premultiplied) a.color.apply(im.pixels);
    }

    void extended(Animation& a,const Request& req,Image& im) {
        codec::Frame f;
        checked(codecs().open(im.format.c_str(),a.bytes.data(),a.bytes.size(),&a.reader,&f));
        if (f.profile && f.profileSize && !f.premultiplied) a.color.init({f.profile,f.profileSize});
        fromCodec(a,f,req,im);
    }

    void gifFrame(Animation& a, Image& out) {
        ComPtr<IWICBitmapFrameDecode> frame;
        check(a.wic->GetFrame(a.index,&frame));
        UINT w,h;
        check(frame->GetSize(&w,&h));
        dimensions(w,h,maxAnimationPixels);
        ComPtr<IWICMetadataQueryReader> meta;
        frame->GetMetadataQueryReader(&meta);
        int x=field(meta.Get(),L"/imgdesc/Left"), y=field(meta.Get(),L"/imgdesc/Top");
        require(x>=0 && y>=0 && x<=a.w-int(w) && y<=a.h-int(h));
        out.duration=max(10,field(meta.Get(),L"/grctlext/Delay")*10);
        if (!a.index) {
            a.canvas.resize(a.w,a.h);
            std::fill(a.canvas.data.begin(),a.canvas.data.end(),0);
        } else if (a.disposal==2) {
            auto r=a.previous;
            for (int j=0;j<r.h;++j)
                std::fill_n(a.canvas.data.begin()+(j+r.y)*a.w+r.x,r.w,0);
        } else if (a.disposal==3) {
            a.canvas.data.swap(a.restore.data);
        }
        a.disposal=field(meta.Get(),L"/grctlext/Disposal");
        if (a.disposal==3) a.restore=a.canvas;
        a.previous={x,y,int(w),int(h)};
        Pixels patch;
        patch.resize(w,h);
        convert(factory.Get(),frame.Get(),patch,{0,0,int(w),int(h)},false,false);
        for (int j=0;j<int(h);++j) {
            auto dst=a.canvas.data.data()+(j+y)*a.w+x;
            auto src=patch.data.data()+j*w;
            for (int i=0;i<int(w);++i) if (src[i]>>24) dst[i]=src[i];
        }
        out.pixels=a.canvas;
    }

    void pngFrame(Animation& a,Image& im) {
        auto& f=a.container.frames.at(a.index);
        if (!a.index) {
            a.canvas.resize(a.w,a.h);
            std::fill(a.canvas.data.begin(),a.canvas.data.end(),0);
        } else if (a.disposal==1) {
            auto r=a.previous;
            for (int y=0;y<r.h;++y)
                std::fill_n(a.canvas.data.begin()+(y+r.y)*a.w+r.x,r.w,0);
        } else if (a.disposal==2) {
            a.canvas.data.swap(a.restore.data);
        }
        if (f.disposal==2) a.restore=a.canvas;
        a.disposal=f.disposal;
        a.previous=f.rect;
        Animation encoded;
        encoded.bytes=a.container.makePng(a.index);
        Image patch;
        patch.format=L"PNG";
        auto r=f.rect;
        windows(encoded,{L"",r.w,r.h},patch);
        require(patch.pixels.w==r.w && patch.pixels.h==r.h);
        for (int y=0;y<r.h;++y) {
            auto* dst=a.canvas.data.data()+(y+r.y)*a.w+r.x;
            auto* src=patch.pixels.data.data()+y*r.w;
            for (int x=0;x<r.w;++x) {
                uint32_t p=src[x],q=dst[x];
                unsigned remain=255-(p>>24);
                if (!f.over || !remain) dst[x]=p;
                else if (remain!=255) {
                    for (int shift=0;shift<32;shift+=8)
                        p+=((((q>>shift)&255)*remain+127)/255)<<shift;
                    dst[x]=p;
                }
            }
        }
        im.duration=f.delay;
        im.pixels=a.canvas;
    }

    void cursorFrame(Animation& a,Image& im) {
        const auto& table=a.container;
        const auto& f=table.frames.at(table.sequence.at(a.index));
        Animation encoded;
        encoded.bytes=largestIcon(f.pieces[0]);
        Image frame;
        frame.format=L"ICO";
        windows(encoded,{L"",256,256},frame);
        dimensions(frame.width,frame.height,maxAnimationPixels);
        require(frame.width<=256 && frame.height<=256 &&
                (!a.w || (frame.width==a.w && frame.height==a.h)));
        im.width=a.w=frame.width;
        im.height=a.h=frame.height;
        im.region=frame.region;
        im.duration=table.rates.at(a.index);
        im.pixels=std::move(frame.pixels);
    }

    void motionJpegFrame(Animation& a,Image& im) {
        auto data=a.container.frames.at(a.index).pieces.at(0);
        Animation encoded;
        encoded.bytes.assign(data.begin(),data.end());
        Image frame;
        frame.format=L"JPEG";
        windows(encoded,{L"",100000,100000},frame,true);
        require(!a.w || (frame.width==a.w && frame.height==a.h && frame.orientation==a.orientation));
        im.width=a.w=frame.width;
        im.height=a.h=frame.height;
        im.orientation=a.orientation=frame.orientation;
        im.pixels=std::move(frame.pixels);
        im.region=frame.region;
        im.duration=40; // Raw JPEG streams have no time base. Use 25 frames/s.
    }

    void advance(Animation& a, Image& im) {
        if (a.reader) {
            codec::Frame f;
            checked(codecs().next(a.reader,&f));
            fromCodec(a,f,{},im);
            return;
        }
        if (a.index==a.count) {
            a.index=0;
            ++a.play;
            if (a.plays && a.play>=a.plays) a.play=0;
            if (a.web) WebPAnimDecoderReset(a.web);
            a.timestamp=0;
        }
        im.width=a.w; im.height=a.h; im.orientation=a.orientation;
        im.region={0,0,a.w,a.h};
        if (a.web) {
            uint8_t* frame=nullptr;
            int end=0;
            require(WebPAnimDecoderGetNext(a.web,&frame,&end)!=0);
            im.duration=max(1,end-a.timestamp);
            a.timestamp=end;
            im.pixels.resize(a.w,a.h);
            std::memcpy(im.pixels.data.data(),frame,im.pixels.data.size()*4);
            a.color.apply(im.pixels);
        } else if (a.container.jpeg) {
            motionJpegFrame(a,im);
        } else if (!a.container.sequence.empty()) {
            cursorFrame(a,im);
        } else if (!a.container.frames.empty()) {
            pngFrame(a,im);
        } else {
            gifFrame(a,im);
        }
        im.last=(++a.index==a.count && a.play+1==a.plays);
        if (a.count==1) im.duration=0;
    }

    void webp(Animation& a, const Request& req, Image& im) {
        auto data=a.bytes.data();
        auto length=a.bytes.size();
        WebPDecoderConfig config;
        require(WebPInitDecoderConfig(&config)!=0);
        require(WebPGetFeatures(data,length,&config.input)==VP8_STATUS_OK);
        im.width=config.input.width;
        im.height=config.input.height;
        dimensions(im.width,im.height,maxStillPixels);
        WebPData file{data,length};
        std::unique_ptr<WebPDemuxer,decltype(&WebPDemuxDelete)> demux(WebPDemux(&file),WebPDemuxDelete);
        require(bool(demux));
        WebPChunkIterator chunk{};
        if (WebPDemuxGetChunk(demux.get(),"EXIF",1,&chunk)) {
            im.orientation=exifOrientation({chunk.chunk.bytes,chunk.chunk.size});
            WebPDemuxReleaseChunkIterator(&chunk);
        }
        if (WebPDemuxGetChunk(demux.get(),"ICCP",1,&chunk)) {
            a.color.init({chunk.chunk.bytes,chunk.chunk.size});
            WebPDemuxReleaseChunkIterator(&chunk);
        }
        if (config.input.has_animation) {
            dimensions(im.width,im.height,maxAnimationPixels);
            require(length<=maxAnimationBytes,Error::tooLarge);
            WebPAnimDecoderOptions options;
            require(WebPAnimDecoderOptionsInit(&options)!=0);
            options.color_mode=MODE_BGRA;
            a.web=WebPAnimDecoderNew(&file,&options);
            require(a.web);
            WebPAnimInfo meta;
            require(WebPAnimDecoderGetInfo(a.web,&meta)!=0);
            a.w=meta.canvas_width; a.h=meta.canvas_height;
            require(a.w==im.width && a.h==im.height && meta.frame_count>0 && meta.frame_count<=100000,Error::tooLarge);
            a.orientation=im.orientation;
            a.count=meta.frame_count; a.plays=meta.loop_count;
            advance(a,im);
            return;
        }
        plan(im,req);
        if (req.crop.w) {
            config.options.use_cropping=1;
            config.options.crop_left=req.crop.x; config.options.crop_top=req.crop.y;
            config.options.crop_width=req.crop.w; config.options.crop_height=req.crop.h;
        } else if (im.width!=im.pixels.w || im.height!=im.pixels.h) {
            config.options.use_scaling=1;
            config.options.scaled_width=im.pixels.w; config.options.scaled_height=im.pixels.h;
        }
        config.output.colorspace=MODE_BGRA;
        config.output.is_external_memory=1;
        config.output.u.RGBA.rgba=reinterpret_cast<uint8_t*>(im.pixels.data.data());
        config.output.u.RGBA.stride=im.pixels.w*4;
        config.output.u.RGBA.size=im.pixels.data.size()*4;
        auto status=WebPDecode(data,length,&config);
        WebPFreeDecBuffer(&config.output);
        require(status==VP8_STATUS_OK,status==VP8_STATUS_OUT_OF_MEMORY?Error::tooLarge:Error::damaged);
        a.color.apply(im.pixels);
    }

    void windows(Animation& a, const Request& req, Image& im, bool moving=false) {
        createFactory();
        check(factory->CreateStream(&a.stream));
        check(a.stream->InitializeFromMemory(a.bytes.data(),DWORD(a.bytes.size())));
        bool heif=im.format==L"HEIC" || im.format==L"AVIF";
        if (heif) {
            auto hr=factory->CreateDecoderFromStream(a.stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&a.wic);
            require(SUCCEEDED(hr),Error::codec);
            GUID guid{};
            check(a.wic->GetContainerFormat(&guid));
            require(guid==GUID_ContainerFormatHeif,Error::unsupported);
        } else {
            auto& clsid = im.format==L"JPEG" || im.format==L"MPO" || im.format==L"Embedded JPEG preview" ? CLSID_WICJpegDecoder :
                          im.format==L"PNG" || starts(a.bytes,"\x89PNG",4) ? CLSID_WICPngDecoder :
                          im.format==L"TIFF" ? CLSID_WICTiffDecoder :
                          im.format==L"ICO" || im.format==L"CUR" ? CLSID_WICIcoDecoder :
                          im.format==L"JPEG XR" ? CLSID_WICWmpDecoder :
                          im.format==L"BMP" ? CLSID_WICBmpDecoder : CLSID_WICGifDecoder;
            check(CoCreateInstance(clsid,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(a.wic.GetAddressOf())));
            check(a.wic->Initialize(a.stream.Get(),WICDecodeMetadataCacheOnDemand));
        }
        if (im.format==L"GIF") {
            require(a.bytes.size()>=13);
            a.w=a.bytes[6]|(a.bytes[7]<<8); a.h=a.bytes[8]|(a.bytes[9]<<8);
            dimensions(a.w,a.h,maxAnimationPixels);
            require(a.bytes.size()<=maxAnimationBytes,Error::tooLarge);
            UINT count=0;
            check(a.wic->GetFrameCount(&count));
            require(count>0 && count<=100000,Error::tooLarge);
            a.count=count;
            a.plays=gifPlays(a.bytes);
            advance(a,im);
            return;
        }
        ComPtr<IWICBitmapFrameDecode> frame;
        auto hr=a.wic->GetFrame(0,&frame);
        require(SUCCEEDED(hr),heif?Error::codec:Error::damaged);
        UINT w,h;
        check(frame->GetSize(&w,&h));
        dimensions(w,h,moving ? maxAnimationPixels : im.format==L"JPEG" ? maxJpegPixels : maxStillPixels);
        im.width=int(w); im.height=int(h);
        if (im.format==L"PNG") im.orientation=pngOrientation(a.bytes);
        else {
            ComPtr<IWICMetadataQueryReader> meta;
            if (SUCCEEDED(frame->GetMetadataQueryReader(&meta))) {
                im.orientation=field(meta.Get(),L"/app1/ifd/{ushort=274}",
                                     field(meta.Get(),L"/ifd/{ushort=274}",1));
            }
        }
        plan(im,req);
        a.color.fromFrame(factory.Get(),frame.Get());
        convert(factory.Get(),frame.Get(),im.pixels,im.region,a.color.transform!=nullptr,req.crop.w>0,a.color.cmyk);
        if (a.color.transform) a.color.apply(im.pixels);
    }

    void load(const Request& req, Image& im) {
        im.format=formatFor(req.path);
        auto a=std::make_unique<Animation>();
        a->bytes=readFile(req.path,im);
        if (auto detected=headerFormat(a->bytes,im.format)) im.format=detected;
        require(!im.format.empty(),Error::unsupported);
        if (req.jpegOnly) require(im.format==L"JPEG",Error::unsupported);
        if (im.format==L"WebP") webp(*a,req,im);
        else if (im.format==L"PNG" && a->container.parsePng(a->bytes)) {
            im.format=L"APNG";
            a->w=a->container.width;
            a->h=a->container.height;
            a->count=int(a->container.frames.size());
            a->plays=a->container.plays;
            a->orientation=pngOrientation(a->bytes);
            advance(*a,im);
        } else if (im.format==L"ANI") {
            a->container.parseAni(a->bytes);
            a->count=int(a->container.sequence.size());
            advance(*a,im);
        } else if (im.format==L"Motion JPEG") {
            a->container.parseMjpeg(a->bytes);
            a->count=int(a->container.frames.size());
            advance(*a,im);
        } else if (im.format==L"Krita" || im.format==L"OpenRaster") {
            a->bytes=mergedPng(a->bytes);
            windows(*a,req,im);
        } else if (im.format==L"Embedded JPEG preview") {
            a->bytes=embeddedJpeg(a->bytes);
            windows(*a,req,im);
        } else if (im.format==L"JPEG" || im.format==L"MPO" || im.format==L"PNG" || im.format==L"GIF" ||
                   im.format==L"TIFF" || im.format==L"JPEG XR" || im.format==L"BMP" ||
                   im.format==L"ICO" || im.format==L"CUR" || im.format==L"ICNS") {
            if (im.format==L"BMP" && !starts(a->bytes,"BM",2)) a->bytes=wrapDib(a->bytes);
            if (im.format==L"ICO" || im.format==L"CUR") a->bytes=largestIcon(a->bytes);
            if (im.format==L"ICNS") a->bytes=macIcon(a->bytes);
            windows(*a,req,im);
        } else {
            try { extended(*a,req,im); }
            catch (Error e) {
                if (im.format==L"Camera RAW" && !a->reader && (e==Error::damaged || e==Error::unsupported)) {
                    a->bytes=embeddedJpeg(a->bytes);
                    im.format=L"Embedded JPEG preview";
                    windows(*a,req,im);
                    return;
                }
                // If someone copied just the EXE, preserve installed WIC support.
                if (e!=Error::codec || (im.format!=L"HEIC" && im.format!=L"AVIF")) throw;
                windows(*a,req,im);
            }
        }
        if (im.duration) active=std::move(a);
        else if (a->count==1) {
            // A single-frame file still needs the normal still-image contract
            // for detail tiles, clipboard strips, resize and fit requests.
            auto full=std::move(im.pixels);
            plan(im,req);
            if (!req.crop.w && im.pixels.w==full.w && im.pixels.h==full.h) {
                im.pixels=std::move(full);
            } else {
                createFactory();
                ComPtr<IWICBitmap> bitmap;
                check(factory->CreateBitmapFromMemory(full.w,full.h,GUID_WICPixelFormat32bppPBGRA,full.w*4,
                    UINT(full.data.size()*4),reinterpret_cast<BYTE*>(full.data.data()),&bitmap));
                convert(factory.Get(),bitmap.Get(),im.pixels,im.region,false,req.crop.w>0);
            }
        }
    }
};

Decoder::Decoder() : p(std::make_unique<Impl>()) {}
Decoder::~Decoder()=default;
void Decoder::clear() { p->active.reset(); }
Image Decoder::open(const Request& req) {
    clear();
    Image im;
    try { p->load(req,im); }
    catch (Error e) { im.error=e; }
    catch (const std::bad_alloc&) { im.error=Error::tooLarge; }
    catch (...) { im.error=Error::damaged; }
    if (im.error!=Error::none) im.pixels={};
    return im;
}
Image Decoder::next() {
    Image im;
    try {
        require(p->active!=nullptr);
        p->advance(*p->active,im);
    }
    catch (Error e) { im.error=e; }
    catch (...) { im.error=Error::tooLarge; }
    if (im.error!=Error::none) clear();
    return im;
}
} // namespace iv
