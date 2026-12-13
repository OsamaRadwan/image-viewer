#include "reader.hpp"
#include <winsock2.h>
#include <windows.h>
#include <wrl/client.h>
#include <shlwapi.h>
#include <xmllite.h>
#include <resvg/resvg.h>
#include <libraw/libraw.h>
#include <miniz.h>

namespace iv::codec {
namespace {
using Microsoft::WRL::ComPtr;
constexpr size_t maxXml=16*1024*1024;
uint32_t word(Input b) {
    check(b.size()>=4);
    return b[0]|(b[1]<<8)|(b[2]<<16)|(uint32_t(b[3])<<24);
}
} // namespace
std::vector<uint8_t> inflateGzip(Input data) {
    check(data.size()>=18 && data[2]==8 && !(data[3]&224));
    size_t pos=10;
    if (data[3]&4) pos+=2+(word(data.subspan(pos))&65535);
    for (unsigned flag:{8,16}) if (data[3]&flag) {
        while (pos<data.size() && data[pos]) ++pos;
        ++pos;
    }
    if (data[3]&2) pos+=2;
    check(pos<data.size()-8);
    uint32_t size=word(data.last(4));
    check(size && size<=maxXml,Status::tooLarge);
    std::vector<uint8_t> xml(size);
    check(tinfl_decompress_mem_to_mem(xml.data(),size,data.data()+pos,data.size()-pos-8,0)==size);
    check(mz_crc32(0,xml.data(),size)==word(data.last(8)));
    return xml;
}

namespace {
void validateSvg(Input input) {
    // Parse the same in-memory XML without DTDs. Resolve character references
    // before checking image links. A picture must never load a file beside it.
    ComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(input.data(),UINT(input.size())));
    ComPtr<IXmlReader> reader;
    check(stream && SUCCEEDED(CreateXmlReader(IID_PPV_ARGS(&reader),nullptr)));
    check(SUCCEEDED(reader->SetProperty(XmlReaderProperty_DtdProcessing,DtdProcessing_Prohibit)));
    check(SUCCEEDED(reader->SetProperty(XmlReaderProperty_MaxElementDepth,128)));
    check(SUCCEEDED(reader->SetInput(stream.Get())));
    XmlNodeType type{};
    bool root=false;
    HRESULT hr;
    unsigned nodes=0;
    while ((hr=reader->Read(&type))==S_OK) {
        if (type!=XmlNodeType_Element) continue;
        check(++nodes<=250000,Status::tooLarge);
        const wchar_t* name=nullptr;
        check(SUCCEEDED(reader->GetLocalName(&name,nullptr)));
        if (!root) { check(!wcscmp(name,L"svg")); root=true; }
        if (reader->MoveToFirstAttribute()!=S_OK) continue;
        do {
            check(SUCCEEDED(reader->GetLocalName(&name,nullptr)));
            if (wcscmp(name,L"href") && wcscmp(name,L"src")) continue;
            const wchar_t* text=nullptr;
            check(SUCCEEDED(reader->GetValue(&text,nullptr)));
            std::wstring_view v(text);
            if (v.empty() || v.starts_with(L"#")) continue;
            check(v.starts_with(L"data:image/png;base64,") || v.starts_with(L"data:image/jpeg;base64,") ||
                  v.starts_with(L"data:image/webp;base64,") || v.starts_with(L"data:image/gif;base64,"),
                  Status::unsupported);
        } while (reader->MoveToNextAttribute()==S_OK);
        check(reader->MoveToElement()==S_OK);
    }
    check(hr==S_FALSE && root);
}
} // namespace

Handle svg(Input data) {
    check(data.size()<=maxXml,Status::tooLarge);
    std::vector<uint8_t> xml;
    if (data.size()>1 && data[0]==31 && data[1]==139) {
        xml=inflateGzip(data);
        data=xml;
    }
    validateSvg(data);
    using Options=std::unique_ptr<resvg_options,decltype(&resvg_options_destroy)>;
    // Each worker gets its own font cache. Avoid enumerating fonts for SVG icons.
    thread_local Options options(resvg_options_create(),resvg_options_destroy);
    thread_local bool fonts=false;
    check(bool(options),Status::tooLarge);
    auto chars=reinterpret_cast<const char*>(data.data());
    if (!fonts && std::string_view(chars,data.size()).find("text")!=std::string_view::npos) {
        resvg_options_load_system_fonts(options.get());
        resvg_options_set_font_family(options.get(),"Segoe UI");
        fonts=true;
    }
    resvg_render_tree* tree=nullptr;
    auto status=resvg_parse_tree_from_data(chars,data.size(),options.get(),&tree);
    std::unique_ptr<resvg_render_tree,decltype(&resvg_tree_destroy)> owner(tree,resvg_tree_destroy);
    check(status==0 && tree);
    auto size=resvg_get_image_size(tree);
    check(size.width>0 && size.height>0);
    check(size.width<=100000 && size.height<=100000,Status::tooLarge);
    int w=int(std::ceil(size.width)),h=int(std::ceil(size.height));
    auto out=std::make_unique<Reader>();
    out->allocate(w,h);
    out->frame.premultiplied=true;
    resvg_render(tree,resvg_transform_identity(),w,h,reinterpret_cast<char*>(out->pixels.data()));
    return out;
}

Handle raw(Input data) {
    std::unique_ptr<libraw_data_t,decltype(&libraw_close)> processor(libraw_init(0),libraw_close);
    auto* p=processor.get();
    check(p,Status::tooLarge);
    check(libraw_open_buffer(p,const_cast<uint8_t*>(data.data()),data.size())==LIBRAW_SUCCESS);
    dimensions(libraw_get_raw_width(p),libraw_get_raw_height(p));
    libraw_set_output_color(p,1); // sRGB
    libraw_set_output_bps(p,8);
    check(libraw_unpack(p)==LIBRAW_SUCCESS);
    check(libraw_dcraw_process(p)==LIBRAW_SUCCESS);
    int status=0;
    std::unique_ptr<libraw_processed_image_t,decltype(&libraw_dcraw_clear_mem)> image(
        libraw_dcraw_make_mem_image(p,&status),libraw_dcraw_clear_mem);
    check(status==LIBRAW_SUCCESS && image && image->type==LIBRAW_IMAGE_BITMAP &&
          image->bits==8 && (image->colors==1 || image->colors==3));
    auto out=std::make_unique<Reader>();
    out->allocate(image->width,image->height);
    size_t count=size_t(image->width)*image->height;
    check(count*image->colors<=image->data_size);
    for (size_t i=0;i<count;++i) {
        auto* src=image->data+i*image->colors;
        auto* dst=out->pixels.data()+i*4;
        for (int k=0;k<3;k++) dst[k]=src[image->colors==1?0:k];
        dst[3]=255;
    }
    return out;
}
} // namespace iv::codec
