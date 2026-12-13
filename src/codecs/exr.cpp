#include "reader.hpp"
#define TINYEXR_IMPLEMENTATION
#define TINYEXR_USE_OPENMP 0
#include <tinyexr.h>

namespace iv::codec {
namespace {
struct Header {
    EXRHeader value{};
    Header() { InitEXRHeader(&value); }
    ~Header() { FreeEXRHeader(&value); }
};
uint8_t channel(float value,bool alpha) {
    if (!std::isfinite(value)) return 0;
    value=std::clamp(value,0.f,1.f);
    if (!alpha)
        value=value<=.0031308f ? 12.92f*value : 1.055f*std::pow(value,1.f/2.4f)-.055f;
    return uint8_t(std::lround(value*255));
}
} // namespace

Handle exr(Input data) {
    EXRVersion version{};
    check(ParseEXRVersionFromMemory(&version,data.data(),data.size())==TINYEXR_SUCCESS);
    check(!version.multipart && !version.non_image,Status::unsupported);
    Header header;
    check(ParseEXRHeaderFromMemory(&header.value,&version,data.data(),data.size(),nullptr)==TINYEXR_SUCCESS);
    const auto& area=header.value.data_window;
    int64_t w=int64_t(area.max_x)-area.min_x+1,h=int64_t(area.max_y)-area.min_y+1;
    dimensions(w,h);
    // The EXR library holds float channels and a separate float RGBA buffer.
    check(header.value.num_channels>0 && header.value.num_channels<=16 &&
          w*h*(4+header.value.num_channels)<=128000000,Status::tooLarge);
    float* rgba=nullptr;
    int width=0,height=0;
    int status=LoadEXRFromMemory(&rgba,&width,&height,data.data(),data.size(),nullptr);
    std::unique_ptr<float,decltype(&std::free)> freePixels(rgba,std::free);
    check(status==TINYEXR_SUCCESS && rgba && w==width && h==height);
    auto out=std::make_unique<Reader>();
    out->allocate(width,height);
    for (size_t i=0;i<out->pixels.size();++i) out->pixels[i]=channel(rgba[i],i%4==3);
    return out;
}
} // namespace iv::codec
