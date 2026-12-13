#include "reader.hpp"
#include <libheif/heif.h>
#include <libheif/heif_sequences.h>
#include <jxl/decode.h>

namespace iv::codec {
namespace {
void heifCheck(heif_error e) {
    if (e.code==heif_error_Ok) return;
    if (e.code==heif_error_Memory_allocation_error) throw Status::tooLarge;
    if (e.code==heif_error_Unsupported_feature || e.code==heif_error_Unsupported_filetype)
        throw Status::unsupported;
    throw Status::invalid;
}

template<class T,auto release> using Owner=std::unique_ptr<T,decltype(release)>;
class Heif final: public Reader {
    Input input;
    Owner<heif_context,heif_context_free> ctx{nullptr,heif_context_free};
    Owner<heif_decoding_options,heif_decoding_options_free> options{heif_decoding_options_alloc(),heif_decoding_options_free};
    Owner<heif_track,heif_track_release> track{nullptr,heif_track_release};
    Owner<heif_image,heif_image_release> pending{nullptr,heif_image_release};
    uint32_t plays{},play{},timescale{},frames{};
    bool end{};
    void readContext() {
        pending.reset(); track.reset();
        ctx.reset(heif_context_alloc());
        check(ctx && options,Status::tooLarge);
        heif_context_set_max_decoding_threads(ctx.get(),2);
        auto limits=heif_context_get_security_limits(ctx.get());
        limits->max_image_size_pixels=maxStillPixels;
        limits->max_color_profile_size=8*1024*1024;
        limits->max_total_memory=512*1024*1024;
        limits->max_sequence_frames=100000;
        options->convert_hdr_to_8bit=1;
        options->ignore_sequence_editlist=1;
        heifCheck(heif_context_read_from_memory_without_copy(ctx.get(),input.data(),input.size(),nullptr));
    }
    void render(heif_image* image) {
        int w=heif_image_get_primary_width(image),h=heif_image_get_primary_height(image);
        if (frame.width) check(w==frame.width && h==frame.height);
        allocate(w,h,bool(track));
        size_t stride=0;
        const auto* src=heif_image_get_plane_readonly2(image,heif_channel_interleaved,&stride);
        check(src && stride>=size_t(w)*4);
        for (int y=0;y<h;++y) std::memcpy(pixels.data()+size_t(y)*w*4,src+y*stride,w*4);
        frame.premultiplied=heif_image_is_premultiplied_alpha(image)!=0;
        if (profile.empty()) {
            size_t bytes=heif_image_get_raw_color_profile_size(image);
            if (bytes && bytes<=8388608) {
                profile.resize(bytes);
                if (heif_image_get_raw_color_profile(image,profile.data()).code!=heif_error_Ok) profile.clear();
                setProfile();
            }
        }
    }
    void readAhead() {
        heif_image* image=nullptr;
        auto error=heif_track_decode_next_image(track.get(),&image,heif_colorspace_RGB,
                                                heif_chroma_interleaved_RGBA,options.get());
        pending.reset(image);
        end=error.code==heif_error_End_of_sequence;
        if (!end) {
            heifCheck(error);
            check(image);
            check(++frames<=100000,Status::tooLarge);
        }
    }
    void beginSequence() {
        check(input.size()<=maxAnimationBytes,Status::tooLarge);
        int count=heif_context_number_of_sequence_tracks(ctx.get());
        check(count>0 && count<=256);
        std::vector<uint32_t> ids(count);
        heif_context_get_track_ids(ctx.get(),ids.data());
        for (uint32_t id:ids) {
            track.reset(heif_context_get_track(ctx.get(),id));
            if (!track) continue;
            auto type=heif_track_get_track_handler_type(track.get());
            if (type==heif_track_type_image_sequence || type==heif_track_type_video) break;
            track.reset();
        }
        check(bool(track),Status::unsupported);
        uint16_t w=0,h=0;
        heifCheck(heif_track_get_image_resolution(track.get(),&w,&h));
        dimensions(w,h,true);
        timescale=heif_track_get_timescale(track.get());
        plays=heif_track_get_number_of_repetitions(track.get());
        if (plays==UINT32_MAX) plays=0;
        frames=0;
        readAhead();
        check(!end);
    }
public:
    explicit Heif(Input data):input(data) {
        readContext();
        if (heif_context_has_sequence(ctx.get())) {
            beginSequence();
            next();
            return;
        }
        heif_image_handle* rawHandle=nullptr;
        auto result=heif_context_get_primary_image_handle(ctx.get(),&rawHandle);
        Owner<heif_image_handle,heif_image_handle_release> handle(rawHandle,heif_image_handle_release);
        heifCheck(result);
        check(rawHandle);
        dimensions(heif_image_handle_get_width(rawHandle),heif_image_handle_get_height(rawHandle));
        heif_image* image=nullptr;
        result=heif_decode_image(rawHandle,&image,heif_colorspace_RGB,heif_chroma_interleaved_RGBA,options.get());
        pending.reset(image);
        heifCheck(result);
        check(image);
        render(image);
    }
    void next() override {
        if (end) {
            if (++play==plays) play=0;
            readContext();
            beginSequence();
        }
        check(bool(pending));
        render(pending.get());
        frame.delay=milliseconds(heif_image_get_duration(pending.get()),timescale);
        pending.reset();
        readAhead();
        frame.last=end && plays && play+1==plays;
        if (end && frames==1) frame.delay=0;
    }
};

class Jxl final: public Reader {
    Input bytes;
    Owner<JxlDecoder,JxlDecoderDestroy> decoder{nullptr,JxlDecoderDestroy};
    JxlBasicInfo info{};
    JxlFrameHeader header{};
    JxlPixelFormat format{4,JXL_TYPE_UINT8,JXL_NATIVE_ENDIAN,0};
    uint32_t play{},frames{};
    bool rewind{};
    void start() {
        decoder.reset(JxlDecoderCreate(nullptr));
        check(bool(decoder),Status::tooLarge);
        auto* d=decoder.get();
        check(JxlDecoderSubscribeEvents(d,JXL_DEC_BASIC_INFO | JXL_DEC_COLOR_ENCODING |
                                          JXL_DEC_FRAME | JXL_DEC_FULL_IMAGE)==JXL_DEC_SUCCESS);
        check(JxlDecoderSetCoalescing(d,JXL_TRUE)==JXL_DEC_SUCCESS);
        check(JxlDecoderSetInput(d,bytes.data(),bytes.size())==JXL_DEC_SUCCESS);
        JxlDecoderCloseInput(d);
        frames=0;
        rewind=false;
    }
public:
    explicit Jxl(Input data):bytes(data) { start(); next(); }
    void next() override {
        if (rewind) {
            if (++play==info.animation.num_loops) play=0;
            start();
        }
        auto* d=decoder.get();
        for (;;) {
            switch (JxlDecoderProcessInput(d)) {
            case JXL_DEC_BASIC_INFO:
                check(JxlDecoderGetBasicInfo(d,&info)==JXL_DEC_SUCCESS);
                if (info.have_animation) check(bytes.size()<=maxAnimationBytes,Status::tooLarge);
                allocate(info.xsize,info.ysize,info.have_animation);
                break;
            case JXL_DEC_COLOR_ENCODING: {
                size_t size=0;
                if (profile.empty() && JxlDecoderGetICCProfileSize(d,JXL_COLOR_PROFILE_TARGET_DATA,&size)==JXL_DEC_SUCCESS &&
                    size && size<=8388608) {
                    profile.resize(size);
                    if (JxlDecoderGetColorAsICCProfile(d,JXL_COLOR_PROFILE_TARGET_DATA,profile.data(),size)!=JXL_DEC_SUCCESS)
                        profile.clear();
                    setProfile();
                }
                break;
            }
            case JXL_DEC_FRAME:
                check(++frames<=100000,Status::tooLarge);
                check(JxlDecoderGetFrameHeader(d,&header)==JXL_DEC_SUCCESS);
                break;
            case JXL_DEC_NEED_IMAGE_OUT_BUFFER:
                check(!pixels.empty() && JxlDecoderSetImageOutBuffer(d,&format,pixels.data(),pixels.size())==JXL_DEC_SUCCESS);
                break;
            case JXL_DEC_FULL_IMAGE:
                check(frames!=0);
                rewind=header.is_last;
                frame.last=rewind && info.have_animation && info.animation.num_loops==play+1;
                if (info.have_animation && !(rewind && frames==1))
                    frame.delay=milliseconds(uint64_t(header.duration)*info.animation.tps_denominator,
                                             info.animation.tps_numerator);
                return;
            default: throw Status::invalid;
            }
        }
    }
};
} // namespace
Handle heif(Input data) { return std::make_unique<Heif>(data); }
Handle jxl(Input data) { return std::make_unique<Jxl>(data); }
} // namespace iv::codec
