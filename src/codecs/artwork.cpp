#include "reader.hpp"
#include <cstdlib>
#include <cstdio>
#include <mutex>
#define restrict __restrict__
#include <MagickCore/MagickCore.h>
#undef restrict

namespace iv::codec {
namespace {
using Exception=std::unique_ptr<ExceptionInfo,decltype(&DestroyExceptionInfo)>;
using Options=std::unique_ptr<ImageInfo,decltype(&DestroyImageInfo)>;
using Picture=std::unique_ptr<Image,decltype(&DestroyImageList)>;

// Only these readers are entered through MagickCore. File names, command
// strings, path specifiers and URLs never cross the boundary.
const char* coder(std::wstring_view name,Input bytes) {
    if (name==L"JPEG 2000")
        return bytes.size()>=2 && bytes[0]==0xff && bytes[1]==0x4f ? "J2K" : "JP2";
    if (name==L"PSD") return bytes.size()>=6 && bytes[5]==2?"PSB":"PSD";
    if (name==L"GIMP") return "XCF";
    if (name==L"Farbfeld") return "FARBFELD";
    if (name==L"PBM" || name==L"PGM" || name==L"PPM" || name==L"PAM" || name==L"PFM" || name==L"PNM") return "PNM";
    if (name==L"TGA") return "TGA";
    if (name==L"PCX") return "PCX";
    if (name==L"DDS") return "DDS";
    if (name==L"QOI") return "QOI";
    if (name==L"HDR") return "HDR";
    if (name==L"XBM") return "XBM";
    if (name==L"XPM") return "XPM";
    if (name==L"SGI") return "SGI";
    if (name==L"SUN") return "SUN";
    throw Status::unsupported;
}

void initialize() {
    MagickCoreGenesis(nullptr,MagickFalse);
    Exception e(AcquireExceptionInfo(),DestroyExceptionInfo);
    check(bool(e),Status::tooLarge);
    const char policy[]=R"xml(<policymap>
      <policy domain="delegate" rights="none" pattern="*"/>
      <policy domain="filter" rights="none" pattern="*"/>
      <policy domain="coder" rights="none" pattern="*"/>
      <policy domain="coder" rights="read" pattern="{DDS,DXT1,DXT5,FARBFELD,FF,HDR,J2C,J2K,JP2,JPC,PAM,PBM,PCX,PFM,PGM,PNM,PPM,PSB,PSD,QOI,RAS,SGI,SUN,TGA,XBM,XCF,XPM}"/>
      <policy domain="path" rights="none" pattern="*"/>
    </policymap>)xml";
    check(SetMagickSecurityPolicy(policy,e.get())!=MagickFalse,Status::unavailable);
    SetMagickResourceLimit(WidthResource,100000);
    SetMagickResourceLimit(HeightResource,100000);
    SetMagickResourceLimit(AreaResource,maxStillPixels);
    SetMagickResourceLimit(ListLengthResource,128);
    SetMagickResourceLimit(ThreadResource,2);
    SetMagickResourceLimit(MemoryResource,512ull*1024*1024);
    SetMagickResourceLimit(MapResource,0);
    SetMagickResourceLimit(DiskResource,0);
}
} // namespace

Handle art(std::wstring_view type,Input input) {
    auto code=coder(type,input);
    static std::once_flag init;
    std::call_once(init,initialize);
    Exception ex(AcquireExceptionInfo(),DestroyExceptionInfo);
    Options info(AcquireImageInfo(),DestroyImageInfo);
    check(ex && info,Status::tooLarge);
    std::snprintf(info->magick,sizeof(info->magick),"%s",code);
    info->affirm=MagickTrue;
    info->number_scenes=type==L"GIMP"?0:1;
    SetImageOption(info.get(),"psd:additional-info","none");
    Picture image(BlobToImage(info.get(),input.data(),input.size(),ex.get()),DestroyImageList);
    if (!image || ex->severity>=ErrorException) {
        if (ex->severity==ResourceLimitError || ex->severity==CacheError) throw Status::tooLarge;
        throw Status::invalid;
    }
    if (type==L"GIMP") {
        // XCF stores layers in place of a precomposited preview. The XCF
        // reader returns them in paint order, with their offsets and modes.
        check(input.size()>=26);
        auto extent=[&](size_t n) {
            return (uint32_t(input[n])<<24)|(input[n+1]<<16)|(input[n+2]<<8)|input[n+3];
        };
        dimensions(extent(14),extent(18));
        image->page.width=extent(14);
        image->page.height=extent(18);
        image->background_color.alpha_trait=BlendPixelTrait;
        image->background_color.alpha=0;
        image.reset(MergeImageLayers(image.get(),FlattenLayer,ex.get()));
        check(image && ex->severity<ErrorException);
    }
    dimensions(image->columns,image->rows);
    if (image->colorspace!=sRGBColorspace && image->colorspace!=GRAYColorspace)
        check(TransformImageColorspace(image.get(),sRGBColorspace,ex.get())!=MagickFalse);
    auto result=std::make_unique<Reader>();
    result->allocate(int(image->columns),int(image->rows));
    if (image->orientation>=TopLeftOrientation && image->orientation<=LeftBottomOrientation)
        result->frame.orientation=int(image->orientation);
    check(ExportImagePixels(image.get(),0,0,image->columns,image->rows,"RGBA",CharPixel,
                            result->pixels.data(),ex.get())!=MagickFalse);
    auto icc=GetImageProfile(image.get(),"icc");
    if (icc && GetStringInfoLength(icc)<=8388608 && image->colorspace==sRGBColorspace) {
        auto bytes=GetStringInfoDatum(icc);
        result->profile.assign(bytes,bytes+GetStringInfoLength(icc));
        result->setProfile();
    }
    return result;
}
} // namespace iv::codec
