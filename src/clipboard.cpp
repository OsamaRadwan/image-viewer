#include "app.hpp"
#include "file_identity.hpp"
#include <shlobj.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <cstring>

namespace iv {
namespace {
using Microsoft::WRL::ComPtr;

// Own the movable block until SetClipboardData succeeds. A failed preparation
// or superseded request releases all of its blocks without touching Windows' clipboard.
struct LockedBlock {
    HGLOBAL handle;
    void* data;
    explicit LockedBlock(HGLOBAL block) : handle(block), data(block?GlobalLock(block):nullptr) {}
    ~LockedBlock() { if (data) GlobalUnlock(handle); }
};

ClipboardBlock fileList(const CopyRequest& request,ClipboardBlock& effect) {
    if (!request.includeFile || !request.original.identified || !localPath(request.path)) return {};
    HANDLE file=CreateFileW(ioPath(request.path).c_str(),FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if (file==INVALID_HANDLE_VALUE) return {};
    BY_HANDLE_FILE_INFORMATION info{};
    bool valid=GetFileInformationByHandle(file,&info) &&
        !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_DIRECTORY)) &&
        fileIdentity(info)==request.original;
    CloseHandle(file);
    if (!valid) return {};
    effect.reset(GlobalAlloc(GHND,sizeof(DWORD)));
    LockedBlock preference(effect.get());
    if (!preference.data) return {};
    *static_cast<DWORD*>(preference.data)=DROPEFFECT_COPY;
    // CF_HDROP contains a double-NUL-terminated list of absolute Unicode paths.
    ClipboardBlock block(GlobalAlloc(GHND,sizeof(DROPFILES)+(request.path.size()+2)*sizeof(wchar_t)));
    LockedBlock lock(block.get());
    auto drop=static_cast<DROPFILES*>(lock.data);
    if (!drop) return {};
    drop->pFiles=sizeof(*drop);
    drop->fWide=TRUE;
    std::memcpy(drop+1,request.path.data(),request.path.size()*sizeof(wchar_t));
    return block;
}

// Clipboard PNG is optional. Consumers that understand it can preserve alpha
// even when their Windows bitmap importer always flattens transparent pixels.
ClipboardBlock transparentPng(UINT w,UINT h,uint32_t* bottomUp) {
    ComPtr<IStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    if (FAILED(CreateStreamOnHGlobal(nullptr,FALSE,&stream))) return {};
    WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;
    bool ok=SUCCEEDED(CoCreateInstance(CLSID_WICPngEncoder,nullptr,CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(encoder.GetAddressOf()))) &&
        SUCCEEDED(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache)) &&
        SUCCEEDED(encoder->CreateNewFrame(&frame,nullptr)) && SUCCEEDED(frame->Initialize(nullptr)) &&
        SUCCEEDED(frame->SetSize(w,h)) && SUCCEEDED(frame->SetPixelFormat(&format)) &&
        format==GUID_WICPixelFormat32bppBGRA;
    for (UINT y=h;ok && y>0;--y) {
        auto row=reinterpret_cast<BYTE*>(bottomUp+size_t(y-1)*w);
        ok=SUCCEEDED(frame->WritePixels(1,w*4,w*4,row));
    }
    ok=ok && SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit());
    frame.Reset();
    encoder.Reset();
    HGLOBAL handle{};
    GetHGlobalFromStream(stream.Get(),&handle);
    stream.Reset();
    ClipboardBlock result(handle);
    if (!ok) return {};
    return result;
}

uint32_t straight(uint32_t pixel) {
    unsigned alpha=pixel>>24;
    if (alpha==255) return pixel;
    if (!alpha) return 0;
    auto channel=[alpha](unsigned value) {
        return std::min(255u,((value&255u)*255u+alpha/2)/alpha);
    };
    return (alpha<<24)|(channel(pixel>>16)<<16)|(channel(pixel>>8)<<8)|channel(pixel);
}

void prepareBitmap(const CopyRequest& request,CopyResult& result,
                   const std::atomic<uint64_t>& current,uint64_t ticket) {
    const auto o=request.orientation;
    const int w=o.swap?request.height:request.width, h=o.swap?request.width:request.height;
    const size_t bytes=size_t(w)*h*4;
    result.bitmap.reset(GlobalAlloc(GHND,sizeof(BITMAPV5HEADER)+bytes));
    LockedBlock lock(result.bitmap.get());
    auto header=static_cast<BITMAPV5HEADER*>(lock.data);
    if (!header) throw Error::tooLarge;
    header->bV5Size=sizeof(*header);
    header->bV5Width=w;
    header->bV5Height=h;
    header->bV5Planes=1;
    header->bV5BitCount=32;
    header->bV5Compression=BI_BITFIELDS;
    header->bV5SizeImage=DWORD(bytes);
    header->bV5RedMask=0xff0000;
    header->bV5GreenMask=0xff00;
    header->bV5BlueMask=0xff;
    header->bV5AlphaMask=0xff000000;
    header->bV5CSType=0x73524742; // LCS_sRGB, defined as a multicharacter literal by MinGW.
    header->bV5Intent=LCS_GM_IMAGES;
    auto pixels=reinterpret_cast<uint32_t*>(header+1);

    // Walk raw source rows directly into the oriented, bottom-up DIB. Zoom,
    // panning and the viewer's background never enter this calculation.
    const int dx=o.reverseX?-1:1, dy=o.reverseY?w:-w;
    const int origin=(o.reverseX?w-1:0)+(o.reverseY?0:(h-1)*w);
    const int across=o.swap?dy:dx, down=o.swap?dx:dy;
    bool alpha=false;
    auto writeRows=[&](const Pixels& src,int firstRow) {
        // A 90-degree turn writes across thousands of scan lines. Work in
        // small tiles so adjacent writes stay in cache on large photographs.
        const int columns=o.swap?32:src.w;
        for (int top=0;top<src.h;top+=32) {
            if (current!=ticket) throw Error::changed;
            int bottom=std::min(src.h,top+32);
            for (int left=0;left<src.w;left+=columns) {
                int right=std::min(src.w,left+columns);
                for (int y=top;y<bottom;++y) {
                    auto dst=pixels+(origin+(firstRow+y)*down);
                    auto row=src.data.data()+size_t(y)*src.w;
                    for (int x=left;x<right;++x) {
                        uint32_t p=row[x];
                        if ((p>>24)!=255) { alpha=true; p=straight(p); }
                        dst[x*across]=p;
                    }
                }
            }
        }
    };
    if (!request.frame.data.empty()) {
        writeRows(request.frame,0);
    } else {
        // The fitted preview may be much smaller than the original. Decode
        // bounded strips so a second full-size photo is never needed in RAM.
        Decoder decoder;
        const int rows=(16000000/request.width)&~1; // WebP crop origins must be even.
        for (int y=0;y<request.height;y+=rows) {
            if (current!=ticket) throw Error::changed;
            Rect region{0,y,request.width,std::min(rows,request.height-y)};
            auto strip=decoder.open({request.path,0,0,0,region});
            if (strip.error!=Error::none) throw strip.error;
            if (request.original!=strip || request.width!=strip.width || request.height!=strip.height ||
                strip.region!=region || strip.pixels.w!=region.w || strip.pixels.h!=region.h) throw Error::changed;
            writeRows(strip.pixels,y);
        }
    }
    if (alpha) result.png=transparentPng(w,h,pixels);
}

void copyLoop(Copies& worker) {
    worker.run([](CopyRequest& request,auto& current,uint64_t ticket) {
        CopyResult result;
        result.sequence=request.sequence;
        try {
            prepareBitmap(request,result,current,ticket);
            result.file=fileList(request,result.dropEffect);
        } catch (Error e) { result.error=e; }
        catch (...) { result.error=Error::tooLarge; }
        return result;
    });
}

enum class Publication { success, superseded, failed };
Publication publish(HWND owner,CopyResult& result) {
    // Leave a newer clipboard item alone if the user copied something else
    // while the full-resolution decode was running.
    if (!OpenClipboard(owner)) return Publication::failed;
    struct Close { ~Close() { CloseClipboard(); } } close;
    if (GetClipboardSequenceNumber()!=result.sequence) return Publication::superseded;
    if (!EmptyClipboard()) return Publication::failed;
    auto put=[](UINT format,ClipboardBlock& block) {
        if (!format || !block || !SetClipboardData(format,block.get())) return false;
        block.release();
        return true;
    };
    bool png=result.png && put(RegisterClipboardFormatW(L"PNG"),result.png);
    bool bitmap=put(CF_DIBV5,result.bitmap);
    if (result.file && put(RegisterClipboardFormatW(CFSTR_PREFERREDDROPEFFECT),result.dropEffect))
        put(CF_HDROP,result.file);
    return bitmap || png ? Publication::success : Publication::failed;
}

void copyError(HWND owner,Error error) {
    auto reason=error==Error::none ? L"Windows couldn’t update the clipboard. Please try again." :
                error==Error::tooLarge ? L"There isn’t enough memory to copy this picture at full size." :
                L"The original picture is no longer available or has changed. Open it again and retry.";
    TaskDialog(owner,nullptr,L"Image Viewer",L"Couldn’t copy the image",reason,TDCBF_OK_BUTTON,nullptr,nullptr);
}
} // namespace

void App::clearCopyFeedback() {
    if (copied) KillTimer(hwnd,copyTimer);
    copied=copying=false;
}

void App::copyPicture() {
    if (!ready() || copying) return;
    clearCopyFeedback();
    try {
        CopyRequest request{path,image,image.width,image.height,view.orientation,turns==0,GetClipboardSequenceNumber()};
        // Freeze the displayed frame now, including while an animation plays.
        if (image.pixels.w==image.width && image.pixels.h==image.height) request.frame=image.pixels;
        if (!copyStarted) {
            copies.start(hwnd,copyReady,copyLoop);
            copyStarted=true;
        }
        copies.submit(std::move(request));
        copying=true;
        mouseActivity();
        refresh();
    } catch (...) {
        refresh();
        copyError(hwnd,Error::tooLarge);
    }
}

void App::gotCopy() {
    auto result=copies.take();
    if (!result) return;
    auto status=result->error==Error::none ? publish(hwnd,*result) : Publication::failed;
    // Navigation does not cancel a requested copy, but the next picture
    // should never display a success checkmark for the previous one.
    if (!copying) return;
    copying=false;
    copied=status==Publication::success;
    if (copied) {
        mouseActivity();
        SetTimer(hwnd,copyTimer,1500,nullptr);
    }
    refresh();
    if (status==Publication::failed) copyError(hwnd,result->error);
}
} // namespace iv
