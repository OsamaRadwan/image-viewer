#pragma once
#include "image_limits.hpp"
#include "codec_api.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace iv::codec {
using Input=std::span<const uint8_t>;
inline void check(bool test,Status failure=Status::invalid) {
    if (!test) throw failure;
}
inline void dimensions(int64_t w,int64_t h,bool moving=false) {
    check(w>0 && h>0);
    check(w<=100000 && h<=100000 && w*h<=(moving?maxAnimationPixels:maxStillPixels),Status::tooLarge);
}
inline int milliseconds(uint64_t duration,uint64_t rate) {
    check(rate>0);
    return int(std::clamp((duration*1000.0/rate)+0.5,1.0,2147483647.0));
}
class Reader {
public:
    Frame frame;
    std::vector<uint8_t> pixels,profile;
    virtual ~Reader()=default;
    void allocate(int w,int h,bool animated=false) {
        dimensions(w,h,animated);
        frame.width=w; frame.height=h;
        pixels.resize(size_t(w)*h*4);
        frame.rgba=pixels.data();
    }
    void setProfile() {
        frame.profile=profile.data();
        frame.profileSize=profile.size();
    }
    virtual void next() { throw Status::invalid; }
};
using Handle=std::unique_ptr<Reader>;
Handle heif(Input input);
Handle jxl(Input input);
Handle art(std::wstring_view type,Input input);
Handle exr(Input input);
Handle raw(Input input);
Handle svg(Input input);
Handle mng(Input input);
std::vector<uint8_t> inflateGzip(Input input);
Handle lottie(Input input);
} // namespace iv::codec
