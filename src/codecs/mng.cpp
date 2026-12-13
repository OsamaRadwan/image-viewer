#include "reader.hpp"
#include <cstdlib>
#include <libmng.h>

namespace iv::codec {
namespace {
uint32_t big(Input input) {
    check(input.size()>=4);
    return (uint32_t(input[0])<<24)|(input[1]<<16)|(input[2]<<8)|input[3];
}

// The application supplies the clock and paints one canvas at a time. Disable
// libmng's playback cache so a long movie cannot queue all its decoded pixels.
class Mng final : public Reader {
    Input source,remaining;
    mng_handle handle{};
    uint32_t tick{},delay{},play{},plays{1},layers{},displayed{},lastDelay{};
    bool moving{};
    static Mng& get(mng_handle h) { return *static_cast<Mng*>(mng_get_userdata(h)); }
    static mng_ptr MNG_DECL alloc(mng_size_t n) {
        return n<=256u*1024*1024 ? std::calloc(1,n) : nullptr;
    }
    static void MNG_DECL release(mng_ptr ptr,mng_size_t) { std::free(ptr); }
    static mng_bool MNG_DECL stream(mng_handle) { return MNG_TRUE; }
    static mng_bool MNG_DECL read(mng_handle h,mng_ptr dest,mng_uint32 count,mng_uint32p actual) {
        auto& b=get(h).remaining;
        *actual=mng_uint32(std::min<size_t>(count,b.size()));
        if (*actual) std::memcpy(dest,b.data(),*actual);
        b=b.subspan(*actual);
        return MNG_TRUE;
    }
    static mng_bool MNG_DECL header(mng_handle h,mng_uint32 w,mng_uint32 height) {
        auto& f=get(h).frame;
        return w==unsigned(f.width) && height==unsigned(f.height);
    }
    static mng_ptr MNG_DECL line(mng_handle h,mng_uint32 y) {
        auto& r=get(h);
        if (y>=unsigned(r.frame.height)) return nullptr;
        return r.pixels.data()+size_t(y)*r.frame.width*4;
    }
    static mng_bool MNG_DECL refresh(mng_handle,mng_uint32,mng_uint32,mng_uint32,mng_uint32) {
        return MNG_TRUE;
    }
    static mng_uint32 MNG_DECL clock(mng_handle h) { return get(h).tick; }
    static mng_bool MNG_DECL timer(mng_handle h,mng_uint32 ms) {
        get(h).delay=std::clamp<uint32_t>(ms,1,2147483647u);
        return MNG_TRUE;
    }
    void start() {
        if (handle) mng_cleanup(&handle);
        remaining=source;
        displayed=0;
        tick=delay=0;
        std::fill(pixels.begin(),pixels.end(),0);
        handle=mng_initialize(this,alloc,release,nullptr);
        check(handle,Status::tooLarge);
        check(!mng_setcb_openstream(handle,stream) && !mng_setcb_closestream(handle,stream) &&
              !mng_setcb_readdata(handle,read) && !mng_setcb_processheader(handle,header) &&
              !mng_setcb_getcanvasline(handle,line) && !mng_setcb_refresh(handle,refresh) &&
              !mng_setcb_gettickcount(handle,clock) && !mng_setcb_settimer(handle,timer) &&
              !mng_set_canvasstyle(handle,MNG_CANVAS_RGBA8) && !mng_set_cacheplayback(handle,MNG_FALSE) &&
              !mng_set_doprogressive(handle,MNG_FALSE) && !mng_set_storechunks(handle,MNG_FALSE) &&
              !mng_set_maxcanvassize(handle,frame.width,frame.height));
    }
public:
    ~Mng() override { if (handle) mng_cleanup(&handle); }
    void init(Input data) {
        source=data;
        check(data.size()>=40);
        moving=std::memcmp(data.data(),"\x8aMNG\r\n\x1a\n",8)==0;
        check(moving || std::memcmp(data.data(),"\x8bJNG\r\n\x1a\n",8)==0);
        if (moving) check(data.size()<=maxAnimationBytes,Status::tooLarge);
        check(big(data.subspan(8))==(moving?28u:16u) &&
              !std::memcmp(data.data()+12,moving?"MHDR":"JHDR",4));
        uint32_t w=big(data.subspan(16)),h=big(data.subspan(20));
        dimensions(w,h,moving);
        bool end=false;
        uint32_t ticks=moving?big(data.subspan(24)):0;
        for (size_t i=8;i+12<=data.size();) {
            auto length=big(data.subspan(i));
            check(length<=data.size()-i-12);
            std::string_view tag(reinterpret_cast<const char*>(data.data()+i+4),4);
            auto payload=data.subspan(i+8,length);
            if (tag=="IHDR" || tag=="JHDR") {
                check(length>=8);
                dimensions(big(payload),big(payload.subspan(4)),moving);
                check(++layers<=100000,Status::tooLarge);
            }
            if (tag=="LOOP" || tag=="ENDL") throw Status::unsupported;
            // At MEND the library can ask for a 1 ms cleanup callback. Keep
            // the authored delay for the last visible image instead.
            if (tag=="FRAM" && length>1 && ticks) {
                size_t pos=1;
                while (pos<length && payload[pos]) ++pos;
                ++pos;
                if (pos+8<=length && payload[pos])
                    lastDelay=milliseconds(big(payload.subspan(pos+4)),ticks);
            }
            if (tag=="TERM" && length==10 && payload[0]==3) {
                plays=big(payload.subspan(6));
                if (plays==0x7fffffff) plays=0;
            }
            if (tag==(moving?"MEND":"IEND")) { end=true; break; }
            i+=size_t(length)+12;
        }
        check(end && layers);
        allocate(int(w),int(h),moving);
        next();
    }
    void next() override {
        if (displayed==layers) {
            if (plays && ++play==plays) play=0;
            displayed=0;
        }
        mng_retcode result;
        if (!displayed) {
            start();
            result=mng_readdisplay(handle);
        } else {
            tick+=delay;
            delay=0;
            result=mng_display_resume(handle);
        }
        check(result==MNG_NEEDTIMERWAIT || result==MNG_NOERROR);
        ++displayed;
        if (result==MNG_NOERROR) layers=displayed;
        frame.delay=moving && layers>1 ? (delay?int(delay):100) : 0;
        if (frame.delay && displayed==layers && delay<=1 && lastDelay) frame.delay=int(lastDelay);
        frame.last=frame.delay && plays && play+1==plays && displayed==layers;
    }
};
} // namespace
Handle mng(Input data) {
    auto reader=std::make_unique<Mng>();
    reader->init(data);
    return reader;
}
} // namespace iv::codec
