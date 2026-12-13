#include "reader.hpp"
namespace iv::codec {
namespace {
template<class Action> Status run(Action action) noexcept {
    try { action(); return Status::ok; }
    catch (Status status) { return status; }
    catch (const std::bad_alloc&) { return Status::tooLarge; }
    catch (...) { return Status::invalid; }
}
Status openImage(const wchar_t* name,const uint8_t* bytes,size_t size,void** out,Frame* frame) noexcept {
    return run([&] {
        Input data{bytes,size};
        std::wstring_view type(name);
        auto reader=type==L"JPEG XL"?jxl(data):
                    type==L"AVIF" || type==L"HEIC"?heif(data):
                    type==L"Camera RAW"?raw(data):
                    type==L"SVG"?svg(data):
                    type==L"Lottie" || type==L"Telegram sticker"?lottie(data):
                    type==L"MNG" || type==L"JNG"?mng(data):
                    type==L"OpenEXR"?exr(data):art(type,data);
        check(reader && reader->frame.rgba);
        *frame=reader->frame;
        *out=reader.release();
    });
}
Status nextImage(void* handle,Frame* frame) noexcept {
    return run([&] {
        auto& r=*static_cast<Reader*>(handle);
        r.next();
        *frame=r.frame;
    });
}
void closeImage(void* handle) noexcept { delete static_cast<Reader*>(handle); }
} // namespace

extern "C" __declspec(dllexport) const Api* viewerCodecs() noexcept {
    static const Api api{version,openImage,nextImage,closeImage};
    return &api;
}
} // namespace iv::codec
